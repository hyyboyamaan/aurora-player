#include "aurora/plugins/CapabilityBroker.hpp"

#include "aurora/domain/errors/Error.hpp"
#include "aurora/plugins/PluginManifest.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace aurora::plugins {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

void writeU16(std::vector<std::uint8_t>& out, std::uint16_t val) {
    out.push_back(static_cast<std::uint8_t>((val >> 8U) & 0xffU));
    out.push_back(static_cast<std::uint8_t>(val & 0xffU));
}

void writeU32(std::vector<std::uint8_t>& out, std::uint32_t val) {
    out.push_back(static_cast<std::uint8_t>((val >> 24U) & 0xffU));
    out.push_back(static_cast<std::uint8_t>((val >> 16U) & 0xffU));
    out.push_back(static_cast<std::uint8_t>((val >> 8U) & 0xffU));
    out.push_back(static_cast<std::uint8_t>(val & 0xffU));
}

void writeU64(std::vector<std::uint8_t>& out, std::uint64_t val) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((val >> shift) & 0xffU));
    }
}

[[nodiscard]] bool readU16(std::span<const std::uint8_t> bytes, std::size_t& offset,
                           std::uint16_t& out) {
    if (offset + 2U > bytes.size()) {
        return false;
    }
    out = static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[offset]) << 8U) |
                                     static_cast<std::uint16_t>(bytes[offset + 1U]));
    offset += 2U;
    return true;
}

[[nodiscard]] bool readU32(std::span<const std::uint8_t> bytes, std::size_t& offset,
                           std::uint32_t& out) {
    if (offset + 4U > bytes.size()) {
        return false;
    }
    out = (static_cast<std::uint32_t>(bytes[offset]) << 24U) |
          (static_cast<std::uint32_t>(bytes[offset + 1U]) << 16U) |
          (static_cast<std::uint32_t>(bytes[offset + 2U]) << 8U) |
          static_cast<std::uint32_t>(bytes[offset + 3U]);
    offset += 4U;
    return true;
}

[[nodiscard]] bool readU64(std::span<const std::uint8_t> bytes, std::size_t& offset,
                           std::uint64_t& out) {
    if (offset + 8U > bytes.size()) {
        return false;
    }
    out = 0;
    for (std::size_t i = 0; i < 8U; ++i) {
        out = (out << 8U) | static_cast<std::uint64_t>(bytes[offset + i]);
    }
    offset += 8U;
    return true;
}

[[nodiscard]] bool readString(std::span<const std::uint8_t> bytes, std::size_t& offset,
                              std::uint32_t maxLen, std::string& out) {
    std::uint32_t len = 0;
    if (!readU32(bytes, offset, len) || len > maxLen || offset + len > bytes.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(bytes.data() + offset), len);
    offset += len;
    return true;
}

[[nodiscard]] std::string handlerKey(std::string_view capability, std::string_view method) {
    return std::string(capability) + "::" + std::string(method);
}

[[nodiscard]] std::string toLowerAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

[[nodiscard]] bool isPrivateOrLocalHost(std::string_view lowerHost) {
    if (lowerHost.empty() || lowerHost == "localhost" || lowerHost == "127.0.0.1" ||
        lowerHost == "::1" || lowerHost == "0.0.0.0" || lowerHost == "169.254.169.254") {
        return true;
    }
    return lowerHost.starts_with("10.") || lowerHost.starts_with("192.168.") ||
           lowerHost.starts_with("127.") || lowerHost.ends_with(".local");
}

} // namespace

Result<std::vector<std::uint8_t>> encodeIpcFrame(const IpcFrame& frame) {
    if (frame.version != kIpcProtocolVersion) {
        return Result<std::vector<std::uint8_t>>::err(
            makeError(ErrorCode::FileUnsupportedFormat, "error.plugin.ipc_invalid",
                      "Unsupported IPC protocol version", false));
    }
    if (frame.capability.empty() || frame.capability.size() > 128U || frame.method.empty() ||
        frame.method.size() > 128U) {
        return Result<std::vector<std::uint8_t>>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.plugin.ipc_invalid",
                      "Invalid capability or method length", false));
    }

    std::vector<std::uint8_t> body;
    writeU16(body, frame.version);
    writeU64(body, frame.sequenceId);
    writeU32(body, static_cast<std::uint32_t>(frame.capability.size()));
    body.insert(body.end(), frame.capability.begin(), frame.capability.end());
    writeU32(body, static_cast<std::uint32_t>(frame.method.size()));
    body.insert(body.end(), frame.method.begin(), frame.method.end());
    writeU32(body, static_cast<std::uint32_t>(frame.payload.size()));
    body.insert(body.end(), frame.payload.begin(), frame.payload.end());

    if (4U + body.size() > kMaxIpcFrameBytes) {
        return Result<std::vector<std::uint8_t>>::err(
            makeError(ErrorCode::FileUnsupportedFormat, "error.plugin.ipc_oversized",
                      "IPC frame exceeds maximum size", false));
    }

    std::vector<std::uint8_t> out;
    out.reserve(4U + body.size());
    writeU32(out, static_cast<std::uint32_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return Result<std::vector<std::uint8_t>>::ok(std::move(out));
}

