#include "aurora/ui/bridge/Theme.hpp"

#include <QColor>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStyleHints>
#include <QtTest/QtTest>
#include <memory>

using namespace aurora::ui::bridge;

class ThemeTest final : public QObject {
    Q_OBJECT

  private slots:
    void switchesThemesLiveAndTracksSystemColorScheme() {
        Theme theme;
        QSignalSpy themeSpy(&theme, &Theme::themeChanged);

        theme.setThemeMode(QStringLiteral("light"));
        QCOMPARE(theme.effectiveTheme(), QStringLiteral("light"));
        const QColor lightSurface = theme.surface();
        QVERIFY(lightSurface.lightnessF() > 0.8);

        theme.setThemeMode(QStringLiteral("dark"));
        QCOMPARE(theme.effectiveTheme(), QStringLiteral("dark"));
        const QColor darkSurface = theme.surface();
        QVERIFY(darkSurface.lightnessF() < 0.2);

        theme.setThemeMode(QStringLiteral("highContrast"));
        QCOMPARE(theme.effectiveTheme(), QStringLiteral("highContrast"));
        QCOMPARE(theme.surface(), QColor(QStringLiteral("#000000")));
        QCOMPARE(theme.onSurface(), QColor(QStringLiteral("#FFFFFF")));
        QVERIFY(themeSpy.count() >= 3);

        if (auto* hints = QGuiApplication::styleHints()) {
            theme.setThemeMode(QStringLiteral("system"));
            hints->setColorScheme(Qt::ColorScheme::Light);
            if (hints->colorScheme() == Qt::ColorScheme::Light) {
                QCOMPARE(theme.effectiveTheme(), QStringLiteral("light"));
                hints->setColorScheme(Qt::ColorScheme::Dark);
                QCOMPARE(theme.effectiveTheme(), QStringLiteral("dark"));
            }
            hints->unsetColorScheme();
        }
    }

    void reducedMotionSettingZeroesDurations() {
        Theme theme;
        QSignalSpy motionSpy(&theme, &Theme::motionChanged);

        QVERIFY(!theme.reducedMotionSetting());
        QVERIFY(theme.motionFastMs() > 0);
        QVERIFY(theme.motionNormalMs() > 0);
        QVERIFY(theme.motionSlowMs() > 0);

        theme.setReducedMotionSetting(true);
        QVERIFY(theme.motionReduced());
        QCOMPARE(theme.motionFastMs(), 0);
        QCOMPARE(theme.motionNormalMs(), 0);
        QCOMPARE(theme.motionSlowMs(), 0);
        QCOMPARE(motionSpy.count(), 1);
    }

    void qmlPropertyBindingUpdatesLiveOffscreen() {
        QQmlEngine engine;
        qmlRegisterSingletonType<Theme>(
            "Aurora.Ui", 1, 0, "Theme",
            [](QQmlEngine*, QJSEngine*) -> QObject* { return new Theme(); });

        QQmlComponent component(&engine);
        component.setData("import QtQuick\n"
                          "import Aurora.Ui 1.0\n"
                          "QtObject {\n"
                          "    property color bg: Theme.surface\n"
                          "    property int pad: Theme.spacingMd\n"
                          "    property int fast: Theme.motionFastMs\n"
                          "}\n",
                          QUrl(QStringLiteral("qrc:/theme_test.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> obj(component.create());
        QVERIFY(obj != nullptr);

        auto* theme =
            engine.singletonInstance<Theme*>(QStringLiteral("Aurora.Ui"), QStringLiteral("Theme"));
        QVERIFY(theme != nullptr);
        QCOMPARE(obj->property("pad").toInt(), theme->spacingMd());

        theme->setThemeMode(QStringLiteral("light"));
        QCOMPARE(obj->property("bg").value<QColor>(), theme->surface());

        theme->setThemeMode(QStringLiteral("highContrast"));
        QCOMPARE(obj->property("bg").value<QColor>(), QColor(QStringLiteral("#000000")));

        theme->setReducedMotionSetting(true);
        QCOMPARE(obj->property("fast").toInt(), 0);
    }

    void accentAndDensityOverridesUpdateLive() {
        Theme theme;
        QSignalSpy themeSpy(&theme, &Theme::themeChanged);
        QSignalSpy densitySpy(&theme, &Theme::densityChanged);

        theme.setThemeMode(QStringLiteral("dark"));
        QCOMPARE(theme.density(), 1.0);
        const int basePad = theme.spacingMd();
        const int baseTarget = theme.minTargetSize();

        QVERIFY(
            theme.applyThemeOverrideJson(QStringLiteral(R"({"accent":"#10B981","density":1.25})")));
        QCOMPARE(theme.accent(), QColor(QStringLiteral("#10B981")));
        QCOMPARE(theme.density(), 1.25);
        QVERIFY(theme.spacingMd() > basePad);
        QVERIFY(theme.minTargetSize() > baseTarget);
        QVERIFY(themeSpy.count() >= 2);
        QVERIFY(densitySpy.count() >= 1);

        QVERIFY(!theme.applyThemeOverrideJson(QStringLiteral(R"({"density":99.0})")));
        theme.clearThemeOverrides();
        QCOMPARE(theme.density(), 1.0);
    }
};

QTEST_MAIN(ThemeTest)
#include "test_theme.moc"
