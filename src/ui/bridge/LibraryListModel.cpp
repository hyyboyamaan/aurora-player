#include "aurora/ui/bridge/LibraryListModel.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>
#include <algorithm>

namespace aurora::ui::bridge {

namespace {

bool isAudioExtension(const QString& ext) {
    static const QSet<QString> kAudioExts = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("aac"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav"),
        QStringLiteral("m4a"), QStringLiteral("wma"),  QStringLiteral("alac"),
    };
    return kAudioExts.contains(ext);
}

bool isVideoExtension(const QString& ext) {
    static const QSet<QString> kVideoExts = {
        QStringLiteral("mp4"),  QStringLiteral("mkv"), QStringLiteral("webm"),
        QStringLiteral("avi"),  QStringLiteral("mov"), QStringLiteral("flv"),
        QStringLiteral("wmv"),  QStringLiteral("m4v"), QStringLiteral("ts"),
        QStringLiteral("m2ts"),
    };
    return kVideoExts.contains(ext);
}

class LocalFolderPageSource final : public ILibraryPageSource {
  public:
    void addFolderEntries(const QString& folderPath, std::vector<LibraryEntryItem> entries) {
        if (!folders_.contains(folderPath)) {
            folders_.append(folderPath);
        }
        for (auto& e : entries) {
            if (!seenPaths_.contains(e.path)) {
                seenPaths_.insert(e.path);
                e.id = nextId_++;
                allItems_.push_back(std::move(e));
            }
        }
    }

    [[nodiscard]] int totalCount(const QString& tab, const QString&,
                                 const QString& sortBy) const override {
        return static_cast<int>(filtered(tab, sortBy).size());
    }

    [[nodiscard]] std::vector<LibraryEntryItem> fetchPage(const QString& tab, const QString&,
                                                          const QString& sortBy, int offset,
                                                          int limit) const override {
        auto list = filtered(tab, sortBy);
        if (offset < 0 || offset >= static_cast<int>(list.size()) || limit <= 0) {
            return {};
        }
        const int end = std::min(static_cast<int>(list.size()), offset + limit);
        return {list.begin() + offset, list.begin() + end};
    }

  private:
    [[nodiscard]] std::vector<LibraryEntryItem> filtered(const QString& tab,
                                                         const QString& sortBy) const {
        std::vector<LibraryEntryItem> out;
        if (tab == QStringLiteral("playlists")) {
            return out;
        }
        for (const auto& item : allItems_) {
            if (tab == QStringLiteral("videos") && item.mediaKind != QStringLiteral("video")) {
                continue;
            }
            if (tab == QStringLiteral("music") && item.mediaKind != QStringLiteral("audio")) {
                continue;
            }
            out.push_back(item);
        }
        if (sortBy == QStringLiteral("title")) {
            std::sort(out.begin(), out.end(),
                      [](const LibraryEntryItem& a, const LibraryEntryItem& b) {
                          return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
                      });
        }
        return out;
    }

    QStringList folders_;
    QSet<QString> seenPaths_;
    std::vector<LibraryEntryItem> allItems_;
    std::int64_t nextId_{1};
};

} // namespace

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
    case PathRole:
        return item.path;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryListModel::roleNames() const {
    return {
        {IdRole, "itemId"},           {TitleRole, "title"},
        {SubtitleRole, "subtitle"},   {DurationMsRole, "durationMs"},
        {MediaKindRole, "mediaKind"}, {PathRole, "itemPath"},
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

bool LibraryListModel::addFolderUrl(const QUrl& folderUrl) {
    if (folderUrl.isEmpty()) {
        return false;
    }
    const QString localPath =
        folderUrl.isLocalFile() ? folderUrl.toLocalFile() : folderUrl.toString();
    const QFileInfo info(localPath);
    if (!info.exists() || !info.isDir() || !info.isReadable()) {
        setErrorMessage(tr("Cannot open folder: directory does not exist or is not readable."));
        return false;
    }

    setErrorMessage({});
    setScanActive(true);
    setScanProgressText(tr("Scanning folder..."));

    std::vector<LibraryEntryItem> found;
    QDirIterator it(localPath, QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo fi = it.fileInfo();
        const QString ext = fi.suffix().toLower();
        QString kind;
        if (isVideoExtension(ext)) {
            kind = QStringLiteral("video");
        } else if (isAudioExtension(ext)) {
            kind = QStringLiteral("audio");
        } else {
            continue;
        }
        found.push_back(LibraryEntryItem{
            .id = 0,
            .title = fi.completeBaseName(),
            .subtitle = fi.dir().dirName(),
            .durationMs = 0,
            .mediaKind = kind,
            .path = fi.absoluteFilePath(),
        });
    }

    auto localSource = std::dynamic_pointer_cast<LocalFolderPageSource>(source_);
    if (!localSource) {
        localSource = std::make_shared<LocalFolderPageSource>();
        source_ = localSource;
    }
    localSource->addFolderEntries(info.absoluteFilePath(), std::move(found));
    setScanActive(false);
    setScanProgressText({});
    reload();
    return true;
}

QString LibraryListModel::pathForIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return {};
    }
    return items_[static_cast<std::size_t>(index)].path;
}

} // namespace aurora::ui::bridge
