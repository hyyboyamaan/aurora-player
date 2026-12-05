#include "aurora/app/composition/AppComposition.hpp"
#include "aurora/domain/BuildInfo.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTimer>
#include <QUrl>

#include <cstdlib>
#include <iostream>

#ifndef AURORA_APP_ID
#define AURORA_APP_ID "org.example.aurora"
#endif

#ifndef AURORA_DISPLAY_NAME
#define AURORA_DISPLAY_NAME "Aurora Player (Provisional)"
#endif

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationDomain(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setOrganizationName(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setApplicationName(QStringLiteral(AURORA_DISPLAY_NAME));
    QGuiApplication::setApplicationVersion(
        QString::fromUtf8(aurora::domain::BuildInfo::version().data(),
                          static_cast<qsizetype>(aurora::domain::BuildInfo::version().size()))
    );

    auto composition = aurora::app::composition::AppComposition::createDefault();

    QQmlApplicationEngine engine;
    bool loadFailed = false;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [&loadFailed]() {
            loadFailed = true;
            std::cerr << "FATAL: Failed to load Aurora QML shell (Main.qml).\n";
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection
    );

    const QUrl mainQmlUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/Main.qml"));
    engine.load(mainQmlUrl);
    if (engine.rootObjects().isEmpty() || loadFailed) {
        std::cerr << "FATAL: QML root objects empty; exiting non-zero.\n";
        composition->shutdown();
        return 1;
    }

    // Smoke-test exit hook (used with QT_QPA_PLATFORM=offscreen in CI/CTest)
    if (qEnvironmentVariableIsSet("AURORA_SMOKE_TEST_EXIT")) {
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
    }

    const int exitCode = QGuiApplication::exec();
    composition->shutdown();
    return exitCode;
}
