#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include "aurora/app/playback/MediaFileFilters.hpp"
#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>
#include <variant>

namespace aurora::ui::bridge {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

namespace {

class SteadySystemClock final : public aurora::app::IClock {
  public:
    [[nodiscard]] std::int64_t nowEpochMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch())
            .count();
    }

    [[nodiscard]] std::int64_t steadyNowMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
};

constexpr int kMinSkipSeconds = 1;
constexpr int kMaxSkipSeconds = 300;
constexpr double kMinCustomSpeed = 0.25;
constexpr double kMaxCustomSpeed = 4.0;
constexpr std::string_view kHistorySettingKey = "privacy.recordHistory";
constexpr std::string_view kLastDirSettingKey = "ui.lastOpenDirectory";

QString toLocalPathString(const QString& pathOrUrl) {
    QString localPath = pathOrUrl.trimmed();
    const QUrl parsed(localPath);
    if (parsed.isValid() && parsed.isLocalFile()) {
        localPath = parsed.toLocalFile();
    }
    return localPath;
}

QString inlineReasonForError(const Error& err) {
    switch (err.code) {
    case ErrorCode::FileNotFound:
        return QStringLiteral("Cannot open file: missing");
    case ErrorCode::FilePermissionDenied:
        return QStringLiteral("Cannot open file: permission denied");
    case ErrorCode::FileUnsupportedFormat:
        return QStringLiteral("Cannot open file: unknown or unsupported format");
    case ErrorCode::FileReadFailed:
        return QStringLiteral("Cannot open file: unreadable");
    default:
        return QStringLiteral("Cannot open file");
    }
}

} // namespace

PlaybackViewModel::PlaybackViewModel(aurora::app::IPlaybackService* service,
                                     aurora::app::concurrency::IDispatcher* uiDispatcher,
                                     QObject* parent)
    : QObject(parent), service_(service), uiDispatcher_(uiDispatcher),
      seekClock_(std::make_unique<SteadySystemClock>()), seekBarModel_(seekClock_.get(), 100) {
    if (service_ != nullptr) {
        const auto caps = service_->capabilities();
        seekSupported_ = caps.has(PlaybackCapability::Seek);
        speedSupported_ = caps.has(PlaybackCapability::Speed);
        pitchCorrectionSupported_ = caps.has(PlaybackCapability::PitchCorrection);
        seekBarModel_.setSeekable(seekSupported_);
    }
}

PlaybackViewModel::~PlaybackViewModel() {
    if (dropCancelFlag_) {
        dropCancelFlag_->store(true, std::memory_order_relaxed);
    }
    if (dropWorker_.joinable()) {
        dropWorker_.join();
    }
}

void PlaybackViewModel::setSettingsStore(aurora::app::ISettingsStore* store) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSettingsStore");
    settingsStore_ = store;
    if (settingsStore_ == nullptr) {
        return;
    }
    bool nextHistory = false;
    if (auto res = settingsStore_->get(kHistorySettingKey); res.isOk() && res.value().has_value()) {
        if (const auto* b = std::get_if<bool>(&*res.value())) {
            nextHistory = *b;
        }
    }
    setHistoryEnabled(nextHistory);
    if (historyEnabled_) {
        if (auto res = settingsStore_->get(kLastDirSettingKey);
            res.isOk() && res.value().has_value()) {
            if (const auto* s = std::get_if<std::string>(&*res.value())) {
                const QString dir = QString::fromUtf8(s->data(), static_cast<qsizetype>(s->size()));
                if (lastOpenDirectory_ != dir) {
                    lastOpenDirectory_ = dir;
                    emit lastOpenDirectoryChanged();
                }
            }
        }
    }
}

QStringList PlaybackViewModel::mediaNameFilters() const {
    QStringList out;
    for (const auto& f :
         aurora::app::playback::qtNameFiltersForMode(aurora::app::FileOpenMode::MultipleMedia)) {
        out.push_back(QString::fromStdString(f));
    }
    return out;
}

void PlaybackViewModel::setPlayFirstEnqueueRest(bool enabled) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setPlayFirstEnqueueRest");
    if (playFirstEnqueueRest_ != enabled) {
        playFirstEnqueueRest_ = enabled;
        emit playFirstEnqueueRestChanged();
    }
}

void PlaybackViewModel::setHistoryEnabled(bool enabled) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setHistoryEnabled");
    if (historyEnabled_ != enabled) {
        historyEnabled_ = enabled;
        emit historyEnabledChanged();
    }
    if (!historyEnabled_) {
        if (!lastOpenDirectory_.isEmpty()) {
            lastOpenDirectory_.clear();
            emit lastOpenDirectoryChanged();
        }
        if (settingsStore_ != nullptr) {
            (void)settingsStore_->set(kLastDirSettingKey, std::string{});
        }
    }
}

void PlaybackViewModel::clearError() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::clearError");
    if (!errorMessageKey_.isEmpty()) {
        errorMessageKey_.clear();
        emit errorMessageKeyChanged();
    }
    if (!inlineErrorMessage_.isEmpty()) {
        inlineErrorMessage_.clear();
        emit inlineErrorMessageChanged();
    }
}

void PlaybackViewModel::setInlineError(const QString& message, const Error* err) {
    if (err != nullptr) {
        const QString nextKey = QString::fromUtf8(
            err->userMessageKey.data(), static_cast<qsizetype>(err->userMessageKey.size()));
        if (errorMessageKey_ != nextKey) {
            errorMessageKey_ = nextKey;
            emit errorMessageKeyChanged();
        }
        if (logger_ != nullptr) {
            // Log only redacted error code/message; never emit raw file paths.
            logger_->log(aurora::domain::logging::LogLevel::Warn, "open_file", err->format(false));
        }
    } else if (logger_ != nullptr && !message.isEmpty()) {
        logger_->log(aurora::domain::logging::LogLevel::Warn, "open_file", "file_open_rejected");
    }
    if (inlineErrorMessage_ != message) {
        inlineErrorMessage_ = message;
        emit inlineErrorMessageChanged();
    }
}

