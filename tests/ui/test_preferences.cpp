#include "aurora/app/ISettingsStore.hpp"
#include "aurora/ui/bridge/PreferencesViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <map>
#include <string>

using namespace aurora::app;
using namespace aurora::domain::errors;
using namespace aurora::ui::bridge;

namespace {

QQuickItem* findQuickItem(QQuickItem* root, const QString& name) {
    if (root == nullptr) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findQuickItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}

class PrefsMemoryStore final : public ISettingsStore {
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

} // namespace

class PreferencesTests final : public QObject {
    Q_OBJECT

  private slots:
    void rejectsInvalidValuesPersistsAcrossRestartAndResets() {
        PrefsMemoryStore store;
        {
            PreferencesViewModel vm(&store);
            QVERIFY(!vm.librarySectionEnabled());

            // Out-of-range skip interval is rejected with clear message.
            QVERIFY(!vm.setSettingValue(QStringLiteral("playback.skipForwardSeconds"), 999));
            QVERIFY(!vm.validationError().isEmpty());

            // Valid value persists and clears validation error.
            QVERIFY(vm.setSettingValue(QStringLiteral("playback.skipForwardSeconds"), 30));
            QVERIFY(vm.validationError().isEmpty());
            QVERIFY(vm.setSettingValue(QStringLiteral("ui.theme"), QStringLiteral("dark")));
        }

        // Reload from store simulates restart persistence.
        PreferencesViewModel reloaded(&store);
        QCOMPARE(reloaded.valueForKey(QStringLiteral("playback.skipForwardSeconds")).toInt(), 30);
        QCOMPARE(reloaded.valueForKey(QStringLiteral("ui.theme")).toString(),
                 QStringLiteral("dark"));

        // Search filter finds matching entries across sections.
        reloaded.setSearchQuery(QStringLiteral("cache"));
        QCOMPARE(reloaded.visibleSettings().size(), 2);
        reloaded.setSearchQuery(QString{});

        // Reset section restores Playback defaults without resetting Appearance.
        reloaded.resetSection(QStringLiteral("Playback"));
        QCOMPARE(reloaded.valueForKey(QStringLiteral("playback.skipForwardSeconds")).toInt(), 10);
        QCOMPARE(reloaded.valueForKey(QStringLiteral("ui.theme")).toString(),
                 QStringLiteral("dark"));

        // Delete all app data wipes store and resets all sections.
        reloaded.deleteAllAppData();
        QCOMPARE(reloaded.valueForKey(QStringLiteral("ui.theme")).toString(),
                 QStringLiteral("system"));
    }

    void settingsScreenQmlLoadsAndSwitchesSections() {
        PrefsMemoryStore store;
        PreferencesViewModel vm(&store);
        ShortcutController sc;
        QVERIFY(!sc.shortcutItems().isEmpty());
        QQuickView view;
        view.resize(900, 620);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/SettingsScreen.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));

        QObject* obj = component.createWithInitialProperties({
            {QStringLiteral("viewModel"), QVariant::fromValue(&vm)},
        });
        auto* rootItem = qobject_cast<QQuickItem*>(obj);
        QVERIFY(rootItem != nullptr);
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/SettingsScreen.qml")),
                        &component, rootItem);
        view.show();
        QCoreApplication::processEvents();

        auto* libTab = findQuickItem(rootItem, QStringLiteral("sectionTab_Library"));
        QVERIFY(libTab != nullptr);
        QVERIFY(!libTab->isEnabled());

        vm.setSelectedSection(QStringLiteral("Privacy"));
        QCoreApplication::processEvents();
        auto* summary = findQuickItem(rootItem, QStringLiteral("privacySummaryText"));
        QVERIFY(summary != nullptr);
        QVERIFY(summary->isVisible());

        // Slice 185: Shortcuts section displays ShortcutController bindings, remaps, and resets.
        rootItem->setProperty("shortcutController", QVariant::fromValue(&sc));
        vm.setSelectedSection(QStringLiteral("Shortcuts"));
        QCoreApplication::processEvents();
        auto* shortcutsBox = findQuickItem(rootItem, QStringLiteral("shortcutsSectionContainer"));
        QVERIFY(shortcutsBox != nullptr);
        QVERIFY(shortcutsBox->isVisible());

        QVERIFY(
            sc.remapFromQtKey(QStringLiteral("playback.play_pause"), Qt::Key_K, Qt::NoModifier));
        QCOMPARE(sc.shortcutFor(QStringLiteral("playback.play_pause")), QStringLiteral("K"));
        QVERIFY(!sc.remapShortcut(QStringLiteral("audio.mute"), QStringLiteral("K")));
        QVERIFY(!sc.lastConflictMessage().isEmpty());
        sc.resetShortcut(QStringLiteral("playback.play_pause"));
        QCOMPARE(sc.shortcutFor(QStringLiteral("playback.play_pause")), QStringLiteral("Space"));
    }
};

QTEST_MAIN(PreferencesTests)
#include "test_preferences.moc"
