#include "aurora/plugins/PluginHost.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <utility>

namespace aurora::plugins {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;
using domain::logging::LogField;
using domain::logging::LogLevel;

} // namespace

ScriptedSandboxRuntime::ScriptedSandboxRuntime(SandboxBehavior behavior) : behavior_(behavior) {}

Result<void> ScriptedSandboxRuntime::load(const PluginManifest& manifest,
                                          const PluginResourceLimits& limits) {
    if (behavior_ == SandboxBehavior::MemoryBomb) {
        allocatedBytes_ = limits.maxMemoryBytes + 1024ULL;
        return Result<void>::err(
            makeError(ErrorCode::InternalInvalidState, "error.plugin.memory_limit_exceeded",
                      "Plugin exceeded memory cap during initialization", false));
    }
    pluginId_ = manifest.id;
    allocatedBytes_ = 64ULL * 1024ULL;
    loaded_ = true;
    return Result<void>::ok();
}

PluginInvocationResult ScriptedSandboxRuntime::invoke(std::string_view eventName,
                                                      std::string_view payload,
                                                      const PluginResourceLimits& limits) {
    if (!loaded_) {
        return PluginInvocationResult{false, {}, "Runtime not loaded", 0, 0, 0};
    }

    switch (behavior_) {
    case SandboxBehavior::NowPlayingStatus: {
        std::string status = "[Plugin: " + pluginId_ + "] " + std::string(eventName);
        if (!payload.empty()) {
            status += " -> " + std::string(payload);
        }
        return PluginInvocationResult{true, std::move(status), {}, allocatedBytes_, 42, 1};
    }
    case SandboxBehavior::InfiniteLoop:
        return PluginInvocationResult{false,
                                      {},
                                      "Instruction step budget exceeded",
                                      allocatedBytes_,
                                      limits.maxInstructionSteps + 1ULL,
                                      limits.maxExecutionMs + 10U};
    case SandboxBehavior::MemoryBomb:
        allocatedBytes_ = limits.maxMemoryBytes + (1024ULL * 1024ULL);
        return PluginInvocationResult{false,           {},  "Memory allocation limit exceeded",
                                      allocatedBytes_, 120, 2};
    case SandboxBehavior::OutputSpam:
        return PluginInvocationResult{
            true, std::string(static_cast<std::size_t>(limits.maxOutputBytes + 512ULL), 'X'),
            {},   allocatedBytes_,
            80,   1};
    case SandboxBehavior::RuntimeCrash:
        return PluginInvocationResult{
            false, {}, "Unhandled sandbox trap in plugin entryPoint", allocatedBytes_, 10, 1};
    }

    return PluginInvocationResult{false, {}, "Unknown runtime state", allocatedBytes_, 0, 0};
}

void ScriptedSandboxRuntime::unload() {
    loaded_ = false;
    allocatedBytes_ = 0;
}

std::uint64_t ScriptedSandboxRuntime::allocatedBytes() const noexcept {
    return allocatedBytes_;
}

PluginHost::PluginHost(std::unique_ptr<IPluginRuntime> runtime, PluginResourceLimits limits,
                       domain::logging::ILogger* logger, std::function<std::uint64_t()> clockMs)
    : runtime_(std::move(runtime)), limits_(limits), logger_(logger), clockMs_(std::move(clockMs)) {
    if (!clockMs_) {
        clockMs_ = [this]() {
            monotonicFallbackMs_ += 1ULL;
            return monotonicFallbackMs_;
        };
    }
}

Result<void> PluginHost::start(const PluginManifest& manifest) {
    if (!runtime_) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.plugin.host_no_runtime",
                                           "PluginHost has no runtime", false));
    }
    manifest_ = manifest;
    hasManifest_ = true;
    auto res = runtime_->load(manifest_, limits_);
    if (res.isErr()) {
        markFaulted(res.error().diagnosticDetail);
        return res;
    }
    if (runtime_->allocatedBytes() > limits_.maxMemoryBytes) {
        markFaulted("Plugin exceeded memory cap");
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.plugin.memory_limit_exceeded", lastFaultReason_,
                                           false));
    }
    state_ = PluginHostState::Running;
    windowStartMs_ = clockMs_();
    messagesInWindow_ = 0;
    lastFaultReason_.clear();
    return Result<void>::ok();
}