void PlaybackViewModel::rememberDirectoryIfAllowed(const QString& dirPath) {
    if (!historyEnabled_ || dirPath.isEmpty()) {
        return;
    }
    if (lastOpenDirectory_ != dirPath) {
        lastOpenDirectory_ = dirPath;
        emit lastOpenDirectoryChanged();
    }
    if (settingsStore_ != nullptr) {
        (void)settingsStore_->set(kLastDirSettingKey, dirPath.toUtf8().toStdString());
    }
}

void PlaybackViewModel::openSingleValidatedLocator(const MediaLocator& locator,
                                                   const QString& displayTitle) {
    if (!service_) {
        return;
    }
    setMediaTitle(displayTitle);
    setHasVideo(true);
    aurora::app::PlaybackOpenRequest request{
        .locator = locator,
        .startPosition = std::nullopt,
        .startPaused = false,
    };
    service_->open(request, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::enqueueValidatedLocator(const MediaLocator& locator,
                                                const QString& displayTitle) {
    if (!service_) {
        return;
    }
    auto itemRes = MediaItem::create("item-" + std::to_string(nextItemSeq_++), locator,
                                     displayTitle.toUtf8().toStdString());
    if (itemRes.isErr()) {
        setInlineError(QStringLiteral("Cannot enqueue file"), &itemRes.error());
        return;
    }
    const auto enqRes = service_->enqueue(std::move(itemRes.value()));
    if (enqRes.isErr()) {
        setInlineError(QStringLiteral("Cannot enqueue file"), &enqRes.error());
    }
}

void PlaybackViewModel::openLocalFile(const QString& pathOrUrl) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::openLocalFile");
    openLocalFiles(QStringList{pathOrUrl});
}

void PlaybackViewModel::openLocalFiles(const QStringList& pathsOrUrls) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::openLocalFiles");
    if (pathsOrUrls.isEmpty()) {
        return;
    }

    clearError();

    bool openedFirst = false;
    bool recordedDir = false;
    for (const QString& entry : pathsOrUrls) {
        const QString localPath = toLocalPathString(entry);
        const std::string utf8Path = localPath.toUtf8().toStdString();

        if (!recordedDir) {
            const QFileInfo fi(localPath);
            rememberDirectoryIfAllowed(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
            recordedDir = true;
        }

        const auto validRes = aurora::app::playback::validateLocalMediaFile(utf8Path);
        if (validRes.isErr()) {
            setInlineError(inlineReasonForError(validRes.error()), &validRes.error());
            continue;
        }

        auto locatorRes = MediaLocator::fromLocalPath(utf8Path);
        if (locatorRes.isErr()) {
            setInlineError(inlineReasonForError(locatorRes.error()), &locatorRes.error());
            continue;
        }

        const QString title = QFileInfo(localPath).fileName();
        if (playFirstEnqueueRest_ && !openedFirst) {
            currentMediaPath_ = localPath;
            openSingleValidatedLocator(locatorRes.value(), title);
            openedFirst = true;
        } else {
            enqueueValidatedLocator(locatorRes.value(), title);
        }
    }
}

void PlaybackViewModel::openFolder(const QString& folderPathOrUrl) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::openFolder");
    const QString localFolder = toLocalPathString(folderPathOrUrl);
    if (localFolder.isEmpty()) {
        return;
    }

    clearError();
    rememberDirectoryIfAllowed(QDir(localFolder).absolutePath());

    const auto filesRes =
        aurora::app::playback::enumerateSupportedFolderMedia(localFolder.toUtf8().toStdString());
    if (filesRes.isErr()) {
        setInlineError(inlineReasonForError(filesRes.error()), &filesRes.error());
        return;
    }

    if (filesRes.value().empty()) {
        setInlineError(QStringLiteral("No supported media files found in folder"));
        return;
    }

    QStringList paths;
    paths.reserve(static_cast<qsizetype>(filesRes.value().size()));
    for (const auto& p : filesRes.value()) {
        paths.push_back(QString::fromUtf8(p.data(), static_cast<qsizetype>(p.size())));
    }
    openLocalFiles(paths);
}

void PlaybackViewModel::requestOpenFiles(bool multiSelect) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::requestOpenFiles");
    if (fileOpener_ != nullptr) {
        fileOpener_->setInitialDirectory(historyEnabled_ ? lastOpenDirectory_.toUtf8().toStdString()
                                                         : std::string{});
        const auto mode = multiSelect ? aurora::app::FileOpenMode::MultipleMedia
                                      : aurora::app::FileOpenMode::SingleMedia;
        fileOpener_->openFiles(mode, [this](Result<std::vector<MediaLocator>> res) {
            dispatchToUi([this, res = std::move(res)]() {
                if (res.isErr()) {
                    if (res.error().code != ErrorCode::PlatformDialogCancelled) {
                        setInlineError(inlineReasonForError(res.error()), &res.error());
                    }
                    return;
                }
                QStringList paths;
                for (const auto& loc : res.value()) {
                    const auto sv = loc.rawString();
                    paths.push_back(
                        QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size())));
                }
                openLocalFiles(paths);
            });
        });
        return;
    }

    const QUrl initialFolder = (historyEnabled_ && !lastOpenDirectory_.isEmpty())
                                   ? QUrl::fromLocalFile(lastOpenDirectory_)
                                   : QUrl{};
    emit openFileDialogRequested(multiSelect, mediaNameFilters(), initialFolder);
}

