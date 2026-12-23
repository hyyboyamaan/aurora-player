#include "aurora/ui/bridge/PreferencesViewModel.hpp"

#include <QVariantMap>
#include <cstdint>
#include <string>
#include <variant>

namespace aurora::ui::bridge {

using namespace aurora::domain::settings;

PreferencesViewModel::PreferencesViewModel(aurora::app::ISettingsStore* store,
                                           PlaybackViewModel* playbackVm, Theme* theme,
                                           aurora::app::IRecentMediaStore* recents, QObject* parent)
    : QObject(parent), store_(store), playbackVm_(playbackVm), theme_(theme), recents_(recents) {
    initDescriptors();
    loadFromStore();
}

void PreferencesViewModel::initDescriptors() {
    descriptors_ = {
        PreferenceDescriptor{
            .key = QStringLiteral("playback.skipForwardSeconds"),
            .section = QStringLiteral("Playback"),
            .label = QStringLiteral("Skip forward interval (s)"),
            .kind = QStringLiteral("int"),
            .minInt = static_cast<int>(PlaybackSettings::kMinSkipSeconds),
            .maxInt = static_cast<int>(PlaybackSettings::kMaxSkipSeconds),
            .defaultValue = static_cast<int>(PlaybackSettings::kDefaultSkipSeconds),
        },
        PreferenceDescriptor{
            .key = QStringLiteral("playback.skipBackwardSeconds"),
            .section = QStringLiteral("Playback"),
            .label = QStringLiteral("Skip backward interval (s)"),
            .kind = QStringLiteral("int"),
            .minInt = static_cast<int>(PlaybackSettings::kMinSkipSeconds),
            .maxInt = static_cast<int>(PlaybackSettings::kMaxSkipSeconds),
            .defaultValue = static_cast<int>(PlaybackSettings::kDefaultSkipSeconds),
        },
        PreferenceDescriptor{
            .key = QStringLiteral("playback.exactSeek"),
            .section = QStringLiteral("Playback"),
            .label = QStringLiteral("Exact (frame-accurate) seeking"),
            .kind = QStringLiteral("bool"),
            .defaultValue = false,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("ui.theme"),
            .section = QStringLiteral("Appearance"),
            .label = QStringLiteral("Theme"),
            .kind = QStringLiteral("choice"),
            .choices = {QStringLiteral("system"), QStringLiteral("light"), QStringLiteral("dark"),
                        QStringLiteral("highContrast")},
            .defaultValue = QStringLiteral("system"),
        },
        PreferenceDescriptor{
            .key = QStringLiteral("ui.reducedMotion"),
            .section = QStringLiteral("Appearance"),
            .label = QStringLiteral("Reduce motion"),
            .kind = QStringLiteral("bool"),
            .defaultValue = false,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("ui.language"),
            .section = QStringLiteral("Appearance"),
            .label = QStringLiteral("Interface language"),
            .kind = QStringLiteral("choice"),
            .choices = {QStringLiteral("system"), QStringLiteral("en")},
            .defaultValue = QStringLiteral("system"),
            .requiresRestart = true,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("privacy.recordHistory"),
            .section = QStringLiteral("Privacy"),
            .label = QStringLiteral("Record local playback history"),
            .kind = QStringLiteral("bool"),
            .defaultValue = false,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("privacy.requireNetworkConfirmation"),
            .section = QStringLiteral("Privacy"),
            .label = QStringLiteral("Confirm before opening network streams"),
            .kind = QStringLiteral("bool"),
            .defaultValue = true,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("playback.streamCacheMb"),
            .section = QStringLiteral("Advanced"),
            .label = QStringLiteral("Stream cache size limit (MiB)"),
            .kind = QStringLiteral("int"),
            .minInt = 0,
            .maxInt = 2048,
            .defaultValue = 64,
        },
        PreferenceDescriptor{
            .key = QStringLiteral("playback.streamCacheSeconds"),
            .section = QStringLiteral("Advanced"),
            .label = QStringLiteral("Stream cache duration limit (s)"),
            .kind = QStringLiteral("int"),
            .minInt = 0,
            .maxInt = 3600,
            .defaultValue = 60,
        },
    };
}

void PreferencesViewModel::setStore(aurora::app::ISettingsStore* store) {
    store_ = store;
    loadFromStore();
}

void PreferencesViewModel::loadFromStore() {
    for (const auto& d : descriptors_) {
        QVariant val = d.defaultValue;
        if (store_ != nullptr) {
            const auto res = store_->get(d.key.toStdString());
            if (res.isOk() && res.value().has_value()) {
                const auto& raw = *res.value();
                if (const auto* iv = std::get_if<std::int64_t>(&raw)) {
                    val = static_cast<int>(*iv);
                } else if (const auto* bv = std::get_if<bool>(&raw)) {
                    val = *bv;
                } else if (const auto* sv = std::get_if<std::string>(&raw)) {
                    val = QString::fromUtf8(sv->data(), static_cast<qsizetype>(sv->size()));
                }
            }
        }
        values_[d.key] = val;
    }
    emit settingsChanged();
}

const PreferenceDescriptor* PreferencesViewModel::findDescriptor(const QString& key) const {
    for (const auto& d : descriptors_) {
        if (d.key == key) {
            return &d;
        }
    }
    return nullptr;
}

void PreferencesViewModel::setSelectedSection(const QString& section) {
    if (selectedSection_ != section) {
        selectedSection_ = section;
        emit selectedSectionChanged();
        emit settingsChanged();
    }
}

void PreferencesViewModel::setSearchQuery(const QString& query) {
    if (searchQuery_ != query) {
        searchQuery_ = query;
        emit searchQueryChanged();
        emit settingsChanged();
    }
}

QVariant PreferencesViewModel::valueForKey(const QString& key) const {
    const auto it = values_.find(key);
    return it != values_.end() ? it->second : QVariant{};
}

QString PreferencesViewModel::privacySummary() const {
    const bool hist = valueForKey(QStringLiteral("privacy.recordHistory")).toBool();
    std::size_t recentCount = 0;
    if (recents_ != nullptr) {
        if (const auto res = recents_->listRecent(100); res.isOk()) {
            recentCount = res.value().size();
        }
    }
    return QStringLiteral("History: %1 | Recent entries: %2")
        .arg(hist ? QStringLiteral("Enabled") : QStringLiteral("Disabled"))
        .arg(static_cast<int>(recentCount));
}

QVariantList PreferencesViewModel::visibleSettings() const {
    QVariantList out;
    const QString q = searchQuery_.trimmed().toLower();
    for (const auto& d : descriptors_) {
        if (q.isEmpty()) {
            if (d.section != selectedSection_) {
                continue;
            }
        } else if (!d.label.toLower().contains(q) && !d.key.toLower().contains(q) &&
                   !d.section.toLower().contains(q)) {
            continue;
        }
        QVariantMap row;
        row.insert(QStringLiteral("key"), d.key);
        row.insert(QStringLiteral("section"), d.section);
        row.insert(QStringLiteral("label"), d.label);
        row.insert(QStringLiteral("kind"), d.kind);
        row.insert(QStringLiteral("minInt"), d.minInt);
        row.insert(QStringLiteral("maxInt"), d.maxInt);
        row.insert(QStringLiteral("choices"), d.choices);
        row.insert(QStringLiteral("requiresRestart"), d.requiresRestart);
        row.insert(QStringLiteral("value"), valueForKey(d.key));
        out.push_back(row);
    }
    return out;
}

bool PreferencesViewModel::setSettingValue(const QString& key, const QVariant& value) {
    const PreferenceDescriptor* d = findDescriptor(key);
    if (d == nullptr) {
        validationError_ = QStringLiteral("Unknown setting key: %1").arg(key);
        emit validationErrorChanged();
        return false;
    }

    QVariant validated = value;
    if (d->kind == QStringLiteral("int")) {
        bool ok = false;
        const int iv = value.toInt(&ok);
        if (!ok || iv < d->minInt || iv > d->maxInt) {
            validationError_ = QStringLiteral("%1 must be an integer between %2 and %3.")
                                   .arg(d->label)
                                   .arg(d->minInt)
                                   .arg(d->maxInt);
            emit validationErrorChanged();
            return false;
        }
        validated = iv;
        if (store_ != nullptr) {
            (void)store_->set(key.toStdString(), static_cast<std::int64_t>(iv));
        }
    } else if (d->kind == QStringLiteral("bool")) {
        const bool bv = value.toBool();
        validated = bv;
        if (store_ != nullptr) {
            (void)store_->set(key.toStdString(), bv);
        }
    } else if (d->kind == QStringLiteral("choice")) {
        const QString sv = value.toString();
        if (!d->choices.contains(sv)) {
            validationError_ = QStringLiteral("Invalid option '%1' for %2.").arg(sv, d->label);
            emit validationErrorChanged();
            return false;
        }
        validated = sv;
        if (store_ != nullptr) {
            (void)store_->set(key.toStdString(), sv.toStdString());
        }
    }

    values_[key] = validated;
    if (!validationError_.isEmpty()) {
        validationError_.clear();
        emit validationErrorChanged();
    }
    applyLiveSideEffects(key, validated);
    emit settingsChanged();
    return true;
}

void PreferencesViewModel::applyLiveSideEffects(const QString& key, const QVariant& value) {
    if (playbackVm_ != nullptr) {
        if (key == QStringLiteral("playback.skipForwardSeconds")) {
            playbackVm_->setSkipForwardSeconds(value.toInt());
        } else if (key == QStringLiteral("playback.skipBackwardSeconds")) {
            playbackVm_->setSkipBackwardSeconds(value.toInt());
        } else if (key == QStringLiteral("playback.exactSeek")) {
            playbackVm_->setExactSeek(value.toBool());
        } else if (key == QStringLiteral("privacy.recordHistory")) {
            playbackVm_->setHistoryEnabled(value.toBool());
        }
    }
    if (theme_ != nullptr) {
        if (key == QStringLiteral("ui.theme")) {
            theme_->setThemeMode(value.toString());
        } else if (key == QStringLiteral("ui.reducedMotion")) {
            theme_->setReducedMotionSetting(value.toBool());
        }
    }
}

void PreferencesViewModel::resetSection(const QString& section) {
    for (const auto& d : descriptors_) {
        if (d.section == section) {
            (void)setSettingValue(d.key, d.defaultValue);
        }
    }
}

void PreferencesViewModel::resetAll() {
    for (const auto& d : descriptors_) {
        (void)setSettingValue(d.key, d.defaultValue);
    }
}

void PreferencesViewModel::clearHistory() {
    (void)setSettingValue(QStringLiteral("privacy.recordHistory"), false);
    clearRecent();
}

void PreferencesViewModel::clearRecent() {
    if (recents_ != nullptr) {
        (void)recents_->clear();
    }
    emit settingsChanged();
}

void PreferencesViewModel::deleteAllAppData() {
    clearRecent();
    if (store_ != nullptr) {
        for (const auto& d : descriptors_) {
            (void)store_->remove(d.key.toStdString());
        }
    }
    resetAll();
}

void PreferencesViewModel::clearValidationError() {
    if (!validationError_.isEmpty()) {
        validationError_.clear();
        emit validationErrorChanged();
    }
}

} // namespace aurora::ui::bridge
