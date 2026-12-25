#pragma once

#include "aurora/app/CliParser.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app {

struct ForwardedLaunchRequest {
    static constexpr std::uint32_t kProtocolVersion = 1;
    static constexpr std::size_t kMaxPayloadBytes = 64 * 1024;

    bool enqueue{false};
    bool fullscreen{false};
    bool paused{false};
    std::optional<double> startSeconds;
    std::vector<std::string> targets;
};

class ILocalIpcChannel {
  public:
    virtual ~ILocalIpcChannel() = default;

    virtual bool tryAcquireLock(std::string_view key, bool& outStaleRecovered) = 0;
    virtual bool breakStaleLock(std::string_view key) = 0;
    virtual bool startServer(std::string_view key,
                             std::function<void(std::string_view)> onMessage) = 0;
    virtual void stopServer() = 0;
    virtual void releaseLock() = 0;
    virtual bool sendMessageToPrimary(std::string_view key, std::string_view payload,
                                      int timeoutMs) = 0;
};

enum class SingleInstanceOutcome {
    PrimaryAcquired,
    ForwardedToPrimary,
    IndependentInstance,
    Failed,
};

class SingleInstanceGuard {
  public:
    static constexpr int kDefaultForwardTimeoutMs = 1500;

    SingleInstanceGuard(std::string instanceKey, std::unique_ptr<ILocalIpcChannel> channel,
                        int forwardTimeoutMs = kDefaultForwardTimeoutMs);
    ~SingleInstanceGuard();

    SingleInstanceGuard(const SingleInstanceGuard&) = delete;
    SingleInstanceGuard& operator=(const SingleInstanceGuard&) = delete;

    SingleInstanceOutcome acquireOrForward(const CliOptions& options,
                                           std::function<void(ForwardedLaunchRequest)> onForwarded,
                                           bool& outStaleRecovered);

    void release();

    static std::optional<std::string> encodeRequest(const ForwardedLaunchRequest& request);
    static std::optional<ForwardedLaunchRequest> decodeRequest(std::string_view payload);
    static ForwardedLaunchRequest requestFromCliOptions(const CliOptions& options);

  private:
    std::string key_;
    std::unique_ptr<ILocalIpcChannel> channel_;
    int forwardTimeoutMs_{kDefaultForwardTimeoutMs};
    bool ownsPrimary_{false};
};

} // namespace aurora::app