void PlaybackViewModel::requestOpenFolder() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::requestOpenFolder");
    if (fileOpener_ != nullptr) {
        fileOpener_->setInitialDirectory(historyEnabled_ ? lastOpenDirectory_.toUtf8().toStdString()
                                                         : std::string{});
        fileOpener_->openFiles(
            aurora::app::FileOpenMode::Folder, [this](Result<std::vector<MediaLocator>> res) {
                dispatchToUi([this, res = std::move(res)]() {
                    if (res.isErr()) {
                        if (res.error().code != ErrorCode::PlatformDialogCancelled) {
                            setInlineError(inlineReasonForError(res.error()), &res.error());
                        }
                        return;
                    }
                    if (!res.value().empty()) {
                        const auto sv = res.value().front().rawString();
                        openFolder(QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size())));
                    }
                });
            });
        return;
    }

    const QUrl initialFolder = (historyEnabled_ && !lastOpenDirectory_.isEmpty())
                                   ? QUrl::fromLocalFile(lastOpenDirectory_)
                                   : QUrl{};
    emit openFolderDialogRequested(initialFolder);
}

void PlaybackViewModel::cancelDropProcessing() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::cancelDropProcessing");
    ++dropGeneration_;
    if (dropCancelFlag_) {
        dropCancelFlag_->store(true, std::memory_order_relaxed);
    }
    if (dropWorker_.joinable()) {
        dropWorker_.join();
    }
    if (dropProcessing_) {
        dropProcessing_ = false;
        dropStatusText_ = QStringLiteral("Drop cancelled");
        emit dropProgressChanged();
    }
}

void PlaybackViewModel::handleDroppedUrls(const QStringList& urls) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::handleDroppedUrls");
    cancelDropProcessing();
    clearError();

    if (urls.isEmpty()) {
        return;
    }

    std::vector<std::string> localPaths;
    std::size_t rejectedSchemeCount = 0;
    std::size_t rejectedLongPathCount = 0;
    bool truncatedByCap = false;

    const qsizetype limit =
        std::min<qsizetype>(urls.size(), static_cast<qsizetype>(dropLimits_.maxDroppedUrls));
    if (urls.size() > limit) {
        truncatedByCap = true;
    }

    for (qsizetype i = 0; i < limit; ++i) {
        const QString raw = urls[i].trimmed();
        if (raw.isEmpty()) {
            continue;
        }
        if (static_cast<std::size_t>(raw.toUtf8().size()) > dropLimits_.maxPathLength) {
            ++rejectedLongPathCount;
            continue;
        }

        const QUrl parsed(raw);
        const bool isFileScheme =
            parsed.isValid() &&
            parsed.scheme().compare(QStringLiteral("file"), Qt::CaseInsensitive) == 0 &&
            parsed.isLocalFile() &&
            (parsed.host().isEmpty() ||
             parsed.host().compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0);
        if (!isFileScheme) {
            ++rejectedSchemeCount;
            continue;
        }

        const QString local = parsed.toLocalFile();
        const std::string utf8 = local.toUtf8().toStdString();
        if (utf8.size() > dropLimits_.maxPathLength) {
            ++rejectedLongPathCount;
            continue;
        }
        localPaths.push_back(utf8);
    }

    if (localPaths.empty()) {
        aurora::app::playback::DropBatchResult emptyRes;
        emptyRes.truncatedByCap = truncatedByCap;
        applyDropBatchResult(emptyRes, rejectedSchemeCount, rejectedLongPathCount);
        return;
    }

    const std::uint64_t gen = ++dropGeneration_;
    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    dropCancelFlag_ = cancelFlag;
    dropProcessing_ = true;
    dropProcessedCount_ = 0;
    dropMediaCount_ = 0;
    dropStatusText_ = QStringLiteral("Scanning dropped items...");
    emit dropProgressChanged();

    const aurora::app::playback::DropLimits limits = dropLimits_;
    dropWorker_ = std::thread([this, gen, localPaths = std::move(localPaths), limits, cancelFlag,
                               rejectedSchemeCount, rejectedLongPathCount, truncatedByCap]() {
        auto res = aurora::app::playback::processDroppedLocalPaths(
            localPaths, limits, cancelFlag.get(),
            [this, gen, cancelFlag](std::size_t processed, std::size_t mediaFound) {
                if (cancelFlag->load(std::memory_order_relaxed)) {
                    return;
                }
                dispatchToUi([this, gen, processed, mediaFound]() {
                    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::dropProgress");
                    if (gen != dropGeneration_) {
                        return;
                    }
                    dropProcessedCount_ = static_cast<int>(processed);
                    dropMediaCount_ = static_cast<int>(mediaFound);
                    dropStatusText_ = QStringLiteral("Scanning (%1 items, %2 media)")
                                          .arg(dropProcessedCount_)
                                          .arg(dropMediaCount_);
                    emit dropProgressChanged();
                });
            });
        if (truncatedByCap) {
            res.truncatedByCap = true;
        }
        dispatchToUi(
            [this, gen, res = std::move(res), rejectedSchemeCount, rejectedLongPathCount]() {
                AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::dropComplete");
                if (gen != dropGeneration_) {
                    return;
                }
                applyDropBatchResult(res, rejectedSchemeCount, rejectedLongPathCount);
            });
    });
}

