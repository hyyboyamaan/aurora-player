#include "aurora/app/IFileOpener.hpp"
#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/MediaFileFilters.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/platform/QtFileOpener.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest/QtTest>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::platform;
using namespace aurora::ui::bridge;

namespace {

class SpyLogger final : public ILogger {
  public:
    std::vector<std::string> messages{};

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return LogLevel::Trace;
    }

    void log(LogLevel /*level*/, std::string_view /*category*/, std::string_view message,
             std::vector<LogField> fields = {}) override {
        messages.emplace_back(message);
        for (const auto& f : fields) {
            messages.push_back(f.value);
        }
    }
};

class InMemorySettingsStore final : public ISettingsStore {
  public:
    std::map<std::string, SettingValue, std::less<>> values{};

    Result<std::optional<SettingValue>> get(std::string_view key) const override {
        const auto it = values.find(key);
        if (it == values.end()) {
            return Result<std::optional<SettingValue>>::ok(std::nullopt);
        }
        return Result<std::optional<SettingValue>>::ok(it->second);
    }

    Result<void> set(std::string_view key, const SettingValue& value) override {
        values.insert_or_assign(std::string(key), value);
        return Result<void>::ok();
    }

    Result<void> remove(std::string_view key) override {
        values.erase(std::string(key));
        return Result<void>::ok();
    }

    [[nodiscard]] bool contains(std::string_view key) const override {
        return values.find(key) != values.end();
    }
};

class FakeFileOpener final : public IFileOpener {
  public:
    std::vector<std::string> initialDirsReceived{};
    Result<std::vector<MediaLocator>> nextResult{
        Result<std::vector<MediaLocator>>::ok(std::vector<MediaLocator>{})};
    FileOpenMode lastMode{FileOpenMode::SingleMedia};

    void setInitialDirectory(std::string directory) override {
        initialDirsReceived.push_back(std::move(directory));
    }

    void openFiles(FileOpenMode mode, OpenCallback onDone) override {
        lastMode = mode;
        if (onDone) {
            onDone(nextResult);
        }
    }
};

class MockPlaybackService final : public IPlaybackService {
  public:
    std::vector<std::string> openedPaths{};
    std::vector<MediaItem> enqueuedItems{};

