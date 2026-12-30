#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace aurora::plugins {

inline constexpr std::uint16_t kIpcProtocolVersion = 1;
inline constexpr std::size_t kMaxIpcFrameBytes = 65536;

struct IpcFrame final {
    std::uint16_t version{kIpcProtocolVersion};
    std::uint64_t sequenceId{0};
    std::string capability;
    std::string method;
    std::string payload;
};

struct CapabilityAuditEntry final {
    std::uint64_t timestampMs{0};
    std::string pluginId;
    std::string capability;
    std::string method;
    bool allowed{false};
    std::string detail;
};

[[nodiscard]] domain::errors::Result<std::vector<std::uint8_t>>
encodeIpcFrame(const IpcFrame& frame);
[[nodiscard]] domain::errors::Result<IpcFrame> decodeIpcFrame(std::span<const std::uint8_t> bytes);

class CapabilityBroker final {
  public:
    using HandlerFn = std::function<domain::errors::Result<std::string>(std::string_view pluginId,
                                                                        std::string_view payload)>;

    explicit CapabilityBroker(std::function<std::uint64_t()> clockMs = nullptr);

    void setDenyAllMode(bool denyAll) noexcept {
        denyAllMode_ = denyAll;
    }
    [[nodiscard]] bool denyAllMode() const noexcept {
        return denyAllMode_;
    }

    void setMaxCallsPerSecond(std::uint32_t maxCalls) noexcept {
        maxCallsPerSecond_ = maxCalls;
    }

    void grantCapability(std::string_view pluginId, std::string_view capability);
    void revokeCapability(std::string_view pluginId, std::string_view capability);
    void revokeAll(std::string_view pluginId);
    [[nodiscard]] bool hasCapability(std::string_view pluginId, std::string_view capability) const;

    void setNetworkAllowlist(std::string_view pluginId, std::vector<std::string> hosts);
    void registerHandler(std::string_view capability, std::string_view method, HandlerFn handler);

    [[nodiscard]] domain::errors::Result<std::string>
    handleIpcCall(std::string_view pluginId, std::span<const std::uint8_t> rawFrame);

    [[nodiscard]] const std::vector<CapabilityAuditEntry>& auditLog() const noexcept {
        return auditLog_;
    }
    void clearAuditLog() noexcept {
        auditLog_.clear();
    }

  private:
    struct PluginBrokerState final {
        std::unordered_set<std::string> grants;
        std::unordered_set<std::string> allowedHosts;
        std::uint64_t lastSequenceId{0};
        std::uint64_t windowStartMs{0};
        std::uint32_t callsInWindow{0};
    };

    void recordAudit(std::string_view pluginId, std::string_view capability,
                     std::string_view method, bool allowed, std::string detail);
    [[nodiscard]] domain::errors::Result<void>
    validateCallArguments(const PluginBrokerState& state, std::string_view capability,
                          std::string_view method, std::string_view payload) const;

    std::function<std::uint64_t()> clockMs_;
    std::uint64_t monotonicFallbackMs_{0};
    bool denyAllMode_{false};
    std::uint32_t maxCallsPerSecond_{60};
    std::unordered_map<std::string, PluginBrokerState> plugins_;
    std::unordered_map<std::string, HandlerFn> handlers_;
    std::vector<CapabilityAuditEntry> auditLog_;
};

} // namespace aurora::plugins
