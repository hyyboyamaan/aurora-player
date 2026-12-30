#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/plugins/PluginManifest.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace aurora::plugins {

struct PluginResourceLimits final {
    std::uint64_t maxMemoryBytes{16ULL * 1024ULL * 1024ULL};
    std::uint64_t maxInstructionSteps{100'000ULL};
    std::uint32_t maxExecutionMs{50U};
    std::uint32_t maxMessagesPerSecond{60U};
    std::uint64_t maxOutputBytes{64ULL * 1024ULL};
    std::uint32_t maxRestarts{3U};
    std::uint32_t baseBackoffMs{100U};
};

enum class PluginHostState {
    Unloaded,
    Running,
    Stopped,
    Faulted,
};

struct PluginInvocationResult final {
    bool ok{false};
    std::string output;
    std::string faultReason;
    std::uint64_t memoryUsedBytes{0};
    std::uint64_t stepsUsed{0};
    std::uint32_t elapsedMs{0};
};

class IPluginRuntime {
  public:
    virtual ~IPluginRuntime() = default;

    [[nodiscard]] virtual domain::errors::Result<void> load(const PluginManifest& manifest,
                                                            const PluginResourceLimits& limits) = 0;

    [[nodiscard]] virtual PluginInvocationResult invoke(std::string_view eventName,
                                                        std::string_view payload,
                                                        const PluginResourceLimits& limits) = 0;

    virtual void unload() = 0;
    [[nodiscard]] virtual std::uint64_t allocatedBytes() const noexcept = 0;
};

enum class SandboxBehavior {
    NowPlayingStatus,
    InfiniteLoop,
    MemoryBomb,
    OutputSpam,
    RuntimeCrash,
};

class ScriptedSandboxRuntime final : public IPluginRuntime {
  public:
    explicit ScriptedSandboxRuntime(SandboxBehavior behavior = SandboxBehavior::NowPlayingStatus);

    [[nodiscard]] domain::errors::Result<void> load(const PluginManifest& manifest,
                                                    const PluginResourceLimits& limits) override;

    [[nodiscard]] PluginInvocationResult invoke(std::string_view eventName,
                                                std::string_view payload,
                                                const PluginResourceLimits& limits) override;

    void unload() override;
    [[nodiscard]] std::uint64_t allocatedBytes() const noexcept override;

  private:
    SandboxBehavior behavior_;
    bool loaded_{false};
    std::uint64_t allocatedBytes_{0};
    std::string pluginId_;
};

class PluginHost final {
  public:
    PluginHost(std::unique_ptr<IPluginRuntime> runtime, PluginResourceLimits limits = {},
               domain::logging::ILogger* logger = nullptr,
               std::function<std::uint64_t()> clockMs = nullptr);

    [[nodiscard]] domain::errors::Result<void> start(const PluginManifest& manifest);
    void stop();

    [[nodiscard]] domain::errors::Result<std::string> dispatchEvent(std::string_view eventName,
                                                                    std::string_view payload);

    [[nodiscard]] domain::errors::Result<void> tryRestart();

    [[nodiscard]] PluginHostState state() const noexcept {
        return state_;
    }
    [[nodiscard]] std::uint32_t restartCount() const noexcept {
        return restartCount_;
    }
    [[nodiscard]] std::uint32_t nextBackoffMs() const noexcept;
    [[nodiscard]] const std::string& lastFaultReason() const noexcept {
        return lastFaultReason_;
    }
    [[nodiscard]] const PluginResourceLimits& limits() const noexcept {
        return limits_;
    }

  private:
    void markFaulted(std::string reason);

    std::unique_ptr<IPluginRuntime> runtime_;
    PluginResourceLimits limits_;
    domain::logging::ILogger* logger_{nullptr};
    std::function<std::uint64_t()> clockMs_;
    PluginManifest manifest_;
    bool hasManifest_{false};
    PluginHostState state_{PluginHostState::Unloaded};
    std::uint32_t restartCount_{0};
    std::uint64_t lastRestartMs_{0};
    std::uint64_t windowStartMs_{0};
    std::uint32_t messagesInWindow_{0};
    std::uint64_t monotonicFallbackMs_{0};
    std::string lastFaultReason_;
};

} // namespace aurora::plugins
