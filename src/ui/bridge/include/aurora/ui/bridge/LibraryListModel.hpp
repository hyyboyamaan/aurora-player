#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <cstdint>
#include <memory>
#include <vector>

namespace aurora::ui::bridge {

struct LibraryEntryItem {
    std::int64_t id{0};
    QString title;
    QString subtitle;
    std::int64_t durationMs{0};
    QString mediaKind;
    QString path;
};

class ILibraryPageSource {
  public:
    virtual ~ILibraryPageSource() = default;
    [[nodiscard]] virtual int totalCount(const QString& tab, const QString& subTab,
                                         const QString& sortBy) const = 0;
    [[nodiscard]] virtual std::vector<LibraryEntryItem> fetchPage(const QString& tab,
                                                                  const QString& subTab,
                                                                  const QString& sortBy, int offset,
                                                                  int limit) const = 0;
};

class LibraryListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString activeTab READ activeTab WRITE setActiveTab NOTIFY activeTabChanged)
    Q_PROPERTY(QString musicSubTab READ musicSubTab WRITE setMusicSubTab NOTIFY musicSubTabChanged)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY sortByChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool scanActive READ scanActive WRITE setScanActive NOTIFY scanActiveChanged)
    Q_PROPERTY(QString scanProgressText READ scanProgressText WRITE setScanProgressText NOTIFY
                   scanProgressTextChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY totalCountChanged)

  public:
    static constexpr int kDefaultPageSize = 100;

    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        DurationMsRole,
        MediaKindRole,
        PathRole,
    };

    explicit LibraryListModel(QObject* parent = nullptr);

    void setPageSource(std::shared_ptr<ILibraryPageSource> source);
    void setPageSize(int pageSize);

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    [[nodiscard]] bool canFetchMore(const QModelIndex& parent) const override;
    void fetchMore(const QModelIndex& parent) override;

    [[nodiscard]] QString activeTab() const noexcept {
        return activeTab_;
    }
    void setActiveTab(const QString& tab);

    [[nodiscard]] QString musicSubTab() const noexcept {
        return musicSubTab_;
    }
    void setMusicSubTab(const QString& subTab);

    [[nodiscard]] QString viewMode() const noexcept {
        return viewMode_;
    }
    void setViewMode(const QString& mode);

    [[nodiscard]] QString sortBy() const noexcept {
        return sortBy_;
    }
    void setSortBy(const QString& sort);

    [[nodiscard]] bool loading() const noexcept {
        return loading_;
    }
    void setLoadingState(bool loading);

    [[nodiscard]] QString errorMessage() const noexcept {
        return errorMessage_;
    }
    void setErrorMessage(const QString& msg);

    [[nodiscard]] bool scanActive() const noexcept {
        return scanActive_;
    }
    void setScanActive(bool active);

    [[nodiscard]] QString scanProgressText() const noexcept {
        return scanProgressText_;
    }
    void setScanProgressText(const QString& text);

    [[nodiscard]] int totalCount() const noexcept {
        return totalCount_;
    }
    [[nodiscard]] bool empty() const noexcept {
        return totalCount_ == 0 && !loading_ && errorMessage_.isEmpty();
    }

    Q_INVOKABLE void reload();
    Q_INVOKABLE bool addFolderUrl(const QUrl& folderUrl);
    [[nodiscard]] Q_INVOKABLE QString pathForIndex(int index) const;
    Q_INVOKABLE void saveScrollOffset(const QString& tab, double offset);
    [[nodiscard]] Q_INVOKABLE double scrollOffsetForTab(const QString& tab) const;

  signals:
    void activeTabChanged();
    void musicSubTabChanged();
    void viewModeChanged();
    void sortByChanged();
    void loadingChanged();
    void errorMessageChanged();
    void scanActiveChanged();
    void scanProgressTextChanged();
    void totalCountChanged();

  private:
    std::shared_ptr<ILibraryPageSource> source_;
    int pageSize_{kDefaultPageSize};
    QString activeTab_{QStringLiteral("videos")};
    QString musicSubTab_{QStringLiteral("tracks")};
    QString viewMode_{QStringLiteral("list")};
    QString sortBy_{QStringLiteral("title")};
    bool loading_{false};
    QString errorMessage_;
    bool scanActive_{false};
    QString scanProgressText_;
    int totalCount_{0};
    std::vector<LibraryEntryItem> items_;
    QHash<QString, double> scrollOffsets_;
};

} // namespace aurora::ui::bridge