void PlaybackViewModel::applyDropBatchResult(const aurora::app::playback::DropBatchResult& result,
                                             std::size_t rejectedSchemeCount,
                                             std::size_t rejectedLongPathCount) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyDropBatchResult");
    dropProcessing_ = false;
    dropProcessedCount_ = static_cast<int>(result.mediaPaths.size() + result.subtitlePaths.size());
    dropMediaCount_ = static_cast<int>(result.mediaPaths.size());

    if (result.cancelled) {
        dropStatusText_ = QStringLiteral("Drop cancelled");
        emit dropProgressChanged();
        return;
    }

    dropStatusText_.clear();
    emit dropProgressChanged();

    bool openedAnyMedia = false;
    if (!result.mediaPaths.empty()) {
        const QString firstPath =
            QString::fromUtf8(result.mediaPaths.front().data(),
                              static_cast<qsizetype>(result.mediaPaths.front().size()));
        const QFileInfo fi(firstPath);
        rememberDirectoryIfAllowed(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());

        for (std::size_t i = 0; i < result.mediaPaths.size(); ++i) {
            const std::string& p = result.mediaPaths[i];
            auto locRes = MediaLocator::fromLocalPath(p);
            if (locRes.isErr()) {
                setInlineError(inlineReasonForError(locRes.error()), &locRes.error());
                continue;
            }
            const QString qPath = QString::fromUtf8(p.data(), static_cast<qsizetype>(p.size()));
            const QString title = QFileInfo(qPath).fileName();
            if (playFirstEnqueueRest_ && !openedAnyMedia) {
                openSingleValidatedLocator(locRes.value(), title);
                openedAnyMedia = true;
            } else {
                enqueueValidatedLocator(locRes.value(), title);
            }
        }
    }

    bool subtitleRequiresMedia = false;
    if (!result.subtitlePaths.empty()) {
        const bool canAttachSubtitle =
            service_ != nullptr && (playbackState_ != QStringLiteral("Idle") || openedAnyMedia);
        if (!canAttachSubtitle) {
            subtitleRequiresMedia = true;
        } else {
            for (const std::string& subPath : result.subtitlePaths) {
                auto locRes = MediaLocator::fromLocalPath(subPath);
                if (locRes.isErr()) {
                    setInlineError(inlineReasonForError(locRes.error()), &locRes.error());
                    continue;
                }
                service_->addExternalSubtitle(locRes.value(), true, [this](Result<void> r) {
                    if (r.isErr()) {
                        postErrorUpdate(r.error());
                    }
                });
            }
        }
    }

    const std::size_t totalLong = rejectedLongPathCount + result.rejectedLongPathCount;
    if (rejectedSchemeCount > 0) {
        setInlineError(
            QStringLiteral("Only local file:// drops are supported (network drops are blocked)"));
    } else if (totalLong > 0) {
        setInlineError(QStringLiteral("Cannot open dropped item: path exceeds maximum length"));
    } else if (result.permissionDeniedCount > 0) {
        setInlineError(QStringLiteral("Cannot open dropped item: permission denied"));
    } else if (result.missingCount > 0) {
        setInlineError(QStringLiteral("Cannot open dropped item: missing"));
    } else if (result.unsupportedFormatCount > 0) {
        setInlineError(QStringLiteral("Cannot open dropped item: unknown or unsupported format"));
    } else if (subtitleRequiresMedia) {
        setInlineError(QStringLiteral("Load a media file before dropping a subtitle"));
    } else if (result.truncatedByCap) {
        setInlineError(QStringLiteral("Dropped items capped at %1 files")
                           .arg(static_cast<int>(dropLimits_.maxFolderFiles)));
    } else if (!openedAnyMedia && result.mediaPaths.empty() && result.subtitlePaths.empty()) {
        setInlineError(QStringLiteral("No supported media files found in dropped items"));
    }
}

void PlaybackViewModel::togglePlayPause() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::togglePlayPause");
    if (playbackState_ == QStringLiteral("Playing")) {
        pause();
    } else {
        play();
    }
}

void PlaybackViewModel::play() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::play");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->play([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::pause() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::pause");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->pause([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::stop() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::stop");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->stop([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::previous() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::previous");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->previous([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::next() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::next");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->next([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::skipForward() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::skipForward");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = true,
        .exact = exactSeek_,
        .offset = std::chrono::milliseconds{static_cast<std::int64_t>(skipForwardSeconds_) * 1000},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::skipBackward() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::skipBackward");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = true,
        .exact = exactSeek_,
        .offset =
            std::chrono::milliseconds{-static_cast<std::int64_t>(skipBackwardSeconds_) * 1000},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::seekAbsoluteMs(qint64 posMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::seekAbsoluteMs");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = false,
        .exact = exactSeek_,
        .offset = std::chrono::milliseconds{posMs < 0 ? 0 : posMs},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setFullscreen(bool fullscreen) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setFullscreen");
    if (fullscreen_ != fullscreen) {
        fullscreen_ = fullscreen;
        overlayVisible_ = true;
        lastActivityMs_ = activeOverlayClock()->steadyNowMs();
        emit fullscreenChanged();
        emit overlayStateChanged();
    }
}

void PlaybackViewModel::toggleFullscreen() {
    setFullscreen(!fullscreen_);
}

void PlaybackViewModel::exitFullscreen() {
    setFullscreen(false);
}

void PlaybackViewModel::onUserActivity() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::onUserActivity");
    lastActivityMs_ = activeOverlayClock()->steadyNowMs();
    if (!overlayVisible_) {
        overlayVisible_ = true;
        emit overlayStateChanged();
    }
}

void PlaybackViewModel::tickOverlayAutoHide() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::tickOverlayAutoHide");
    if (!fullscreen_ || !overlayVisible_ || pointerOverControls_ || menuOrDialogOpen_ ||
        keyboardFocusInOverlay_ || !windowActive_) {
        return;
    }
    const std::int64_t nowMs = activeOverlayClock()->steadyNowMs();
    if (nowMs - lastActivityMs_ >= overlayAutoHideMs_) {
        overlayVisible_ = false;
        emit overlayStateChanged();
    }
}