void PluginHost::stop() {
    if (runtime_) {
        runtime_->unload();
    }
    if (state_ != PluginHostState::Faulted) {
        state_ = PluginHostState::Stopped;
    }
}

Result<std::string> PluginHost::dispatchEvent(std::string_view eventName,
                                              std::string_view payload) {
    if (state_ != PluginHostState::Running || !runtime_) {
        return Result<std::string>::err(makeError(ErrorCode::InternalInvalidState,
                                                  "error.plugin.not_running",
                                                  "Plugin host is not in Running state", false));
    }

    const std::uint64_t nowMs = clockMs_();
    if (nowMs >= windowStartMs_ + 1000ULL) {
        windowStartMs_ = nowMs;
        messagesInWindow_ = 0;
    }
    if (messagesInWindow_ >= limits_.maxMessagesPerSecond) {
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.plugin.rate_limited",
                                                  "Plugin dispatch rate limit exceeded", true));
    }
    ++messagesInWindow_;

    const PluginInvocationResult res = runtime_->invoke(eventName, payload, limits_);
    if (!res.ok) {
        markFaulted(res.faultReason.empty() ? "Plugin invocation failed" : res.faultReason);
        return Result<std::string>::err(makeError(ErrorCode::InternalInvalidState,
                                                  "error.plugin.faulted", lastFaultReason_, false));
    }
    if (res.memoryUsedBytes > limits_.maxMemoryBytes ||
        runtime_->allocatedBytes() > limits_.maxMemoryBytes) {
        markFaulted("Plugin memory limit exceeded");
        return Result<std::string>::err(makeError(ErrorCode::InternalInvalidState,
                                                  "error.plugin.memory_limit_exceeded",
                                                  lastFaultReason_, false));
    }
    if (res.stepsUsed > limits_.maxInstructionSteps || res.elapsedMs > limits_.maxExecutionMs) {
        markFaulted("Plugin CPU/time budget exceeded");
        return Result<std::string>::err(makeError(ErrorCode::InternalInvalidState,
                                                  "error.plugin.timeout", lastFaultReason_, false));
    }
    if (res.output.size() > limits_.maxOutputBytes) {
        markFaulted("Plugin output cap exceeded");
        return Result<std::string>::err(makeError(ErrorCode::InternalInvalidState,
                                                  "error.plugin.output_limit_exceeded",
                                                  lastFaultReason_, false));
    }

    return Result<std::string>::ok(res.output);
}

Result<void> PluginHost::tryRestart() {
    if (!hasManifest_ || !runtime_) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.plugin.host_no_manifest",
                                           "Cannot restart without loaded manifest", false));
    }
    if (restartCount_ >= limits_.maxRestarts) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.restart_budget_exhausted",
                                           "Maximum plugin restarts exhausted", false));
    }
    const std::uint64_t nowMs = clockMs_();
    const std::uint32_t backoff = nextBackoffMs();
    if (lastRestartMs_ > 0 && nowMs < lastRestartMs_ + backoff) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.plugin.restart_backoff_active",
                                           "Restart backoff window has not elapsed", true));
    }
    ++restartCount_;
    lastRestartMs_ = nowMs;
    return start(manifest_);
}

std::uint32_t PluginHost::nextBackoffMs() const noexcept {
    const std::uint32_t shift = std::min<std::uint32_t>(restartCount_, 6U);
    return limits_.baseBackoffMs * (1U << shift);
}

void PluginHost::markFaulted(std::string reason) {
    lastFaultReason_ = std::move(reason);
    state_ = PluginHostState::Faulted;
    if (runtime_) {
        runtime_->unload();
    }
    if (logger_ != nullptr && logger_->minLevel() <= LogLevel::Warn) {
        logger_->log(LogLevel::Warn, "plugins.host", "Plugin faulted and isolated",
                     {LogField{"pluginId", manifest_.id}, LogField{"reason", lastFaultReason_}});
    }
}

} // namespace aurora::plugins
