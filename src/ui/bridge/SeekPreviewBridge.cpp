#include "aurora/ui/bridge/SeekPreviewBridge.hpp"

#include <QMetaObject>
#include <algorithm>
#include <chrono>

namespace aurora::ui::bridge {

namespace {

std::uint64_t steadyNowMs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}

} // namespace

void PreviewImageStore::insert(const QString& key, const QImage& image) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (images_.contains(key)) {
        images_[key] = image;
        return;
    }
    while (lruOrder_.size() >= kMaxCachedImages && !lruOrder_.empty()) {
        images_.erase(lruOrder_.front());
        lruOrder_.pop_front();
    }
    images_[key] = image;
    lruOrder_.push_back(key);
}

QImage PreviewImageStore::lookup(const QString& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = images_.find(key);
    return (it != images_.end()) ? it->second : QImage{};
}

void PreviewImageStore::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    images_.clear();
    lruOrder_.clear();
}

PreviewImageProvider::PreviewImageProvider(std::shared_ptr<PreviewImageStore> store)
    : QQuickImageProvider(QQuickImageProvider::Image), store_(std::move(store)) {}

QImage PreviewImageProvider::requestImage(const QString& id, QSize* size,
                                          const QSize& requestedSize) {
    QImage img = store_ ? store_->lookup(id) : QImage{};
    if (!img.isNull() && requestedSize.isValid() && requestedSize.width() > 0 &&
        requestedSize.height() > 0) {
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (size != nullptr) {
        *size = img.size();
    }
    return img;
}

SeekPreviewBridge::SeekPreviewBridge(aurora::catalog::IPreviewFrameDecoder* decoder,
                                     QObject* parent)
    : QObject(parent), imageStore_(std::make_shared<PreviewImageStore>()),
      provider_(std::make_unique<aurora::catalog::PreviewThumbnailProvider>(decoder)) {
    if (decoder != nullptr) {
        workerThread_ = std::thread([this]() { workerLoop(); });
    }
}

SeekPreviewBridge::~SeekPreviewBridge() {
    generation_.fetch_add(1, std::memory_order_acq_rel);
    {
        std::lock_guard<std::mutex> lock(workerMutex_);
        stopWorker_ = true;
        hasWork_ = false;
    }
    workerCv_.notify_all();
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    imageStore_->clear();
}

QQuickImageProvider* SeekPreviewBridge::createImageProvider() const {
    return new PreviewImageProvider(imageStore_);
}

void SeekPreviewBridge::setMediaSource(const QString& mediaId, qint64 durationMs,
                                       bool isNetworkStream) {
    generation_.fetch_add(1, std::memory_order_acq_rel);
    {
        std::lock_guard<std::mutex> lock(workerMutex_);
        hasWork_ = false;
        pendingMediaId_.clear();
    }
    imageStore_->clear();
    currentMediaId_ = mediaId;
    currentDurationMs_ = std::max<qint64>(0, durationMs);
    currentIsNetwork_ = isNetworkStream;
    activeBucketMs_ = -1;
    hidePreview();
}

void SeekPreviewBridge::clearMediaSource() {
    setMediaSource(QString{}, 0, false);
}

void SeekPreviewBridge::updateHover(double pointerX, double popupWidth, double windowWidth,
                                    double ratio01, const QString& formattedTimestamp) {
    if (currentDurationMs_ <= 0) {
        hidePreview();
        return;
    }
    const double clampedRatio = std::clamp(ratio01, 0.0, 1.0);
    const std::int64_t targetMs =
        static_cast<std::int64_t>(clampedRatio * static_cast<double>(currentDurationMs_));
    const std::int64_t bucketMs =
        aurora::catalog::PreviewThumbnailProvider::computeBucketMs(targetMs, currentDurationMs_);
    const std::uint64_t gen = generation_.load(std::memory_order_acquire);
    const QString cacheKey = QStringLiteral("%1_%2").arg(gen).arg(bucketMs);
    const bool cached = !imageStore_->lookup(cacheKey).isNull();

    const auto state = model_.evaluateHover(pointerX, popupWidth, windowWidth, targetMs,
                                            currentIsNetwork_, cached);
    previewVisible_ = state.visible;
    popupX_ = state.popupX;
    timestampText_ = formattedTimestamp;
    chapterTitle_ = QString::fromUtf8(state.chapterTitle.data(),
                                      static_cast<qsizetype>(state.chapterTitle.size()));
    activeBucketMs_ = bucketMs;

    if (cached && state.thumbnailAllowed) {
        hasThumbnail_ = true;
        thumbnailSource_ = QUrl(QStringLiteral("image://aurora-preview/%1").arg(cacheKey));
    } else {
        hasThumbnail_ = false;
        thumbnailSource_ = QUrl{};
        if (state.thumbnailAllowed && !currentMediaId_.isEmpty() && workerThread_.joinable()) {
            aurora::catalog::PreviewThumbRequest req;
            req.mediaId = currentMediaId_.toUtf8().toStdString();
            req.contentFingerprint = req.mediaId;
            req.timestampMs = targetMs;
            req.durationMs = currentDurationMs_;
            req.isNetworkStream = currentIsNetwork_;
            {
                std::lock_guard<std::mutex> lock(workerMutex_);
                (void)provider_->enqueueScrubRequest(req, steadyNowMs());
                pendingMediaId_ = req.mediaId;
                pendingGen_ = gen;
                hasWork_ = true;
            }
            workerCv_.notify_one();
        }
    }
    emit previewChanged();
}

void SeekPreviewBridge::hidePreview() {
    if (!previewVisible_ && !hasThumbnail_) {
        return;
    }
    previewVisible_ = false;
    hasThumbnail_ = false;
    thumbnailSource_ = QUrl{};
    emit previewChanged();
}

void SeekPreviewBridge::workerLoop() {
    while (true) {
        std::string mediaId;
        std::uint64_t gen = 0;
        aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame> res =
            aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame>::err(
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::InternalUnexpected, "error.preview.empty",
                    "no pending request"));
        {
            std::unique_lock<std::mutex> lock(workerMutex_);
            workerCv_.wait(lock, [this]() { return stopWorker_ || hasWork_; });
            if (stopWorker_) {
                return;
            }
            hasWork_ = false;
            mediaId = pendingMediaId_;
            gen = pendingGen_;
            if (gen != generation_.load(std::memory_order_acquire) || mediaId.empty()) {
                continue;
            }
            res = provider_->processLatestForMedia(mediaId, steadyNowMs());
        }

        if (gen != generation_.load(std::memory_order_acquire) || res.isErr()) {
            continue;
        }
        const auto& frame = res.value();
        if (frame.width <= 0 || frame.height <= 0 ||
            frame.rgbaBytes.size() < static_cast<std::size_t>(frame.width) *
                                         static_cast<std::size_t>(frame.height) * 4U) {
            continue;
        }
        QImage img(frame.rgbaBytes.data(), frame.width, frame.height, frame.width * 4,
                   QImage::Format_RGBA8888);
        QImage ownedImg = img.copy();
        const QString cacheKey = QStringLiteral("%1_%2").arg(gen).arg(frame.bucketMs);
        imageStore_->insert(cacheKey, ownedImg);

        const std::int64_t decodedBucket = frame.bucketMs;
        QMetaObject::invokeMethod(
            this,
            [this, gen, decodedBucket, cacheKey]() {
                if (gen != generation_.load(std::memory_order_acquire) || !previewVisible_ ||
                    activeBucketMs_ != decodedBucket) {
                    return;
                }
                hasThumbnail_ = true;
                thumbnailSource_ = QUrl(QStringLiteral("image://aurora-preview/%1").arg(cacheKey));
                emit previewChanged();
            },
            Qt::QueuedConnection);
    }
}

} // namespace aurora::ui::bridge
