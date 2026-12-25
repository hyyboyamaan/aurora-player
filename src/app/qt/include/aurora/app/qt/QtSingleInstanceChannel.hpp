#pragma once

#include "aurora/app/SingleInstanceGuard.hpp"

#include <QLocalServer>
#include <QLockFile>
#include <memory>
#include <string>
#include <string_view>

namespace aurora::app::qt {

class QtSingleInstanceChannel final : public ILocalIpcChannel {
  public:
    QtSingleInstanceChannel() = default;
    ~QtSingleInstanceChannel() override;

    bool tryAcquireLock(std::string_view key, bool& outStaleRecovered) override;
    bool breakStaleLock(std::string_view key) override;
    bool startServer(std::string_view key,
                     std::function<void(std::string_view)> onMessage) override;
    void stopServer() override;
    void releaseLock() override;
    bool sendMessageToPrimary(std::string_view key, std::string_view payload,
                              int timeoutMs) override;

  private:
    static std::string lockFilePathForKey(std::string_view key);
    static std::string serverNameForKey(std::string_view key);

    std::unique_ptr<QLockFile> lockFile_;
    std::unique_ptr<QLocalServer> server_;
    std::function<void(std::string_view)> onMessage_;
};

} // namespace aurora::app::qt