void PlaybackViewModel::setOverlayAutoHideMs(int ms) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setOverlayAutoHideMs");
    const int clamped = std::clamp(ms, 500, 30000);
    if (overlayAutoHideMs_ != clamped) {
        overlayAutoHideMs_ = clamped;
        emit overlayConfigChanged();
    }
}

void PlaybackViewModel::setPointerOverControls(bool over) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setPointerOverControls");
    if (pointerOverControls_ != over) {
        pointerOverControls_ = over;
        lastActivityMs_ = activeOverlayClock()->steadyNowMs();
        emit overlayInteractionChanged();
    }
}

void PlaybackViewModel::setMenuOrDialogOpen(bool open) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setMenuOrDialogOpen");
    if (menuOrDialogOpen_ != open) {
        menuOrDialogOpen_ = open;
        lastActivityMs_ = activeOverlayClock()->steadyNowMs();
        emit overlayInteractionChanged();
    }
}

void PlaybackViewModel::setKeyboardFocusInOverlay(bool focused) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setKeyboardFocusInOverlay");
    if (keyboardFocusInOverlay_ != focused) {
        keyboardFocusInOverlay_ = focused;
        lastActivityMs_ = activeOverlayClock()->steadyNowMs();
        emit overlayInteractionChanged();
    }
}

void PlaybackViewModel::setWindowActive(bool active) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setWindowActive");
    if (windowActive_ != active) {
        windowActive_ = active;
        if (!active) {
            overlayVisible_ = true;
        }
        emit overlayStateChanged();
    }
}

void PlaybackViewModel::setSubtitleBottomMarginPx(int marginPx) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSubtitleBottomMarginPx");
    // TODO(106): replace hardcoded 0..500 clamp with a configurable max once Slice 106
    // owns subtitle bottom margin. mpv 0.42 sub-margin-y is unbounded in practice;
    // 500 here is a temporary guard against absurd QML values.
    const int clamped = std::clamp(marginPx, 0, 500);
    if (subtitleBottomMarginPx_ != clamped) {
        subtitleBottomMarginPx_ = clamped;
        if (service_) {
            (void)service_->setSubtitleMarginY(clamped);
        }
        emit subtitleBottomMarginPxChanged();
    }
}

void PlaybackViewModel::setUserMarginPx(int marginPx) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setUserMarginPx");
    const int clamped = std::clamp(marginPx, 0, 500);
    if (userMarginPx_ != clamped) {
        userMarginPx_ = clamped;
        emit userMarginPxChanged();
    }
}

void PlaybackViewModel::setDisplayRefreshRateHz(double hz) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setDisplayRefreshRateHz");
    if (!std::isfinite(hz) || hz <= 0.0) {
        return;
    }
    const double clamped = std::clamp(hz, 10.0, 500.0);
    if (std::abs(displayRefreshRateHz_ - clamped) > 0.01) {
        displayRefreshRateHz_ = clamped;
        if (service_) {
            (void)service_->setDisplayRefreshRateHz(clamped);
        }
        emit displayRefreshRateHzChanged();
    }
}

void PlaybackViewModel::seekRelativeMs(qint64 deltaMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::seekRelativeMs");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = true,
        .exact = exactSeek_,
        .offset = std::chrono::milliseconds{deltaMs},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::cycleAudioTrack() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::cycleAudioTrack");
    if (!service_) {
        return;
    }
    const auto all = service_->tracks();
    std::vector<std::int64_t> audioIds;
    for (const auto& t : all) {
        if (t.kind == TrackKind::Audio) {
            audioIds.push_back(t.id);
        }
    }
    if (audioIds.empty()) {
        return;
    }
    auto it = std::find(audioIds.begin(), audioIds.end(), selectedAudioTrackId_);
    std::int64_t nextId = audioIds.front();
    if (it != audioIds.end() && std::next(it) != audioIds.end()) {
        nextId = *std::next(it);
    }
    const auto res = service_->selectTrack(TrackKind::Audio, nextId);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (selectedAudioTrackId_ != nextId) {
        selectedAudioTrackId_ = nextId;
        emit tracksChanged();
    }
}

void PlaybackViewModel::cycleSubtitleTrack() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::cycleSubtitleTrack");
    if (!service_) {
        return;
    }
    const auto all = service_->tracks();
    std::vector<std::optional<std::int64_t>> subChoices;
    for (const auto& t : all) {
        if (t.kind == TrackKind::Subtitle) {
            subChoices.emplace_back(t.id);
        }
    }
    if (subChoices.empty()) {
        return;
    }
    // Include Off (-1 / nullopt) at the end of the cycle.
    subChoices.emplace_back(std::nullopt);

    std::size_t nextIdx = 0;
    if (selectedSubtitleTrackId_ >= 0) {
        for (std::size_t i = 0; i + 1 < subChoices.size(); ++i) {
            if (subChoices[i].has_value() && *subChoices[i] == selectedSubtitleTrackId_) {
                nextIdx = i + 1;
                break;
            }
        }
    }
    const std::optional<std::int64_t> nextOpt = subChoices[nextIdx];
    const auto res = service_->selectTrack(TrackKind::Subtitle, nextOpt);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    const qint64 nextId = nextOpt.has_value() ? static_cast<qint64>(*nextOpt) : -1;
    if (selectedSubtitleTrackId_ != nextId) {
        selectedSubtitleTrackId_ = nextId;
        emit tracksChanged();
    }
}

