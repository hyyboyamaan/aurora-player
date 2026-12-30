#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

struct EngineSupervisorConfig final {
    std::uint64_t commandTimeoutMs{3000};
    std::uint32_t maxRetriesPerItem{2};
    std::uint32_t maxRetriesPerSession{5};
    std::uint32_t baseBackoffMs{100};
};

enum class EngineHealthStatus {
    Healthy,
    Hung,
    Crashed,
    Escalated,
};

struct RecoveryEscalation final {
    std::string userMessageKey;
    std::string detail;
    std::vector<std::string> actions{"Retry", "Choose another", "Open diagnostics"};
};

class EngineSupervisor final {
  public:
    explicit EngineSupervisor(EngineSupervisorConfig config = {});

    void setActiveItem(std::string itemId);
    void updateLastPosition(std::int64_t positionMs) noexcept {
        lastPositionMs_ = positionMs;
    }
    [[nodiscard]] std::int64_t lastPositionMs() const noexcept {
        return lastPositionMs_;
    }

    void beginCommand(std::uint64_t nowMs) noexcept;
    void endCommand() noexcept;
    [[nodiscard]] bool isCommandTimedOut(std::uint64_t nowMs) const noexcept;

    [[nodiscard]] domain::errors::Result<void> recoverFromFault(
        std::string_view faultReason,
        const std::function<domain::errors::Result<void>()>& recreateEngine,
        const std::function<domain::errors::Result<void>(std::int64_t)>& restorePosition);

    [[nodiscard]] EngineHealthStatus status() const noexcept {
        return status_;
    }
    [[nodiscard]] std::uint32_t itemRetryCount() const noexcept {
        return itemRetries_;
    }
    [[nodiscard]] std::uint32_t sessionRetryCount() const noexcept {
        return sessionRetries_;
    }
    [[nodiscard]] const RecoveryEscalation& lastEscalation() const noexcept {
        return lastEscalation_;
    }

  private:
    EngineSupervisorConfig config_;
    EngineHealthStatus status_{EngineHealthStatus::Healthy};
    std::string activeItemId_;
    std::int64_t lastPositionMs_{0};
    bool commandInFlight_{false};
    std::uint64_t commandStartMs_{0};
    std::uint32_t itemRetries_{0};
    std::uint32_t sessionRetries_{0};
    RecoveryEscalation lastEscalation_;
};

class LocalCrashReporter final {
  public:
    [[nodiscard]] static domain::errors::Result<std::filesystem::path>
    writeRedactedReport(const std::filesystem::path& crashDir, std::string_view reason,
                        const std::vector<std::string>& contextLines);
};

} // namespace aurora::app::playback
