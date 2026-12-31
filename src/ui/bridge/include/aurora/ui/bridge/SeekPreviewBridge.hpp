#pragma once

#include "aurora/app/SeekPreviewModel.hpp"
#include "aurora/catalog/PreviewThumbnailProvider.hpp"

#include <QImage>
#include <QObject>
#include <QQuickImageProvider>
#include <QString>
#include <QUrl>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace aurora::ui::bridge {

class PreviewImageStore final {
  public:
    static constexpr std::size_t kMaxCachedImages = 32;

    void insert(const QString& key, const QImage& image);
    [[nodiscard]] QImage lookup(const QString& key) const;
    void clear();

  private:
    mutable std::mutex mutex_{};
    std::unordered_map<QString, QImage> images_{};
    std::deque<QString> lruOrder_{};
};

class PreviewImageProvider final : public QQuickImageProvider {
  public:
    explicit PreviewImageProvider(std::shared_ptr<PreviewImageStore> store);
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

  private:
    std::shared_ptr<PreviewImageStore> store_;
};

class SeekPreviewBridge final : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool previewVisible READ previewVisible NOTIFY previewChanged)
    Q_PROPERTY(double popupX READ popupX NOTIFY previewChanged)
    Q_PROPERTY(QString timestampText READ timestampText NOTIFY previewChanged)
    Q_PROPERTY(QString chapterTitle READ chapterTitle NOTIFY previewChanged)
    Q_PROPERTY(bool hasThumbnail READ hasThumbnail NOTIFY previewChanged)
    Q_PROPERTY(QUrl thumbnailSource READ thumbnailSource NOTIFY previewChanged)

  public:
    explicit SeekPreviewBridge(aurora::catalog::IPreviewFrameDecoder* decoder = nullptr,
                               QObject* parent = nullptr);
    ~SeekPreviewBridge() override;

    [[nodiscard]] QQuickImageProvider* createImageProvider() const;

    [[nodiscard]] bool previewVisible() const noexcept {
        return previewVisible_;
    }
    [[nodiscard]] double popupX() const noexcept {
        return popupX_;
    }
    [[nodiscard]] QString timestampText() const noexcept {
        return timestampText_;
    }
    [[nodiscard]] QString chapterTitle() const noexcept {
        return chapterTitle_;
    }
    [[nodiscard]] bool hasThumbnail() const noexcept {
        return hasThumbnail_;
    }
    [[nodiscard]] QUrl thumbnailSource() const noexcept {
        return thumbnailSource_;
    }

    Q_INVOKABLE void setMediaSource(const QString& mediaId, qint64 durationMs,
                                    bool isNetworkStream);
    Q_INVOKABLE void clearMediaSource();
    Q_INVOKABLE void updateHover(double pointerX, double popupWidth, double windowWidth,
                                 double ratio01, const QString& formattedTimestamp);
    Q_INVOKABLE void hidePreview();

  signals:
    void previewChanged();

  private:
    void workerLoop();

    std::shared_ptr<PreviewImageStore> imageStore_;
    aurora::app::SeekPreviewModel model_{};
    std::unique_ptr<aurora::catalog::PreviewThumbnailProvider> provider_;

    QString currentMediaId_{};
    qint64 currentDurationMs_{0};
    bool currentIsNetwork_{false};

    bool previewVisible_{false};
    double popupX_{0.0};
    QString timestampText_{};
    QString chapterTitle_{};
    bool hasThumbnail_{false};
    QUrl thumbnailSource_{};
    std::int64_t activeBucketMs_{-1};

    std::atomic<std::uint64_t> generation_{0};
    std::mutex workerMutex_{};
    std::condition_variable workerCv_{};
    bool stopWorker_{false};
    bool hasWork_{false};
    std::string pendingMediaId_{};
    std::uint64_t pendingGen_{0};
    std::thread workerThread_{};
};

} // namespace aurora::ui::bridge
