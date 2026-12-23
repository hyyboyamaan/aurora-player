#pragma once

#include "aurora/app/IRecentMediaStore.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/domain/settings/Settings.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/Theme.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <vector>

namespace aurora::ui::bridge {

struct PreferenceDescriptor {
    QString key;
    QString section;
    QString label;
    QString kind; // "int" | "bool" | "choice"
    int minInt{0};
    int maxInt{0};
    QStringList choices{};
    QVariant defaultValue{};
    bool requiresRestart{false};
};

/// Metadata-driven settings ViewModel backing SettingsScreen.qml.
class PreferencesViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString selectedSection READ selectedSection WRITE setSelectedSection NOTIFY
                   selectedSectionChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QString validationError READ validationError NOTIFY validationErrorChanged)
    Q_PROPERTY(QString privacySummary READ privacySummary NOTIFY settingsChanged)
    Q_PROPERTY(bool librarySectionEnabled READ librarySectionEnabled CONSTANT)
    Q_PROPERTY(QVariantList visibleSettings READ visibleSettings NOTIFY settingsChanged)

  public:
    explicit PreferencesViewModel(QObject* parent = nullptr)
        : PreferencesViewModel(nullptr, nullptr, nullptr, nullptr, parent) {}
    explicit PreferencesViewModel(aurora::app::ISettingsStore* store,
                                  PlaybackViewModel* playbackVm = nullptr, Theme* theme = nullptr,
                                  aurora::app::IRecentMediaStore* recents = nullptr,
                                  QObject* parent = nullptr);

    void setStore(aurora::app::ISettingsStore* store);
    void setPlaybackViewModel(PlaybackViewModel* vm) noexcept {
        playbackVm_ = vm;
    }
    void setTheme(Theme* theme) noexcept {
        theme_ = theme;
    }
    void setRecentMediaStore(aurora::app::IRecentMediaStore* recents) noexcept {
        recents_ = recents;
    }

    [[nodiscard]] QString selectedSection() const noexcept {
        return selectedSection_;
    }
    void setSelectedSection(const QString& section);

    [[nodiscard]] QString searchQuery() const noexcept {
        return searchQuery_;
    }
    void setSearchQuery(const QString& query);

    [[nodiscard]] QString validationError() const noexcept {
        return validationError_;
    }
    [[nodiscard]] QString privacySummary() const;
    [[nodiscard]] bool librarySectionEnabled() const noexcept {
        return false; // Disabled until Phase 6 (Library).
    }

    [[nodiscard]] QVariantList visibleSettings() const;
    [[nodiscard]] Q_INVOKABLE QVariant valueForKey(const QString& key) const;
    Q_INVOKABLE bool setSettingValue(const QString& key, const QVariant& value);
    Q_INVOKABLE void resetSection(const QString& section);
    Q_INVOKABLE void resetAll();
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void clearRecent();
    Q_INVOKABLE void deleteAllAppData();
    Q_INVOKABLE void clearValidationError();

  signals:
    void selectedSectionChanged();
    void searchQueryChanged();
    void validationErrorChanged();
    void settingsChanged();

  private:
    void initDescriptors();
    void loadFromStore();
    void applyLiveSideEffects(const QString& key, const QVariant& value);
    [[nodiscard]] const PreferenceDescriptor* findDescriptor(const QString& key) const;

    aurora::app::ISettingsStore* store_{nullptr};
    PlaybackViewModel* playbackVm_{nullptr};
    Theme* theme_{nullptr};
    aurora::app::IRecentMediaStore* recents_{nullptr};

    QString selectedSection_{QStringLiteral("Playback")};
    QString searchQuery_{};
    QString validationError_{};
    std::vector<PreferenceDescriptor> descriptors_{};
    std::map<QString, QVariant> values_{};
};

} // namespace aurora::ui::bridge