    void open(const PlaybackOpenRequest& request, CompletionCallback onDone) override {
        openedPaths.emplace_back(request.locator.rawString());
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void play(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void pause(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void stop(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void seek(const PlaybackSeekTarget& /*target*/, CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> setVolume(double /*volume01*/) override {
        return Result<void>::ok();
    }
    Result<void> setMute(bool /*muted*/) override {
        return Result<void>::ok();
    }
    Result<void> setSpeed(double /*speed*/) override {
        return Result<void>::ok();
    }
    Result<void> selectTrack(TrackKind /*kind*/, std::optional<std::int64_t> /*trackId*/) override {
        return Result<void>::ok();
    }
    void addExternalSubtitle(const MediaLocator& /*subtitleLocator*/, bool /*selectNow*/,
                             CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> removeExternalSubtitle(std::int64_t /*trackId*/) override {
        return Result<void>::ok();
    }
    Result<std::uint64_t> enqueue(MediaItem item) override {
        enqueuedItems.push_back(std::move(item));
        return Result<std::uint64_t>::ok(enqueuedItems.size());
    }
    Result<void> removeFromQueue(std::size_t /*index*/) override {
        return Result<void>::ok();
    }
    void next(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void previous(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    PlaybackState state() const noexcept override {
        return PlaybackState::Idle;
    }
    PlaybackPosition position() const noexcept override {
        return {};
    }
    PlaybackCapabilities capabilities() const noexcept override {
        return PlaybackCapabilities::none();
    }
    std::vector<TrackInfo> tracks() const override {
        return {};
    }
};

void touchFile(const QString& path) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("stub");
    f.close();
}

} // namespace

class OpenFileTest final : public QObject {
    Q_OBJECT

  private slots:
    void filtersSingleSourceOfTruth() {
        const auto& specs = mediaFilterSpecs();
        QCOMPARE(specs.size(), std::size_t{5});
        QCOMPARE(
            QString::fromUtf8(specs[0].label.data(), static_cast<qsizetype>(specs[0].label.size())),
            QStringLiteral("Video"));
        QCOMPARE(
            QString::fromUtf8(specs[1].label.data(), static_cast<qsizetype>(specs[1].label.size())),
            QStringLiteral("Audio"));
        QCOMPARE(
            QString::fromUtf8(specs[2].label.data(), static_cast<qsizetype>(specs[2].label.size())),
            QStringLiteral("Playlists"));
        QCOMPARE(
            QString::fromUtf8(specs[3].label.data(), static_cast<qsizetype>(specs[3].label.size())),
            QStringLiteral("Subtitles"));
        QCOMPARE(
            QString::fromUtf8(specs[4].label.data(), static_cast<qsizetype>(specs[4].label.size())),
            QStringLiteral("All files"));

        ManualDispatcher dispatcher;
        PlaybackViewModel vm(nullptr, &dispatcher);
        QtFileOpener qtOpener;
        QCOMPARE(vm.mediaNameFilters(), qtOpener.mediaNameFilters());
        QVERIFY(vm.mediaNameFilters().size() >= 6);
    }

    void multiSelectPlayFirstAndEnqueueConfigurable() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString f1 = dir.filePath(QStringLiteral("clip1.mkv"));
        const QString f2 = dir.filePath(QStringLiteral("clip2.mp4"));
        const QString f3 = dir.filePath(QStringLiteral("clip3.mp3"));
        touchFile(f1);
        touchFile(f2);
        touchFile(f3);

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        FakeFileOpener opener;
        opener.nextResult = Result<std::vector<MediaLocator>>::ok(std::vector<MediaLocator>{
            MediaLocator::fromLocalPath(f1.toUtf8().toStdString()).value(),
            MediaLocator::fromLocalPath(f2.toUtf8().toStdString()).value(),
            MediaLocator::fromLocalPath(f3.toUtf8().toStdString()).value(),
        });

        PlaybackViewModel vm(&service, &dispatcher);
        vm.setFileOpener(&opener);

        // Default: playFirstEnqueueRest == true
        QVERIFY(vm.playFirstEnqueueRest());
        vm.requestOpenFiles(true);
        QCOMPARE(opener.lastMode, FileOpenMode::MultipleMedia);
        QCOMPARE(service.openedPaths.size(), std::size_t{1});
        QCOMPARE(QString::fromStdString(service.openedPaths[0]), f1);
        QCOMPARE(service.enqueuedItems.size(), std::size_t{2});
        QCOMPARE(
            QString::fromStdString(std::string(service.enqueuedItems[0].locator().rawString())),
            f2);
        QCOMPARE(
            QString::fromStdString(std::string(service.enqueuedItems[1].locator().rawString())),
            f3);

        // Configurable: playFirstEnqueueRest == false enqueues all
        service.openedPaths.clear();
        service.enqueuedItems.clear();
        vm.setPlayFirstEnqueueRest(false);
        vm.requestOpenFiles(true);
        QCOMPARE(service.openedPaths.size(), std::size_t{0});
        QCOMPARE(service.enqueuedItems.size(), std::size_t{3});
    }

    void lastDirectoryRememberedOnlyWhenHistoryEnabled() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString f1 = dir.filePath(QStringLiteral("movie.mkv"));
        touchFile(f1);

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        FakeFileOpener opener;
        InMemorySettingsStore settings;
        opener.nextResult = Result<std::vector<MediaLocator>>::ok(std::vector<MediaLocator>{
            MediaLocator::fromLocalPath(f1.toUtf8().toStdString()).value(),
        });

        PlaybackViewModel vm(&service, &dispatcher);
        vm.setFileOpener(&opener);
        vm.setSettingsStore(&settings);

        // History OFF by default: never stores directory.
        QVERIFY(!vm.historyEnabled());
        vm.requestOpenFiles(false);
        QVERIFY(vm.lastOpenDirectory().isEmpty());
        const auto storedOff = settings.get("ui.lastOpenDirectory").value();
        QVERIFY(!storedOff.has_value() || std::get<std::string>(*storedOff).empty());
        QCOMPARE(opener.initialDirsReceived.back(), std::string{});

        // Enable history: stores directory and passes it on subsequent opens.
        vm.setHistoryEnabled(true);
        vm.requestOpenFiles(false);
        QCOMPARE(vm.lastOpenDirectory(), QDir(dir.path()).absolutePath());
        const auto storedOn = settings.get("ui.lastOpenDirectory").value();
        QVERIFY(storedOn.has_value());
        QCOMPARE(QString::fromStdString(std::get<std::string>(*storedOn)),
                 QDir(dir.path()).absolutePath());

        vm.requestOpenFiles(false);
        QCOMPARE(QString::fromStdString(opener.initialDirsReceived.back()),
                 QDir(dir.path()).absolutePath());

        // Disable history again: clears stored directory.
        vm.setHistoryEnabled(false);
        QVERIFY(vm.lastOpenDirectory().isEmpty());
        const auto cleared = settings.get("ui.lastOpenDirectory").value();
        QVERIFY(cleared.has_value() && std::get<std::string>(*cleared).empty());
    }

    void unsupportedAndMissingFilesShowInlineErrorWithoutLoggingRawPaths() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString unsupported = dir.filePath(QStringLiteral("secret_notes.txt"));
        const QString missing = dir.filePath(QStringLiteral("missing_secret_clip.mkv"));
        touchFile(unsupported);

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        SpyLogger logger;
        PlaybackViewModel vm(&service, &dispatcher);
        vm.setLogger(&logger);

        vm.openLocalFile(unsupported);
        QVERIFY(
            vm.inlineErrorMessage().contains(QStringLiteral("unsupported"), Qt::CaseInsensitive));
        QCOMPARE(service.openedPaths.size(), std::size_t{0});

        vm.openLocalFile(missing);
        QVERIFY(vm.inlineErrorMessage().contains(QStringLiteral("missing"), Qt::CaseInsensitive));
        QCOMPARE(service.openedPaths.size(), std::size_t{0});

        // Verify zero raw paths or filenames leaked into logs.
        QVERIFY(!logger.messages.empty());
        const std::string dirUtf8 = dir.path().toUtf8().toStdString();
        for (const auto& msg : logger.messages) {
            QVERIFY2(msg.find(dirUtf8) == std::string::npos, msg.c_str());
            QVERIFY2(msg.find("secret_notes") == std::string::npos, msg.c_str());
            QVERIFY2(msg.find("missing_secret_clip") == std::string::npos, msg.c_str());
        }

        vm.clearError();
        QVERIFY(vm.inlineErrorMessage().isEmpty());
    }

    void openFolderUsesNaturalNumericSortAndHandlesEmptyFolder() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        FakeFileOpener opener;
        opener.nextResult = Result<std::vector<MediaLocator>>::ok(std::vector<MediaLocator>{
            MediaLocator::fromLocalPath(dir.path().toUtf8().toStdString()).value(),
        });

        PlaybackViewModel vm(&service, &dispatcher);
        vm.setFileOpener(&opener);

        // Empty folder produces recoverable inline message.
        vm.requestOpenFolder();
        QCOMPARE(opener.lastMode, FileOpenMode::Folder);
        QVERIFY(vm.inlineErrorMessage().contains(QStringLiteral("No supported media"),
                                                 Qt::CaseInsensitive));

        // Populate files out of order + non-media files.
        touchFile(dir.filePath(QStringLiteral("ep10.mkv")));
        touchFile(dir.filePath(QStringLiteral("ep2.mkv")));
        touchFile(dir.filePath(QStringLiteral("ep1.mkv")));
        touchFile(dir.filePath(QStringLiteral("readme.txt")));
        touchFile(dir.filePath(QStringLiteral("ep1.srt")));

        vm.requestOpenFolder();
        QVERIFY(vm.inlineErrorMessage().isEmpty());
        QCOMPARE(service.openedPaths.size(), std::size_t{1});
        QCOMPARE(QFileInfo(QString::fromStdString(service.openedPaths[0])).fileName(),
                 QStringLiteral("ep1.mkv"));
        QCOMPARE(service.enqueuedItems.size(), std::size_t{2});
        QCOMPARE(QFileInfo(QString::fromStdString(
                               std::string(service.enqueuedItems[0].locator().rawString())))
                     .fileName(),
                 QStringLiteral("ep2.mkv"));
        QCOMPARE(QFileInfo(QString::fromStdString(
                               std::string(service.enqueuedItems[1].locator().rawString())))
                     .fileName(),
                 QStringLiteral("ep10.mkv"));
    }

    void playerScreenDisplaysInlineBannerAndFolderButton() {
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(900, 600);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));

        std::unique_ptr<QObject> rootObj(component.create(view.rootContext()));
        auto* rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        QVERIFY(rootItem != nullptr);
        rootItem->setProperty("viewModel", QVariant::fromValue(&vm));
        view.setContent(QUrl(), &component, rootItem);
        view.show();
        QCoreApplication::processEvents();

        auto* folderBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("emptyOpenFolderButton"));
        auto* banner = rootItem->findChild<QQuickItem*>(QStringLiteral("errorBanner"));
        QVERIFY(folderBtn != nullptr && banner != nullptr);
        QVERIFY(folderBtn->isVisible());
        QVERIFY(!banner->isVisible());

        vm.openLocalFile(QStringLiteral("/nonexistent/path/video.xyz"));
        QCoreApplication::processEvents();
        QVERIFY(banner->isVisible());

        QMetaObject::invokeMethod(banner, "dismissed");
        QCoreApplication::processEvents();
        QVERIFY(!banner->isVisible());
    }
};

QTEST_MAIN(OpenFileTest)
#include "test_open_file.moc"