QVariantList PlaybackViewModel::audioTracks() const {
    QVariantList out;
    if (!service_) {
        return out;
    }
    for (const auto& t : service_->tracks()) {
        if (t.kind != TrackKind::Audio) {
            continue;
        }
        QVariantMap row;
        row.insert(QStringLiteral("id"), static_cast<qint64>(t.id));
        const std::string label = t.displayName();
        row.insert(QStringLiteral("label"),
                   QString::fromUtf8(label.data(), static_cast<qsizetype>(label.size())));
        row.insert(QStringLiteral("selected"), t.id == selectedAudioTrackId_);
        out.push_back(row);
    }
    return out;
}

QVariantList PlaybackViewModel::subtitleTracks() const {
    QVariantList out;
    if (!service_) {
        return out;
    }
    for (const auto& t : service_->tracks()) {
        if (t.kind != TrackKind::Subtitle) {
            continue;
        }
        QVariantMap row;
        row.insert(QStringLiteral("id"), static_cast<qint64>(t.id));
        const std::string label = t.displayName();
        row.insert(QStringLiteral("label"),
                   QString::fromUtf8(label.data(), static_cast<qsizetype>(label.size())));
        row.insert(QStringLiteral("selected"), t.id == selectedSubtitleTrackId_);
        out.push_back(row);
    }
    return out;
}

void PlaybackViewModel::selectAudioTrack(qint64 trackId) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::selectAudioTrack");
    if (!service_) {
        return;
    }
    const auto res = service_->selectTrack(TrackKind::Audio, trackId);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (selectedAudioTrackId_ != trackId) {
        selectedAudioTrackId_ = trackId;
        emit tracksChanged();
    }
}

void PlaybackViewModel::selectSubtitleTrack(qint64 trackId) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::selectSubtitleTrack");
    if (!service_) {
        return;
    }
    const std::optional<std::int64_t> opt =
        trackId >= 0 ? std::optional<std::int64_t>(trackId) : std::nullopt;
    const auto res = service_->selectTrack(TrackKind::Subtitle, opt);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    const qint64 normalized = opt.has_value() ? *opt : -1;
    if (selectedSubtitleTrackId_ != normalized) {
        selectedSubtitleTrackId_ = normalized;
        emit tracksChanged();
    }
}

void PlaybackViewModel::resetSubDelay() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::resetSubDelay");
    if (subDelayMs_ != 0) {
        adjustSubDelayMs(-subDelayMs_);
    }
}

void PlaybackViewModel::adjustSubDelayMs(qint64 deltaMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::adjustSubDelayMs");
    if (!service_) {
        return;
    }
    const auto res = service_->adjustSubDelay(std::chrono::milliseconds{deltaMs});
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    const qint64 next = std::clamp<qint64>(subDelayMs_ + deltaMs, minDelayMs(), maxDelayMs());
    if (subDelayMs_ != next) {
        subDelayMs_ = next;
        emit subDelayMsChanged();
    }
}

void PlaybackViewModel::beginScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::beginScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    seekBarModel_.setSeekable(seekSupported_);
    if (!seekSupported_ || !durationKnown_) {
        return;
    }
    seekBarModel_.beginScrub(ratio01);
    emit scrubbingChanged();
    emit timeDisplayChanged();
    recordControlLatency(startedAt);
}

void PlaybackViewModel::updateScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::updateScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!seekBarModel_.isDragging()) {
        return;
    }
    auto target = seekBarModel_.updateScrub(ratio01);
    emit timeDisplayChanged();
    if (target.has_value() && service_ != nullptr && seekSupported_) {
        target->exact = exactSeek_;
        service_->seek(*target, [this](Result<void> res) {
            if (res.isErr()) {
                postErrorUpdate(res.error());
            }
        });
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::endScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::endScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!seekBarModel_.isDragging()) {
        return;
    }
    auto target = seekBarModel_.endScrub(ratio01);
    target.exact = exactSeek_;
    const qint64 nextPos = static_cast<qint64>(target.offset.count());
    if (positionMs_ != nextPos) {
        positionMs_ = nextPos;
        emit positionMsChanged();
    }
    emit scrubbingChanged();
    emit timeDisplayChanged();
    if (service_ != nullptr && seekSupported_) {
        service_->seek(target, [this](Result<void> res) {
            if (res.isErr()) {
                postErrorUpdate(res.error());
            }
        });
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setSkipForwardSeconds(int seconds) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSkipForwardSeconds");
    const int clamped = std::clamp(seconds, kMinSkipSeconds, kMaxSkipSeconds);
    if (skipForwardSeconds_ != clamped) {
        skipForwardSeconds_ = clamped;
        emit skipIntervalsChanged();
    }
}

void PlaybackViewModel::setSkipBackwardSeconds(int seconds) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSkipBackwardSeconds");
    const int clamped = std::clamp(seconds, kMinSkipSeconds, kMaxSkipSeconds);
    if (skipBackwardSeconds_ != clamped) {
        skipBackwardSeconds_ = clamped;
        emit skipIntervalsChanged();
    }
}

void PlaybackViewModel::setExactSeek(bool exact) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setExactSeek");
    if (exactSeek_ != exact) {
        exactSeek_ = exact;
        emit exactSeekChanged();
    }
}

