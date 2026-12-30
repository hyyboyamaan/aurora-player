#include "aurora/ui/bridge/LibraryListModel.hpp"

#include <algorithm>

namespace aurora::ui::bridge {

LibraryListModel::LibraryListModel(QObject* parent) : QAbstractListModel(parent) {}

void LibraryListModel::setPageSource(std::shared_ptr<ILibraryPageSource> source) {
    source_ = std::move(source);
    reload();
}

void LibraryListModel::setPageSize(int pageSize) {
    pageSize_ = std::max(1, pageSize);
}

int LibraryListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(items_.size());
}

QVariant LibraryListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(items_.size())) {
        return {};
    }
    const auto& item = items_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case IdRole:
        return static_cast<qint64>(item.id);
    case TitleRole:
    case Qt::DisplayRole:
        return item.title;
    case SubtitleRole:
        return item.subtitle;
    case DurationMsRole:
        return static_cast<qint64>(item.durationMs);
    case MediaKindRole:
        return item.mediaKind;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryListModel::roleNames() const {
    return {
        {IdRole, "itemId"},           {TitleRole, "title"},
        {SubtitleRole, "subtitle"},   {DurationMsRole, "durationMs"},
        {MediaKindRole, "mediaKind"},
    };
}

bool LibraryListModel::canFetchMore(const QModelIndex& parent) const {
    if (parent.isValid() || !source_ || loading_) {
        return false;
    }
    return static_cast<int>(items_.size()) < totalCount_;
}

void LibraryListModel::fetchMore(const QModelIndex& parent) {
    if (!canFetchMore(parent)) {
        return;
    }
    const int offset = static_cast<int>(items_.size());
    const auto fetched = source_->fetchPage(activeTab_, musicSubTab_, sortBy_, offset, pageSize_);
    if (fetched.empty()) {
        return;
    }
    const int first = offset;
    const int last = offset + static_cast<int>(fetched.size()) - 1;
    beginInsertRows(QModelIndex(), first, last);
    items_.insert(items_.end(), fetched.begin(), fetched.end());
    endInsertRows();
}

void LibraryListModel::setActiveTab(const QString& tab) {
    if (activeTab_ == tab) {
        return;
    }
    activeTab_ = tab;
    emit activeTabChanged();
    reload();
}

void LibraryListModel::setMusicSubTab(const QString& subTab) {
    if (musicSubTab_ == subTab) {
        return;
    }
    musicSubTab_ = subTab;
    emit musicSubTabChanged();
    if (activeTab_ == QStringLiteral("music")) {
        reload();
    }
}

void LibraryListModel::setViewMode(const QString& mode) {
    if (viewMode_ == mode) {
        return;
    }
    viewMode_ = mode;
    emit viewModeChanged();
}

void LibraryListModel::setSortBy(const QString& sort) {
    if (sortBy_ == sort) {
        return;
    }
    sortBy_ = sort;
    emit sortByChanged();
    reload();
}

void LibraryListModel::setLoadingState(bool loading) {
    if (loading_ == loading) {
        return;
    }
    loading_ = loading;
    emit loadingChanged();
    emit totalCountChanged();
}

void LibraryListModel::setErrorMessage(const QString& msg) {
    if (errorMessage_ == msg) {
        return;
    }
    errorMessage_ = msg;
    emit errorMessageChanged();
    emit totalCountChanged();
}

void LibraryListModel::setScanActive(bool active) {
    if (scanActive_ == active) {
        return;
    }
    scanActive_ = active;
    emit scanActiveChanged();
}

void LibraryListModel::setScanProgressText(const QString& text) {
    if (scanProgressText_ == text) {
        return;
    }
    scanProgressText_ = text;
    emit scanProgressTextChanged();
}

void LibraryListModel::reload() {
    beginResetModel();
    items_.clear();
    if (source_) {
        totalCount_ = source_->totalCount(activeTab_, musicSubTab_, sortBy_);
        if (totalCount_ > 0) {
            items_ = source_->fetchPage(activeTab_, musicSubTab_, sortBy_, 0, pageSize_);
        }
    } else {
        totalCount_ = 0;
    }
    endResetModel();
    emit totalCountChanged();
}

void LibraryListModel::saveScrollOffset(const QString& tab, double offset) {
    scrollOffsets_.insert(tab, offset);
}

double LibraryListModel::scrollOffsetForTab(const QString& tab) const {
    return scrollOffsets_.value(tab, 0.0);
}

} // namespace aurora::ui::bridge
