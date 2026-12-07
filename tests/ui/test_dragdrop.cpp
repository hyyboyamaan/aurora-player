#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/DropProcessor.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QDir>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFile>
#include <QMimeData>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest/QtTest>
#include <atomic>
#include <filesystem>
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

class MockPlaybackService final : public IPlaybackService {
  public:
    PlaybackState currentState{PlaybackState::Idle};
    std::vector<std::string> openedPaths{};
    std::vector<MediaItem> enqueuedItems{};
    std::vector<std::string> addedSubtitles{};

    void open(const PlaybackOpenRequest& request, CompletionCallback onDone) override {
        openedPaths.emplace_back(request.locator.rawString());
        currentState = PlaybackState::Playing;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void play(CompletionCallback onDone) override {
        currentState = PlaybackState::Playing;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void pause(CompletionCallback onDone) override {
        currentState = PlaybackState::Paused;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void stop(CompletionCallback onDone) override {
        currentState = PlaybackState::Idle;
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
    void addExternalSubtitle(const MediaLocator& subtitleLocator, bool /*selectNow*/,
                             CompletionCallback onDone) override {
        addedSubtitles.emplace_back(subtitleLocator.rawString());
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
        return currentState;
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

void drainUntilDone(PlaybackViewModel& vm, ManualDispatcher& dispatcher) {
    QElapsedTimer timer;
    timer.start();
    while (vm.dropProcessing() && timer.elapsed() < 5000) {
        dispatcher.pumpAll();
        QCoreApplication::processEvents();
        QTest::qWait(10);
    }
    dispatcher.pumpAll();
    QCoreApplication::processEvents();
    QVERIFY(!vm.dropProcessing());
}

} // namespace

class DragDropTest final : public QObject {
    Q_OBJECT

  private slots:
    void syntheticDropEventsAndOverlayAffordance() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString f1 = dir.filePath(QStringLiteral("movie.mkv"));
        touchFile(f1);

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(800, 600);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));

        std::unique_ptr<QObject> rootObj(component.create(view.rootContext()));
        auto* rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        QVERIFY(rootItem != nullptr);
        rootItem->setProperty("viewModel", QVariant::fromValue(&vm));
        view.setContent(QUrl(), &component, rootItem);
        view.show();
        rootItem->setSize(QSizeF(800, 600));
        QCoreApplication::processEvents();

        auto* overlay = rootItem->findChild<QQuickItem*>(QStringLiteral("dropOverlay"));
        QVERIFY(overlay != nullptr);
        QVERIFY(!overlay->isVisible());

        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(f1)});
        const QPointF center(400.0, 300.0);

        QDragEnterEvent enterEv(center, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&view, &enterEv);
        QCoreApplication::processEvents();
        QVERIFY(overlay->isVisible());

        QDragLeaveEvent leaveEv;
        QCoreApplication::sendEvent(&view, &leaveEv);
        QCoreApplication::processEvents();
        QVERIFY(!overlay->isVisible());

        QDragEnterEvent enterAgain(center, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&view, &enterAgain);
        QDropEvent dropEv(center, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&view, &dropEv);
        drainUntilDone(vm, dispatcher);

        QCOMPARE(service.openedPaths.size(), std::size_t{1});
        QCOMPARE(QString::fromStdString(service.openedPaths[0]), f1);
    }

    void hostileAndNonFileUrlsAreRejectedWithoutNetworkFetch() {
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        SpyLogger logger;
        PlaybackViewModel vm(&service, &dispatcher);
        vm.setLogger(&logger);

        const QString longUrl =
            QStringLiteral("file:///") + QString(5000, QLatin1Char('a')) + QStringLiteral(".mkv");
        const QStringList hostile = {
            QStringLiteral("https://example.com/evil.mp4"),
            QStringLiteral("http://127.0.0.1:8080/video.mkv"),
            QStringLiteral("rtsp://example.com/live"),
            QStringLiteral("javascript:alert(1)"),
            QStringLiteral("://malformed-url"),
            QStringLiteral("file://remote-host/share/secret.mkv"),
            longUrl,
        };

        vm.handleDroppedUrls(hostile);
        drainUntilDone(vm, dispatcher);

        QCOMPARE(service.openedPaths.size(), std::size_t{0});
        QCOMPARE(service.enqueuedItems.size(), std::size_t{0});
        QVERIFY(!vm.inlineErrorMessage().isEmpty());
        for (const auto& msg : logger.messages) {
            QVERIFY2(msg.find("example.com") == std::string::npos, msg.c_str());
            QVERIFY2(msg.find("remote-host") == std::string::npos, msg.c_str());
        }
    }