void PlaybackViewModel::setBufferedProgress(double progress01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setBufferedProgress");
    const double clamped = std::isfinite(progress01) ? std::clamp(progress01, 0.0, 1.0) : 0.0;
    if (bufferedProgress_ != clamped) {
        bufferedProgress_ = clamped;
        emit bufferedProgressChanged();
    }
}

void PlaybackViewModel::setChapterMarkersMs(const QVariantList& markersMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setChapterMarkersMs");
    if (chapterMarkersMs_ != markersMs) {
        chapterMarkersMs_ = markersMs;
        emit chapterMarkersChanged();
    }
}

void PlaybackViewModel::setShowRemainingTime(bool showRemaining) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setShowRemainingTime");
    if (showRemainingTime_ != showRemaining) {
        showRemainingTime_ = showRemaining;
        emit timeDisplayChanged();
    }
}

void PlaybackViewModel::toggleRemainingTime() {
    setShowRemainingTime(!showRemainingTime_);
}

QString PlaybackViewModel::primaryTimeText() const {
    if (seekBarModel_.isDragging()) {
        return QString::fromStdString(seekBarModel_.currentTimeText());
    }
    if (showRemainingTime_ && durationKnown_) {
        const qint64 remaining = std::max<qint64>(0, durationMs_ - positionMs_);
        return QStringLiteral("-") + formatPositionMs(remaining);
    }
    return formatPositionMs(positionMs_);
}

QString PlaybackViewModel::secondaryTimeText() const {
    if (!durationKnown_) {
        return QStringLiteral("Live");
    }
    return formatPositionMs(durationMs_);
}

QString PlaybackViewModel::formatPositionMs(qint64 posMs) const {
    const auto formatted = aurora::app::playback::formatMediaTime(
        std::chrono::milliseconds{std::max<qint64>(0, posMs)});
    return QString::fromStdString(formatted);
}

void PlaybackViewModel::setVolume(double volume01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setVolume");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    const auto res = service_->setVolume(volume01);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (volume_ != volume01) {
        volume_ = volume01;
        emit volumeChanged();
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setMuted(bool m) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setMuted");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    const auto res = service_->setMute(m);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (muted_ != m) {
        muted_ = m;
        emit mutedChanged();
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setSpeed(double s) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSpeed");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !speedSupported_) {
        return;
    }
    const auto res = service_->setSpeed(s);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (speed_ != s) {
        speed_ = s;
        emit speedChanged();
    }
    recordControlLatency(startedAt);
}

bool PlaybackViewModel::setCustomSpeed(double speed) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setCustomSpeed");
    if (!std::isfinite(speed) || speed < kMinCustomSpeed || speed > kMaxCustomSpeed) {
        return false;
    }
    setSpeed(speed);
    return true;
}

void PlaybackViewModel::dispatchToUi(aurora::app::concurrency::Task fn) {
    if (uiDispatcher_ != nullptr && !uiDispatcher_->isCurrentThread()) {
        uiDispatcher_->post(std::move(fn));
        return;
    }
    fn();
}

void PlaybackViewModel::postStateUpdate(PlaybackState state) {
    dispatchToUi([this, state]() {
        applyState(state);
        if (state == PlaybackState::Idle || state == PlaybackState::Loading) {
            syncAbLoopState();
        }
    });
}

void PlaybackViewModel::syncAbLoopState() {
    int phase = 0;
    QString aText = QStringLiteral("--:--");
    QString bText = QStringLiteral("--:--");
    QString badge;
    if (service_ != nullptr) {
        const auto st = service_->abLoopState();
        phase = static_cast<int>(st.phase);
        if (st.pointA.has_value()) {
            aText = formatPositionMs(static_cast<qint64>(st.pointA->count()));
        }
        if (st.pointB.has_value()) {
            bText = formatPositionMs(static_cast<qint64>(st.pointB->count()));
        }
        if (st.phase == aurora::domain::playback::AbLoopPhase::PointASet) {
            badge = QStringLiteral("A: %1").arg(aText);
        } else if (st.phase == aurora::domain::playback::AbLoopPhase::Active) {
            badge = QStringLiteral("A-B: %1 - %2").arg(aText, bText);
        }
    }
    if (abLoopPhase_ != phase || abLoopAText_ != aText || abLoopBText_ != bText ||
        abLoopBadgeText_ != badge) {
        abLoopPhase_ = phase;
        abLoopAText_ = aText;
        abLoopBText_ = bText;
        abLoopBadgeText_ = badge;
        emit abLoopChanged();
    }
}

void PlaybackViewModel::setAbLoopA() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setAbLoopA");
    if (service_ == nullptr) {
        return;
    }
    const auto res = service_->setAbLoopA();
    if (res.isErr()) {
        setInlineError(QString::fromStdString(res.error().diagnosticDetail), &res.error());
        return;
    }
    syncAbLoopState();
}

void PlaybackViewModel::setAbLoopB() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setAbLoopB");
    if (service_ == nullptr) {
        return;
    }
    const auto res = service_->setAbLoopB();
    if (res.isErr()) {
        setInlineError(QString::fromStdString(res.error().diagnosticDetail), &res.error());
        return;
    }
    syncAbLoopState();
}

void PlaybackViewModel::cycleAbLoop() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::cycleAbLoop");
    if (service_ == nullptr) {
        return;
    }
    const auto res = service_->cycleAbLoop();
    if (res.isErr()) {
        setInlineError(QString::fromStdString(res.error().diagnosticDetail), &res.error());
        return;
    }
    syncAbLoopState();
}

void PlaybackViewModel::clearAbLoop() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::clearAbLoop");
    if (service_ == nullptr) {
        return;
    }
    service_->clearAbLoop();
    syncAbLoopState();
}

