#include "aurora/ui/bridge/QueueListModel.hpp"

#include "aurora/app/playback/SeekBarModel.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <QFileInfo>
#include <algorithm>
#include <utility>

namespace aurora::ui::bridge {

using namespace aurora::domain::media;
using namespace aurora::domain::queue;

QueueListModel::QueueListModel(QObject* parent) : QAbstractListModel(parent) {}

int QueueListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(queue_.size());
}

QVariant QueueListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const auto row = static_cast<std::size_t>(index.row());
    const auto& entry = queue_.entries()[row];
    switch (role) {
    case TitleRole:
    case Qt::DisplayRole:
        return QString::fromUtf8(entry.item.displayTitle().data(),
                                 static_cast<qsizetype>(entry.item.displayTitle().size()));
    case DurationTextRole: {
        if (!entry.item.duration().has_value()) {
            return QStringLiteral("--:--");
        }
        const std::string formatted =
            aurora::app::playback::formatMediaTime(*entry.item.duration());
        return QString::fromUtf8(formatted.data(), static_cast<qsizetype>(formatted.size()));
    }
    case CurrentRole:
        return queue_.currentIndex().has_value() && *queue_.currentIndex() == row;
    case IndexRole:
        return index.row();
    default:
        return {};
    }
}

QHash<int, QByteArray> QueueListModel::roleNames() const {
    return {
        {TitleRole, "title"},
        {DurationTextRole, "durationText"},
        {CurrentRole, "isCurrent"},
        {IndexRole, "rowIndex"},
    };
}

int QueueListModel::currentIndex() const noexcept {
    return queue_.currentIndex().has_value() ? static_cast<int>(*queue_.currentIndex()) : -1;
}

QString QueueListModel::repeatMode() const {
    switch (queue_.repeatMode()) {
    case RepeatMode::Off:
        return QStringLiteral("Off");
    case RepeatMode::One:
        return QStringLiteral("One");
    case RepeatMode::All:
        return QStringLiteral("All");
    }
    return QStringLiteral("Off");
}

void QueueListModel::appendItem(MediaItem item) {
    const int row = count();
    beginInsertRows(QModelIndex(), row, row);
    (void)queue_.add(std::move(item));
    endInsertRows();
    emit countChanged();
}

void QueueListModel::appendItems(std::vector<MediaItem> items) {
    if (items.empty()) {
        return;
    }
    const int first = count();
    const int last = first + static_cast<int>(items.size()) - 1;
    beginInsertRows(QModelIndex(), first, last);
    for (auto& item : items) {
        (void)queue_.add(std::move(item));
    }
    endInsertRows();
    emit countChanged();
}

void QueueListModel::enqueueLocalPath(const QString& path, const QString& title) {
    auto loc = MediaLocator::fromLocalPath(path.toStdString());
    if (loc.isErr()) {
        return;
    }
    const QString effectiveTitle = title.isEmpty() ? QFileInfo(path).fileName() : title;
    auto item = MediaItem::create("q-" + std::to_string(nextItemId_++), std::move(loc.value()),
                                  effectiveTitle.toStdString());
    if (item.isOk()) {
        appendItem(std::move(item.value()));
    }
}

bool QueueListModel::removeAt(int index) {
    if (index < 0 || index >= count()) {
        return false;
    }
    const int prevCurrent = currentIndex();
    beginRemoveRows(QModelIndex(), index, index);
    const auto res = queue_.removeAt(static_cast<std::size_t>(index));
    endRemoveRows();
    if (res.isErr()) {
        return false;
    }
    emit countChanged();
    if (prevCurrent != currentIndex()) {
        emit currentIndexChanged();
        if (currentIndex() >= 0) {
            const QModelIndex cur = this->index(currentIndex(), 0);
            emit dataChanged(cur, cur, {CurrentRole});
        }
    }
    return true;
}

bool QueueListModel::moveRow(int fromIndex, int toIndex) {
    if (fromIndex < 0 || fromIndex >= count() || toIndex < 0 || toIndex >= count() ||
        fromIndex == toIndex) {
        return false;
    }
    const int prevCurrent = currentIndex();
    const int dest = (toIndex > fromIndex) ? (toIndex + 1) : toIndex;
    beginMoveRows(QModelIndex(), fromIndex, fromIndex, QModelIndex(), dest);
    const auto res =
        queue_.move(static_cast<std::size_t>(fromIndex), static_cast<std::size_t>(toIndex));
    endMoveRows();
    if (res.isErr()) {
        return false;
    }
    if (prevCurrent != currentIndex()) {
        emit currentIndexChanged();
    }
    return true;
}

void QueueListModel::clear() {
    if (count() == 0) {
        return;
    }
    beginResetModel();
    queue_.clear();
    endResetModel();
    emit countChanged();
    emit currentIndexChanged();
}

bool QueueListModel::activateAt(int index) {
    if (index < 0 || index >= count()) {
        return false;
    }
    const int prev = currentIndex();
    if (queue_.setCurrentIndex(static_cast<std::size_t>(index)).isErr()) {
        return false;
    }
    if (prev >= 0 && prev < count()) {
        const QModelIndex oldIdx = this->index(prev, 0);
        emit dataChanged(oldIdx, oldIdx, {CurrentRole});
    }
    const QModelIndex newIdx = this->index(index, 0);
    emit dataChanged(newIdx, newIdx, {CurrentRole});
    emit currentIndexChanged();
    emit itemActivated(index, data(newIdx, TitleRole).toString());
    return true;
}

void QueueListModel::toggleShuffle() {
    queue_.setShuffle(!queue_.isShuffleEnabled());
    emit shuffleChanged();
}

void QueueListModel::cycleRepeatMode() {
    RepeatMode next = RepeatMode::Off;
    switch (queue_.repeatMode()) {
    case RepeatMode::Off:
        next = RepeatMode::One;
        break;
    case RepeatMode::One:
        next = RepeatMode::All;
        break;
    case RepeatMode::All:
        next = RepeatMode::Off;
        break;
    }
    queue_.setRepeatMode(next);
    emit repeatModeChanged();
}

QString QueueListModel::exportToM3u(const QString& baseDir, bool preferRelative) const {
    std::vector<MediaItem> items;
    items.reserve(queue_.size());
    for (const auto& entry : queue_.entries()) {
        items.push_back(entry.item);
    }
    aurora::app::playback::M3uExportOptions opts;
    opts.baseDir = baseDir.toStdString();
    opts.preferRelativePaths = preferRelative;
    const auto res = aurora::app::playback::M3uPlaylistCodec::exportM3u(items, opts);
    return res.isOk()
               ? QString::fromUtf8(res.value().data(), static_cast<qsizetype>(res.value().size()))
               : QString{};
}

int QueueListModel::importFromM3u(const QString& rawM3u, const QString& baseDir) {
    aurora::app::playback::M3uImportOptions opts;
    opts.baseDir = baseDir.toStdString();
    opts.untrustedSource = true;
    auto summary = aurora::app::playback::M3uPlaylistCodec::importM3u(rawM3u.toStdString(), opts);
    const int added = static_cast<int>(summary.accepted.size());
    appendItems(std::move(summary.accepted));
    return added;
}

} // namespace aurora::ui::bridge