    void behaviorMatrixMediaMultipleAndSubtitles() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString m1 = dir.filePath(QStringLiteral("a.mkv"));
        const QString m2 = dir.filePath(QStringLiteral("b.mp4"));
        const QString sub = dir.filePath(QStringLiteral("a.srt"));
        touchFile(m1);
        touchFile(m2);
        touchFile(sub);

        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);

        // 1. Subtitle while Idle -> recoverable message, not attached.
        vm.handleDroppedUrls({QUrl::fromLocalFile(sub).toString()});
        drainUntilDone(vm, dispatcher);
        QCOMPARE(service.addedSubtitles.size(), std::size_t{0});
        QVERIFY(vm.inlineErrorMessage().contains(QStringLiteral("subtitle"), Qt::CaseInsensitive));

        // 2. Multiple media -> play first + enqueue rest.
        vm.handleDroppedUrls(
            {QUrl::fromLocalFile(m1).toString(), QUrl::fromLocalFile(m2).toString()});
        drainUntilDone(vm, dispatcher);
        QCOMPARE(service.openedPaths.size(), std::size_t{1});
        QCOMPARE(service.enqueuedItems.size(), std::size_t{1});

        // 3. Subtitle while Playing -> attach external subtitle.
        vm.postStateUpdate(PlaybackState::Playing);
        vm.handleDroppedUrls({QUrl::fromLocalFile(sub).toString()});
        drainUntilDone(vm, dispatcher);
        QCOMPARE(service.addedSubtitles.size(), std::size_t{1});
        QCOMPARE(QString::fromStdString(service.addedSubtitles[0]), sub);
    }

    void folderDropCapsDepthAndCancellationAndSymlinkLoop() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("nested/deep")));

        touchFile(root.filePath(QStringLiteral("ep1.mkv")));
        touchFile(root.filePath(QStringLiteral("ep2.mkv")));
        touchFile(root.filePath(QStringLiteral("nested/ep3.mkv")));
        touchFile(root.filePath(QStringLiteral("nested/ep4.mkv")));
        touchFile(root.filePath(QStringLiteral("nested/deep/ep5.mkv")));

        // Attempt a symlink loop if OS permits; ignore error if unprivileged on Windows.
        std::error_code symEc;
        const std::filesystem::path loopPath =
            std::filesystem::path(root.filePath(QStringLiteral("nested/loop_back")).toStdWString());
        const std::filesystem::path targetPath = std::filesystem::path(root.path().toStdWString());
        std::filesystem::create_directory_symlink(targetPath, loopPath, symEc);

        // Depth cap = 1 (excludes nested/deep) and folder file cap = 3.
        DropLimits limits;
        limits.maxRecursionDepth = 1;
        limits.maxFolderFiles = 3;

        const DropBatchResult capped = processDroppedLocalPaths(
            {root.path().toUtf8().toStdString()}, limits, nullptr, nullptr);
        QVERIFY(!capped.cancelled);
        QVERIFY(capped.truncatedByCap);
        QCOMPARE(capped.mediaPaths.size(), std::size_t{3});

        // Cancellation flag stops traversal cleanly.
        std::atomic<bool> cancel{true};
        const DropBatchResult cancelled = processDroppedLocalPaths(
            {root.path().toUtf8().toStdString()}, limits, &cancel, nullptr);
        QVERIFY(cancelled.cancelled);

        // ViewModel folder drop + cancelDropProcessing safety.
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        vm.setDropLimits(limits);
        vm.handleDroppedUrls({QUrl::fromLocalFile(root.path()).toString()});
        drainUntilDone(vm, dispatcher);
        QCOMPARE(service.openedPaths.size(), std::size_t{1});
        QCOMPARE(service.enqueuedItems.size(), std::size_t{2});
    }
};

QTEST_MAIN(DragDropTest)
#include "test_dragdrop.moc"
