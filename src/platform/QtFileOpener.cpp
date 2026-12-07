#include "aurora/platform/QtFileOpener.hpp"

#include "aurora/app/playback/MediaFileFilters.hpp"
#include "aurora/domain/errors/Error.hpp"

#include <QDir>
#include <QFileInfo>
#include <utility>

namespace aurora::platform {

using namespace aurora::app;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;

QtFileOpener::QtFileOpener(QObject* parent) : QObject(parent) {}

QtFileOpener::~QtFileOpener() = default;

void QtFileOpener::setInitialDirectory(std::string directory) {
    initialDirectory_ = std::move(directory);
}

std::string QtFileOpener::lastDirectory() const {
    return lastDirectory_;
}

void QtFileOpener::openFiles(FileOpenMode mode, OpenCallback onDone) {
    if (pendingCallback_) {
        auto prev = std::exchange(pendingCallback_, {});
        prev(Result<std::vector<MediaLocator>>::err(makeError(ErrorCode::PlatformDialogCancelled,
                                                              "error.platform.dialog_cancelled",
                                                              "superseded by new open request")));
    }
    pendingCallback_ = std::move(onDone);

    QStringList filters;
    for (const auto& f : aurora::app::playback::qtNameFiltersForMode(mode)) {
        filters.push_back(QString::fromStdString(f));
    }

    QUrl folderUrl;
    if (!initialDirectory_.empty()) {
        const QString dirPath = QString::fromUtf8(initialDirectory_.data(),
                                                  static_cast<qsizetype>(initialDirectory_.size()));
        if (QDir(dirPath).exists()) {
            folderUrl = QUrl::fromLocalFile(dirPath);
        }
    }

    emit dialogRequested(static_cast<int>(mode), filters, folderUrl);
}

QStringList QtFileOpener::mediaNameFilters() const {
    QStringList out;
    for (const auto& f : aurora::app::playback::qtNameFiltersForMode(FileOpenMode::MultipleMedia)) {
        out.push_back(QString::fromStdString(f));
    }
    return out;
}

QStringList QtFileOpener::subtitleNameFilters() const {
    QStringList out;
    for (const auto& f : aurora::app::playback::qtNameFiltersForMode(FileOpenMode::Subtitle)) {
        out.push_back(QString::fromStdString(f));
    }
    return out;
}

void QtFileOpener::completeSelection(const QList<QUrl>& urls) {
    auto cb = std::exchange(pendingCallback_, {});
    if (!cb) {
        return;
    }

    std::vector<MediaLocator> locators;
    locators.reserve(static_cast<std::size_t>(urls.size()));
    lastDirectory_.clear();

    for (const QUrl& url : urls) {
        QString localPath = url.isLocalFile() ? url.toLocalFile() : url.toString();
        auto locRes = MediaLocator::fromLocalPath(localPath.toUtf8().toStdString());
        if (locRes.isErr()) {
            cb(Result<std::vector<MediaLocator>>::err(locRes.error()));
            return;
        }
        if (lastDirectory_.empty()) {
            const QFileInfo info(localPath);
            const QString dir = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
            lastDirectory_ = dir.toUtf8().toStdString();
        }
        locators.push_back(std::move(locRes.value()));
    }

    cb(Result<std::vector<MediaLocator>>::ok(std::move(locators)));
}

void QtFileOpener::cancelSelection() {
    auto cb = std::exchange(pendingCallback_, {});
    if (!cb) {
        return;
    }
    cb(Result<std::vector<MediaLocator>>::err(makeError(
        ErrorCode::PlatformDialogCancelled, "error.platform.dialog_cancelled", "user cancelled")));
}

} // namespace aurora::platform
