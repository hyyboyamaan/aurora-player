#pragma once

#include "aurora/app/playback/M3uPlaylistCodec.hpp"
#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/queue/PlaybackQueue.hpp"

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <vector>

namespace aurora::ui::bridge {

/// Virtualized, granular-signal QAbstractListModel over domain::queue::PlaybackQueue.
/// Avoids full model resets on single-item insert, remove, or reorder operations.
class QueueListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool shuffleEnabled READ shuffleEnabled NOTIFY shuffleChanged)
    Q_PROPERTY(QString repeatMode READ repeatMode NOTIFY repeatModeChanged)

  public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        DurationTextRole,
        CurrentRole,
        IndexRole,
    };

    explicit QueueListModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const noexcept {
        return static_cast<int>(queue_.size());
    }
    [[nodiscard]] int currentIndex() const noexcept;
    [[nodiscard]] bool shuffleEnabled() const noexcept {
        return queue_.isShuffleEnabled();
    }
    [[nodiscard]] QString repeatMode() const;

    void appendItem(aurora::domain::media::MediaItem item);
    void appendItems(std::vector<aurora::domain::media::MediaItem> items);

    Q_INVOKABLE void enqueueLocalPath(const QString& path, const QString& title = {});
    Q_INVOKABLE bool removeAt(int index);
    Q_INVOKABLE bool moveRow(int fromIndex, int toIndex);
    Q_INVOKABLE void clear();
    Q_INVOKABLE bool activateAt(int index);
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeatMode();
    [[nodiscard]] Q_INVOKABLE QString exportToM3u(const QString& baseDir = {},
                                                  bool preferRelative = false) const;
    Q_INVOKABLE int importFromM3u(const QString& rawM3u, const QString& baseDir = {});

  signals:
    void countChanged();
    void currentIndexChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void itemActivated(int index, const QString& title);

  private:
    aurora::domain::queue::PlaybackQueue queue_{};
    std::uint64_t nextItemId_{1};
};

} // namespace aurora::ui::bridge
