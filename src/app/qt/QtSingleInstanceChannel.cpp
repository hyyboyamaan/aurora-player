#include "aurora/app/qt/QtSingleInstanceChannel.hpp"

#include <QByteArray>
#include <QDir>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QString>

namespace aurora::app::qt {

QtSingleInstanceChannel::~QtSingleInstanceChannel() {
    stopServer();
    releaseLock();
}

std::string QtSingleInstanceChannel::lockFilePathForKey(std::string_view key) {
    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDir.isEmpty()) {
        runtimeDir = QDir::tempPath();
    }
    const QString safeKey = QString::fromUtf8(key.data(), static_cast<qsizetype>(key.size()));
    return (runtimeDir + QLatin1Char('/') + safeKey + QStringLiteral(".lock")).toStdString();
}

std::string QtSingleInstanceChannel::serverNameForKey(std::string_view key) {
    return std::string(key);
}

bool QtSingleInstanceChannel::tryAcquireLock(std::string_view key, bool& outStaleRecovered) {
    outStaleRecovered = false;
    const QString lockPath = QString::fromStdString(lockFilePathForKey(key));
    auto candidate = std::make_unique<QLockFile>(lockPath);
    candidate->setStaleLockTime(0);
    if (candidate->tryLock(0)) {
        lockFile_ = std::move(candidate);
        return true;
    }
    if (candidate->error() == QLockFile::LockFailedError && candidate->removeStaleLockFile() &&
        candidate->tryLock(0)) {
        outStaleRecovered = true;
        lockFile_ = std::move(candidate);
        return true;
    }
    return false;
}

bool QtSingleInstanceChannel::breakStaleLock(std::string_view key) {
    const QString lockPath = QString::fromStdString(lockFilePathForKey(key));
    QLockFile probe(lockPath);
    probe.setStaleLockTime(0);
    const bool removed = probe.removeStaleLockFile();
    QLocalServer::removeServer(QString::fromStdString(serverNameForKey(key)));
    return removed || !QFile::exists(lockPath);
}

bool QtSingleInstanceChannel::startServer(std::string_view key,
                                          std::function<void(std::string_view)> onMessage) {
    stopServer();
    onMessage_ = std::move(onMessage);

    const QString srvName = QString::fromStdString(serverNameForKey(key));
    QLocalServer::removeServer(srvName);

    server_ = std::make_unique<QLocalServer>();
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    QObject::connect(server_.get(), &QLocalServer::newConnection, server_.get(), [this]() {
        while (server_ && server_->hasPendingConnections()) {
            QLocalSocket* client = server_->nextPendingConnection();
            if (client == nullptr) {
                continue;
            }
            QObject::connect(client, &QLocalSocket::readyRead, client, [this, client]() {
                if (client->bytesAvailable() >
                    static_cast<qint64>(ForwardedLaunchRequest::kMaxPayloadBytes)) {
                    client->abort();
                    client->deleteLater();
                    return;
                }
                const QByteArray data =
                    client->read(static_cast<qint64>(ForwardedLaunchRequest::kMaxPayloadBytes) + 1);
                if (data.size() <=
                        static_cast<qsizetype>(ForwardedLaunchRequest::kMaxPayloadBytes) &&
                    onMessage_) {
                    onMessage_(
                        std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
                }
                client->disconnectFromServer();
                client->deleteLater();
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        }
    });

    if (!server_->listen(srvName)) {
        server_.reset();
        return false;
    }
    return true;
}

void QtSingleInstanceChannel::stopServer() {
    if (server_) {
        server_->close();
        server_.reset();
    }
    onMessage_ = nullptr;
}

void QtSingleInstanceChannel::releaseLock() {
    if (lockFile_) {
        lockFile_->unlock();
        lockFile_.reset();
    }
}

bool QtSingleInstanceChannel::sendMessageToPrimary(std::string_view key, std::string_view payload,
                                                   int timeoutMs) {
    if (payload.size() > ForwardedLaunchRequest::kMaxPayloadBytes) {
        return false;
    }
    QLocalSocket socket;
    socket.connectToServer(QString::fromStdString(serverNameForKey(key)));
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }
    const qint64 written = socket.write(payload.data(), static_cast<qint64>(payload.size()));
    if (written != static_cast<qint64>(payload.size())) {
        return false;
    }
    if (!socket.waitForBytesWritten(timeoutMs)) {
        return false;
    }
    socket.disconnectFromServer();
    return true;
}

} // namespace aurora::app::qt