Result<IpcFrame> decodeIpcFrame(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 4U || bytes.size() > kMaxIpcFrameBytes) {
        return Result<IpcFrame>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.ipc_invalid",
                                               "IPC frame size out of bounds", false));
    }
    std::size_t offset = 0;
    std::uint32_t bodyLen = 0;
    if (!readU32(bytes, offset, bodyLen) || offset + bodyLen != bytes.size()) {
        return Result<IpcFrame>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.ipc_invalid",
                                               "IPC length prefix mismatch", false));
    }

    IpcFrame frame;
    if (!readU16(bytes, offset, frame.version) || frame.version != kIpcProtocolVersion) {
        return Result<IpcFrame>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.ipc_invalid",
                                               "Unsupported IPC frame version", false));
    }
    if (!readU64(bytes, offset, frame.sequenceId) ||
        !readString(bytes, offset, 128U, frame.capability) ||
        !readString(bytes, offset, 128U, frame.method) ||
        !readString(bytes, offset, static_cast<std::uint32_t>(kMaxIpcFrameBytes), frame.payload) ||
        offset != bytes.size()) {
        return Result<IpcFrame>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.ipc_invalid",
                                               "Malformed IPC frame body", false));
    }
    if (frame.capability.empty() || frame.method.empty()) {
        return Result<IpcFrame>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.ipc_invalid",
                                               "Empty IPC capability or method", false));
    }

    return Result<IpcFrame>::ok(std::move(frame));
}

CapabilityBroker::CapabilityBroker(std::function<std::uint64_t()> clockMs)
    : clockMs_(std::move(clockMs)) {
    if (!clockMs_) {
        clockMs_ = [this]() {
            monotonicFallbackMs_ += 1ULL;
            return monotonicFallbackMs_;
        };
    }
}

void CapabilityBroker::grantCapability(std::string_view pluginId, std::string_view capability) {
    if (!isKnownCapability(capability)) {
        return;
    }
    plugins_[std::string(pluginId)].grants.insert(std::string(capability));
}

void CapabilityBroker::revokeCapability(std::string_view pluginId, std::string_view capability) {
    if (const auto it = plugins_.find(std::string(pluginId)); it != plugins_.end()) {
        it->second.grants.erase(std::string(capability));
    }
}

void CapabilityBroker::revokeAll(std::string_view pluginId) {
    if (const auto it = plugins_.find(std::string(pluginId)); it != plugins_.end()) {
        it->second.grants.clear();
        it->second.allowedHosts.clear();
    }
}

bool CapabilityBroker::hasCapability(std::string_view pluginId, std::string_view capability) const {
    const auto it = plugins_.find(std::string(pluginId));
    return it != plugins_.end() && it->second.grants.contains(std::string(capability));
}

void CapabilityBroker::setNetworkAllowlist(std::string_view pluginId,
                                           std::vector<std::string> hosts) {
    auto& state = plugins_[std::string(pluginId)];
    state.allowedHosts.clear();
    for (const auto& host : hosts) {
        const auto lower = toLowerAscii(host);
        if (!isPrivateOrLocalHost(lower)) {
            state.allowedHosts.insert(lower);
        }
    }
}

void CapabilityBroker::registerHandler(std::string_view capability, std::string_view method,
                                       HandlerFn handler) {
    handlers_.insert_or_assign(handlerKey(capability, method), std::move(handler));
}

