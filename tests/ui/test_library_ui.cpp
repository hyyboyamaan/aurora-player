#include "aurora/ui/bridge/LibraryListModel.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>
#include <chrono>
#include <iostream>
#include <memory>

using aurora::ui::bridge::ILibraryPageSource;
using aurora::ui::bridge::LibraryEntryItem;
using aurora::ui::bridge::LibraryListModel;

namespace {

class LargeCatalogPageSource final : public ILibraryPageSource {
  public:
    explicit LargeCatalogPageSource(int count) : count_(count) {}

    int totalCount(const QString& tab, const QString& /*subTab*/,
                   const QString& /*sortBy*/) const override {
        if (tab == QStringLiteral("playlists")) {
            return 0;
        }
        return count_;
    }

    std::vector<LibraryEntryItem> fetchPage(const QString& tab, const QString& subTab,
                                            const QString& /*sortBy*/, int offset,
                                            int limit) const override {
        if (tab == QStringLiteral("playlists") || offset >= count_) {
            return {};
        }
        const int n = std::min(limit, count_ - offset);
        std::vector<LibraryEntryItem> page;
        page.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const int idx = offset + i;
            page.push_back(LibraryEntryItem{
                idx + 1,
                QStringLiteral("%1_%2").arg(tab, QString::number(idx)),
                subTab,
                90000,
                tab,
                QString{},
            });
        }
        return page;
    }

  private:
    int count_;
};

} // namespace

class LibraryUiTests final : public QObject {
    Q_OBJECT

  private slots:
    void virtualizedPaginationAnd100kBenchmark() {
        LibraryListModel model;
        auto src = std::make_shared<LargeCatalogPageSource>(100000);

        const auto t0 = std::chrono::steady_clock::now();
        model.setPageSource(src);
        QCOMPARE(model.totalCount(), 100000);
        // Must only load the first page (100 rows), never all 100k!
        QCOMPARE(model.rowCount(), 100);
        QVERIFY(model.canFetchMore(QModelIndex()));

        for (int p = 0; p < 10; ++p) {
            model.fetchMore(QModelIndex());
        }
        QCOMPARE(model.rowCount(), 1100);
        const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now() - t0)
                                   .count();
        std::cout << "[Slice 090 Benchmark] 100k virtualized init + 10 pages: " << elapsedMs
                  << " ms\n";
    }

    void tabsModesStatesAndScrollRestore() {
        LibraryListModel model;
        model.setPageSource(std::make_shared<LargeCatalogPageSource>(250));

        model.saveScrollOffset(QStringLiteral("videos"), 420.5);
        model.setActiveTab(QStringLiteral("music"));
        model.setMusicSubTab(QStringLiteral("albums"));
        QCOMPARE(model.rowCount(), 100);
        QCOMPARE(model.scrollOffsetForTab(QStringLiteral("videos")), 420.5);

        model.setViewMode(QStringLiteral("grid"));
        QCOMPARE(model.viewMode(), QStringLiteral("grid"));

        model.setActiveTab(QStringLiteral("playlists"));
        QVERIFY(model.empty());

        model.setLoadingState(true);
        QVERIFY(!model.empty());
        model.setLoadingState(false);

        model.setErrorMessage(QStringLiteral("Catalog unavailable"));
        QVERIFY(!model.empty());
    }

    void qmlScreenLoadsCleanly() {
        QQmlEngine engine;
        QQmlComponent component(
            &engine, QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/src/ui/qml/LibraryScreen.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> obj(component.create());
        QVERIFY(obj != nullptr);
    }

    void addFolderUrlScansMediaAndHandlesInvalidPaths() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QFile mediaFile(tempDir.filePath(QStringLiteral("sample_clip.mp4")));
        QVERIFY(mediaFile.open(QIODevice::WriteOnly));
        mediaFile.write("dummy");
        mediaFile.close();

        LibraryListModel model;
        QVERIFY(model.addFolderUrl(QUrl::fromLocalFile(tempDir.path())));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), LibraryListModel::TitleRole).toString(),
                 QStringLiteral("sample_clip"));
        QVERIFY(model.pathForIndex(0).endsWith(QStringLiteral("sample_clip.mp4")));
        QVERIFY(model.errorMessage().isEmpty());

        QVERIFY(!model.addFolderUrl(QUrl()));
        QVERIFY(!model.addFolderUrl(
            QUrl::fromLocalFile(tempDir.filePath(QStringLiteral("nonexistent_dir")))));
        QVERIFY(!model.errorMessage().isEmpty());
    }
};

QTEST_MAIN(LibraryUiTests)
#include "test_library_ui.moc"
