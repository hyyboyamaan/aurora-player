#include "aurora/app/playback/EngineSupervisor.hpp"

#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/Redaction.hpp"

#include <fstream>
#include <utility>

namespace aurora::app::playback {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::redactSensitiveText;
using domain::errors::Result;

} // namespace

EngineSupervisor::EngineSupervisor(EngineSupervisorConfig config) : config_(config) {}

void EngineSupervisor::setActiveItem(std::string itemId) {
    if (activeItemId_ != itemId) {
        activeItemId_ = std::move(itemId);
        itemRetries_ = 0;
        lastPositionMs_ = 0;
        status_ = EngineHealthStatus::Healthy;
    }
}

void EngineSupervisor::beginCommand(std::uint64_t nowMs) noexcept {
    commandInFlight_ = true;
    commandStartMs_ = nowMs;
}

void EngineSupervisor::endCommand() noexcept {
    commandInFlight_ = false;
}

bool EngineSupervisor::isCommandTimedOut(std::uint64_t nowMs) const noexcept {
    return commandInFlight_ && nowMs >= commandStartMs_ &&
           (nowMs - commandStartMs_) > config_.commandTimeoutMs;
}

Result<void> EngineSupervisor::recoverFromFault(
    std::string_view faultReason, const std::function<Result<void>()>& recreateEngine,
    const std::function<Result<void>(std::int64_t)>& restorePosition) {
    commandInFlight_ = false;
    status_ = EngineHealthStatus::Crashed;

    if (itemRetries_ >= config_.maxRetriesPerItem ||
        sessionRetries_ >= config_.maxRetriesPerSession) {
        status_ = EngineHealthStatus::Escalated;
        lastEscalation_ = RecoveryEscalation{
            "error.playback.engine_recovery_exhausted",
            redactSensitiveText(faultReason),
            {"Retry", "Choose another", "Open diagnostics"},
        };
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           lastEscalation_.userMessageKey, lastEscalation_.detail,
                                           false));
    }

    ++itemRetries_;
    ++sessionRetries_;

    if (!recreateEngine) {
        status_ = EngineHealthStatus::Escalated;
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.engine_recreate_missing",
                                           "No engine factory available", false));
    }

    auto createRes = recreateEngine();
    if (createRes.isErr()) {
        status_ = EngineHealthStatus::Escalated;
        lastEscalation_ = RecoveryEscalation{
            "error.playback.engine_recreate_failed",
            redactSensitiveText(createRes.error().diagnosticDetail),
            {"Retry", "Choose another", "Open diagnostics"},
        };
        return createRes;
    }

    if (restorePosition && lastPositionMs_ > 0) {
        auto restoreRes = restorePosition(lastPositionMs_);
        if (restoreRes.isErr()) {
            status_ = EngineHealthStatus::Escalated;
            return restoreRes;
        }
    }

    status_ = EngineHealthStatus::Healthy;
    return Result<void>::ok();
}

Result<std::filesystem::path>
LocalCrashReporter::writeRedactedReport(const std::filesystem::path& crashDir,
                                        std::string_view reason,
                                        const std::vector<std::string>& contextLines) {
    std::error_code ec;
    std::filesystem::create_directories(crashDir, ec);
    if (ec) {
        return Result<std::filesystem::path>::err(
            makeError(ErrorCode::FileReadFailed, "error.diagnostics.crash_write_failed",
                      "Failed to create crash report directory", false));
    }

    const auto reportPath = crashDir / "aurora-crash-report.txt";
    const auto tmpPath = crashDir / "aurora-crash-report.txt.tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return Result<std::filesystem::path>::err(
                makeError(ErrorCode::FileReadFailed, "error.diagnostics.crash_write_failed",
                          "Failed to open crash report for writing", false));
        }
        ofs << "reason=" << redactSensitiveText(reason) << "\n";
        for (const auto& line : contextLines) {
            ofs << redactSensitiveText(line) << "\n";
        }
        ofs.flush();
        if (!ofs.good()) {
            return Result<std::filesystem::path>::err(
                makeError(ErrorCode::FileReadFailed, "error.diagnostics.crash_write_failed",
                          "Failed to flush crash report", false));
        }
    }

    std::filesystem::rename(tmpPath, reportPath, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        return Result<std::filesystem::path>::err(
            makeError(ErrorCode::FileReadFailed, "error.diagnostics.crash_write_failed",
                      "Atomic crash report rename failed", false));
    }
    return Result<std::filesystem::path>::ok(reportPath);
}

} // namespace aurora::app::playback