Result<std::string> CapabilityBroker::handleIpcCall(std::string_view pluginId,
                                                    std::span<const std::uint8_t> rawFrame) {
    const auto frameRes = decodeIpcFrame(rawFrame);
    if (frameRes.isErr()) {
        recordAudit(pluginId, "ipc.decode", "decode", false, frameRes.error().diagnosticDetail);
        return Result<std::string>::err(frameRes.error());
    }
    const IpcFrame& frame = frameRes.value();

    if (denyAllMode_) {
        recordAudit(pluginId, frame.capability, frame.method, false, "Blocked by deny-all mode");
        return Result<std::string>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.plugin.deny_all",
                      "Plugins are disabled or in deny-all mode", false));
    }

    auto& state = plugins_[std::string(pluginId)];
    if (frame.sequenceId == 0 || frame.sequenceId <= state.lastSequenceId) {
        recordAudit(pluginId, frame.capability, frame.method, false,
                    "Replayed or invalid sequenceId");
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.plugin.ipc_replay",
                                                  "Replayed or zero IPC sequenceId", false));
    }
    state.lastSequenceId = frame.sequenceId;

    if (!isKnownCapability(frame.capability) || !state.grants.contains(frame.capability)) {
        recordAudit(pluginId, frame.capability, frame.method, false, "Capability not granted");
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.plugin.capability_denied",
                                                  "Requested capability is not granted", false));
    }

    const std::uint64_t nowMs = clockMs_();
    if (nowMs >= state.windowStartMs + 1000ULL) {
        state.windowStartMs = nowMs;
        state.callsInWindow = 0;
    }
    if (state.callsInWindow >= maxCallsPerSecond_) {
        recordAudit(pluginId, frame.capability, frame.method, false, "Rate limit exceeded");
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.plugin.rate_limited",
                                                  "IPC capability rate limit exceeded", true));
    }
    ++state.callsInWindow;

    const auto argCheck =
        validateCallArguments(state, frame.capability, frame.method, frame.payload);
    if (argCheck.isErr()) {
        recordAudit(pluginId, frame.capability, frame.method, false,
                    argCheck.error().diagnosticDetail);
        return Result<std::string>::err(argCheck.error());
    }

    const auto hIt = handlers_.find(handlerKey(frame.capability, frame.method));
    if (hIt == handlers_.end() || !hIt->second) {
        recordAudit(pluginId, frame.capability, frame.method, false, "Unknown capability method");
        return Result<std::string>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                  "error.plugin.unknown_method",
                                                  "Unknown capability method", false));
    }

    auto result = hIt->second(pluginId, frame.payload);

    // Re-check grant after handler returns to enforce immediate in-flight revocation.
    if (!hasCapability(pluginId, frame.capability)) {
        recordAudit(pluginId, frame.capability, frame.method, false,
                    "Capability revoked while call was in flight");
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.plugin.capability_revoked",
                                                  "Capability revoked during call", false));
    }

    if (result.isErr()) {
        recordAudit(pluginId, frame.capability, frame.method, false,
                    result.error().diagnosticDetail);
        return result;
    }

    recordAudit(pluginId, frame.capability, frame.method, true, "Allowed");
    return result;
}

Result<void> CapabilityBroker::validateCallArguments(const PluginBrokerState& state,
                                                     std::string_view capability,
                                                     std::string_view method,
                                                     std::string_view payload) const {
    if (capability == "network.allowlisted_http" && method == "get") {
        constexpr std::string_view kHttpsPrefix = "https://";
        if (!payload.starts_with(kHttpsPrefix)) {
            return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                               "error.plugin.network_https_only",
                                               "Only HTTPS URLs are permitted", false));
        }
        const auto afterScheme = payload.substr(kHttpsPrefix.size());
        const auto slash = afterScheme.find('/');
        const auto hostPort =
            (slash == std::string_view::npos) ? afterScheme : afterScheme.substr(0, slash);
        const auto colon = hostPort.find(':');
        const auto host =
            toLowerAscii((colon == std::string_view::npos) ? hostPort : hostPort.substr(0, colon));
        if (isPrivateOrLocalHost(host) || !state.allowedHosts.contains(host)) {
            return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                               "error.plugin.network_host_blocked",
                                               "Target host is not in plugin allowlist", false));
        }
    } else if (capability == "storage.plugin_kv") {
        if (payload.empty() || payload.find("..") != std::string_view::npos ||
            payload.find('/') != std::string_view::npos) {
            return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                               "error.plugin.storage_key_invalid",
                                               "Invalid plugin storage key", false));
        }
    }
    return Result<void>::ok();
}

void CapabilityBroker::recordAudit(std::string_view pluginId, std::string_view capability,
                                   std::string_view method, bool allowed, std::string detail) {
    auditLog_.push_back(CapabilityAuditEntry{
        clockMs_(),
        std::string(pluginId),
        std::string(capability),
        std::string(method),
        allowed,
        std::move(detail),
    });
}

} // namespace aurora::plugins
