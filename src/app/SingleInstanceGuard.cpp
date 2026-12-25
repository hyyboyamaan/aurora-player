#include "aurora/app/SingleInstanceGuard.hpp"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace aurora::app {
namespace {

constexpr std::string_view kProtocolHeader = "AURORA_IPC_V1";

bool hasControlChars(std::string_view s) noexcept {
    for (const char ch : s) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || uch == 0x7F) {
            return true;
        }
    }
    return false;
}

bool parseBoolField(std::string_view value, bool& out) noexcept {
    if (value == "0") {
        out = false;
        return true;
    }
    if (value == "1") {
        out = true;
        return true;
    }
    return false;
}

} // namespace

SingleInstanceGuard::SingleInstanceGuard(std::string instanceKey,
                                         std::unique_ptr<ILocalIpcChannel> channel,
                                         int forwardTimeoutMs)
    : key_(std::move(instanceKey)), channel_(std::move(channel)),
      forwardTimeoutMs_(forwardTimeoutMs) {}

SingleInstanceGuard::~SingleInstanceGuard() {
    release();
}

void SingleInstanceGuard::release() {
    if (ownsPrimary_ && channel_) {
        channel_->stopServer();
        channel_->releaseLock();
        ownsPrimary_ = false;
    }
}

ForwardedLaunchRequest SingleInstanceGuard::requestFromCliOptions(const CliOptions& options) {
    ForwardedLaunchRequest req;
    req.enqueue = options.enqueue;
    req.fullscreen = options.fullscreen;
    req.paused = options.paused;
    req.startSeconds = options.startSeconds;
    req.targets.reserve(options.targets.size());
    for (const auto& target : options.targets) {
        req.targets.push_back(target.resolved);
    }
    return req;
}

std::optional<std::string>
SingleInstanceGuard::encodeRequest(const ForwardedLaunchRequest& request) {
    if (request.targets.size() > CliParser::kMaxTargetCount) {
        return std::nullopt;
    }
    std::ostringstream out;
    out << kProtocolHeader << '\n';
    out << "enqueue=" << (request.enqueue ? '1' : '0') << '\n';
    out << "fullscreen=" << (request.fullscreen ? '1' : '0') << '\n';
    out << "paused=" << (request.paused ? '1' : '0') << '\n';
    if (request.startSeconds.has_value()) {
        if (!std::isfinite(*request.startSeconds) || *request.startSeconds < 0.0) {
            return std::nullopt;
        }
        out << "start=" << std::setprecision(9) << *request.startSeconds << '\n';
    } else {
        out << "start=\n";
    }
    out << "count=" << request.targets.size() << '\n';
    for (const auto& target : request.targets) {
        if (target.empty() || target.size() > CliParser::kMaxArgLength || hasControlChars(target)) {
            return std::nullopt;
        }
        out << "target=" << target << '\n';
    }
    std::string payload = out.str();
    if (payload.size() > ForwardedLaunchRequest::kMaxPayloadBytes) {
        return std::nullopt;
    }
    return payload;
}

std::optional<ForwardedLaunchRequest> SingleInstanceGuard::decodeRequest(std::string_view payload) {
    if (payload.empty() || payload.size() > ForwardedLaunchRequest::kMaxPayloadBytes) {
        return std::nullopt;
    }

    auto nextLine = [&payload](std::string_view& line) -> bool {
        if (payload.empty()) {
            return false;
        }
        const std::size_t nl = payload.find('\n');
        if (nl == std::string_view::npos) {
            line = payload;
            payload = {};
        } else {
            line = payload.substr(0, nl);
            payload = payload.substr(nl + 1);
        }
        return true;
    };

    std::string_view line;
    if (!nextLine(line) || line != kProtocolHeader) {
        return std::nullopt;
    }

    ForwardedLaunchRequest req;

    if (!nextLine(line) || !line.starts_with("enqueue=") ||
        !parseBoolField(line.substr(8), req.enqueue)) {
        return std::nullopt;
    }
    if (!nextLine(line) || !line.starts_with("fullscreen=") ||
        !parseBoolField(line.substr(11), req.fullscreen)) {
        return std::nullopt;
    }
    if (!nextLine(line) || !line.starts_with("paused=") ||
        !parseBoolField(line.substr(7), req.paused)) {
        return std::nullopt;
    }
    if (!nextLine(line) || !line.starts_with("start=")) {
        return std::nullopt;
    }
    const std::string_view startVal = line.substr(6);
    if (!startVal.empty()) {
        double secs = 0.0;
        const auto [ptr, ec] =
            std::from_chars(startVal.data(), startVal.data() + startVal.size(), secs);
        if (ec != std::errc{} || ptr != startVal.data() + startVal.size() || !std::isfinite(secs) ||
            secs < 0.0) {
            return std::nullopt;
        }
        req.startSeconds = secs;
    }

    if (!nextLine(line) || !line.starts_with("count=")) {
        return std::nullopt;
    }
    const std::string_view countVal = line.substr(6);
    std::size_t count = 0;
    const auto [cPtr, cEc] =
        std::from_chars(countVal.data(), countVal.data() + countVal.size(), count);
    if (cEc != std::errc{} || cPtr != countVal.data() + countVal.size() ||
        count > CliParser::kMaxTargetCount) {
        return std::nullopt;
    }

    req.targets.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        if (!nextLine(line) || !line.starts_with("target=")) {
            return std::nullopt;
        }
        const std::string_view target = line.substr(7);
        if (target.empty() || target.size() > CliParser::kMaxArgLength || hasControlChars(target)) {
            return std::nullopt;
        }
        req.targets.emplace_back(target);
    }

    if (!payload.empty()) {
        return std::nullopt;
    }
    return req;
}

SingleInstanceOutcome
SingleInstanceGuard::acquireOrForward(const CliOptions& options,
                                      std::function<void(ForwardedLaunchRequest)> onForwarded,
                                      bool& outStaleRecovered) {
    outStaleRecovered = false;

    if (options.newInstance) {
        return SingleInstanceOutcome::IndependentInstance;
    }
    if (!channel_ || key_.empty()) {
        return SingleInstanceOutcome::Failed;
    }

    auto startPrimaryServer = [this, &onForwarded]() -> bool {
        return channel_->startServer(key_, [cb = std::move(onForwarded)](std::string_view raw) {
            if (auto decoded = decodeRequest(raw); decoded.has_value()) {
                if (cb) {
                    cb(std::move(*decoded));
                }
            }
        });
    };

    if (channel_->tryAcquireLock(key_, outStaleRecovered)) {
        if (!startPrimaryServer()) {
            channel_->releaseLock();
            return SingleInstanceOutcome::Failed;
        }
        ownsPrimary_ = true;
        return SingleInstanceOutcome::PrimaryAcquired;
    }

    const auto encoded = encodeRequest(requestFromCliOptions(options));
    if (encoded.has_value() && channel_->sendMessageToPrimary(key_, *encoded, forwardTimeoutMs_)) {
        return SingleInstanceOutcome::ForwardedToPrimary;
    }

    // Primary appears hung or dead without cleaning up its lock: attempt recovery.
    if (channel_->breakStaleLock(key_)) {
        bool secondStale = false;
        if (channel_->tryAcquireLock(key_, secondStale)) {
            outStaleRecovered = true;
            if (!startPrimaryServer()) {
                channel_->releaseLock();
                return SingleInstanceOutcome::Failed;
            }
            ownsPrimary_ = true;
            return SingleInstanceOutcome::PrimaryAcquired;
        }
    }

    return SingleInstanceOutcome::Failed;
}

} // namespace aurora::app