void PlaybackViewModel::postPositionUpdate(const PlaybackPosition& pos) {
    dispatchToUi([this, pos]() { applyPosition(pos); });
}

void PlaybackViewModel::postErrorUpdate(const Error& err) {
    dispatchToUi([this, err]() { applyError(err); });
}

void PlaybackViewModel::postVolumeUpdate(double volume01) {
    dispatchToUi([this, volume01]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postVolumeUpdate");
        if (volume_ != volume01) {
            volume_ = volume01;
            emit volumeChanged();
        }
    });
}

void PlaybackViewModel::postMuteUpdate(bool m) {
    dispatchToUi([this, m]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postMuteUpdate");
        if (muted_ != m) {
            muted_ = m;
            emit mutedChanged();
        }
    });
}

void PlaybackViewModel::postSpeedUpdate(double s) {
    dispatchToUi([this, s]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postSpeedUpdate");
        if (speed_ != s) {
            speed_ = s;
            emit speedChanged();
        }
    });
}

void PlaybackViewModel::postCapabilitiesUpdate(PlaybackCapabilities caps) {
    dispatchToUi([this, caps]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postCapabilitiesUpdate");
        const bool nextSeek = caps.has(PlaybackCapability::Seek);
        const bool nextSpeed = caps.has(PlaybackCapability::Speed);
        const bool nextPitch = caps.has(PlaybackCapability::PitchCorrection);
        bool changed = false;
        if (seekSupported_ != nextSeek) {
            seekSupported_ = nextSeek;
            seekBarModel_.setSeekable(seekSupported_);
            changed = true;
        }
        if (speedSupported_ != nextSpeed) {
            speedSupported_ = nextSpeed;
            changed = true;
        }
        if (pitchCorrectionSupported_ != nextPitch) {
            pitchCorrectionSupported_ = nextPitch;
            if (!pitchCorrectionSupported_ && pitchCorrectionEnabled_) {
                pitchCorrectionEnabled_ = false;
                emit pitchCorrectionChanged();
            }
            changed = true;
        }
        if (changed) {
            emit capabilitiesChanged();
        }
    });
}

void PlaybackViewModel::postTracksUpdate(const std::vector<TrackInfo>& tracks) {
    dispatchToUi([this, tracks]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postTracksUpdate");
        qint64 nextAudio = -1;
        qint64 nextSub = -1;
        bool nextHasVideo = false;
        for (const auto& t : tracks) {
            if (t.kind == TrackKind::Video) {
                nextHasVideo = true;
            }
            if (!t.isSelected) {
                continue;
            }
            if (t.kind == TrackKind::Audio) {
                nextAudio = static_cast<qint64>(t.id);
            } else if (t.kind == TrackKind::Subtitle) {
                nextSub = static_cast<qint64>(t.id);
            }
        }
        if (!tracks.empty()) {
            hasVideo_ = nextHasVideo;
        }
        if (selectedAudioTrackId_ != nextAudio || selectedSubtitleTrackId_ != nextSub) {
            selectedAudioTrackId_ = nextAudio;
            selectedSubtitleTrackId_ = nextSub;
        }
        emit tracksChanged();
    });
}

void PlaybackViewModel::postAudioDelayUpdate(qint64 delayMs) {
    dispatchToUi([this, delayMs]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postAudioDelayUpdate");
        if (audioDelayMs_ != delayMs) {
            audioDelayMs_ = delayMs;
            emit audioDelayMsChanged();
        }
    });
}

void PlaybackViewModel::postSubDelayUpdate(qint64 delayMs) {
    dispatchToUi([this, delayMs]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postSubDelayUpdate");
        if (subDelayMs_ != delayMs) {
            subDelayMs_ = delayMs;
            emit subDelayMsChanged();
        }
    });
}

void PlaybackViewModel::applyState(PlaybackState state) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyState");
    const auto sv = toString(state);
    const QString next = QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size()));
    if (playbackState_ != next) {
        playbackState_ = next;
        emit playbackStateChanged();
    }
}

void PlaybackViewModel::applyPosition(const PlaybackPosition& pos) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyPosition");
    seekBarModel_.onEnginePositionChanged(pos);
    bool timeChanged = false;
    if (!seekBarModel_.isDragging()) {
        const qint64 nextPos = static_cast<qint64>(pos.position.count());
        if (positionMs_ != nextPos) {
            positionMs_ = nextPos;
            emit positionMsChanged();
            timeChanged = true;
        }
    }
    const bool nextKnown = pos.duration.has_value();
    const qint64 nextDur = nextKnown ? static_cast<qint64>(pos.duration->count()) : 0;
    if (durationKnown_ != nextKnown || durationMs_ != nextDur) {
        durationKnown_ = nextKnown;
        durationMs_ = nextDur;
        emit durationMsChanged();
        timeChanged = true;
    }
    if (timeChanged) {
        emit timeDisplayChanged();
    }
}

void PlaybackViewModel::recordControlLatency(std::chrono::steady_clock::time_point startedAt) {
    const auto elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                               std::chrono::steady_clock::now() - startedAt)
                               .count();
    lastControlLatencyMs_ = static_cast<double>(elapsedNs) / 1'000'000.0;
    emit controlLatencyChanged();
}

void PlaybackViewModel::applyError(const Error& err) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyError");
    // Only user-safe translatable message keys cross the QML bridge (never raw paths).
    const QString next = QString::fromUtf8(err.userMessageKey.data(),
                                           static_cast<qsizetype>(err.userMessageKey.size()));
    if (errorMessageKey_ != next) {
        errorMessageKey_ = next;
        emit errorMessageKeyChanged();
    }
}

} // namespace aurora::ui::bridge
