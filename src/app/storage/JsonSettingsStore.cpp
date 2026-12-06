#include "aurora/app/storage/JsonSettingsStore.hpp"

#include <cstdlib>
#include <utility>

namespace aurora::app::storage {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::settings;

namespace {

std::string defaultEnvLookup(std::string_view name) {
    const std::string key(name);
    const char* val = std::getenv(key.c_str());
    return val != nullptr ? std::string(val) : std::string{};
}

std::string joinPath(std::string_view dir, std::string_view leaf) {
    if (dir.empty()) {
        return std::string(leaf);
    }
    if (dir.back() == '/' || dir.back() == '\\') {
        return std::string(dir) + std::string(leaf);
    }
    return std::string(dir) + "/" + std::string(leaf);
}

} // namespace

std::string resolveSettingsConfigDirectory(const IPlatformInfo& platformInfo,
                                           std::function<std::string(std::string_view)> envLookup,
                                           std::string_view appDirName) {
    if (!envLookup) {
        envLookup = defaultEnvLookup;
    }

    const std::string_view os = platformInfo.osName();
    if (os == "windows") {
        const std::string appData = envLookup("APPDATA");
        if (!appData.empty()) {
            return joinPath(appData, appDirName);
        }
        return joinPath(".", appDirName);
    }
    if (os == "macos") {
        const std::string home = envLookup("HOME");
        if (!home.empty()) {
            return joinPath(joinPath(home, "Library/Application Support"), appDirName);
        }
        return joinPath(".", appDirName);
    }
    if (os == "android") {
        const std::string appPrivate = envLookup("AURORA_ANDROID_FILES_DIR");
        if (!appPrivate.empty()) {
            return joinPath(appPrivate, "config");
        }
        return "android-private/config";
    }
    // Linux / XDG default
    const std::string xdg = envLookup("XDG_CONFIG_HOME");
    if (!xdg.empty()) {
        return joinPath(xdg, appDirName);
    }
    const std::string home = envLookup("HOME");
    if (!home.empty()) {
        return joinPath(joinPath(home, ".config"), appDirName);
    }
    return joinPath(".", appDirName);
}

JsonSettingsStore::JsonSettingsStore(std::string configDir, IFileSystem& fs, IClock& clock,
                                     ILogger& logger, WarningCallback onWarning)
    : configDir_(std::move(configDir)), fs_(fs), clock_(clock), logger_(logger),
      onWarning_(std::move(onWarning)) {
    loadOrRecover();
}

std::string JsonSettingsStore::settingsPath() const {
    return joinPath(configDir_, "settings.json");
}

std::string JsonSettingsStore::backupPath() const {
    return joinPath(configDir_, "settings.json.bak");
}

std::string JsonSettingsStore::tempPath() const {
    return joinPath(configDir_, "settings.json.tmp");
}

void JsonSettingsStore::loadOrRecover() {
    std::lock_guard<std::mutex> lock(mutex_);
    data_ = Settings::defaults();

    const std::string primary = settingsPath();
    if (!fs_.exists(primary)) {
        // Check if a backup exists (e.g., power loss before rename)
        if (fs_.exists(backupPath())) {
            const auto bakRead = fs_.readFile(backupPath());
            if (bakRead.isOk()) {
                const auto parsed = Settings::fromJson(bakRead.value());
                if (!parsed.jsonMalformed) {
                    data_ = parsed.settings;
                    return;
                }
            }
        }
        return;
    }

    bool corrupted = false;
    const auto readRes = fs_.readFile(primary);
    if (readRes.isErr()) {
        corrupted = true;
    } else {
        const auto parsed = Settings::fromJson(readRes.value());
        if (parsed.jsonMalformed) {
            corrupted = true;
        } else {
            data_ = parsed.settings;
            if (!parsed.fallbackFields.empty()) {
                AURORA_LOG_WARN(logger_, "app.settings", "settings fields fell back to defaults",
                                makeField("fallback_count", parsed.fallbackFields.size()));
            }
            return;
        }
    }

    if (corrupted) {
        const std::string quarantine = joinPath(
            configDir_, "settings.corrupt." + std::to_string(clock_.nowEpochMs()) + ".json");
        (void)fs_.renameFile(primary, quarantine);

        bool restoredBackup = false;
        if (fs_.exists(backupPath())) {
            const auto bakRead = fs_.readFile(backupPath());
            if (bakRead.isOk()) {
                const auto parsedBak = Settings::fromJson(bakRead.value());
                if (!parsedBak.jsonMalformed) {
                    data_ = parsedBak.settings;
                    restoredBackup = true;
                }
            }
        }

        const std::string msgKey = restoredBackup ? "warning.settings.restored_backup"
                                                  : "warning.settings.restored_defaults";
        AURORA_LOG_WARN(logger_, "app.settings", "corrupt settings quarantined",
                        makeField("restored_backup", restoredBackup));
        if (onWarning_) {
            onWarning_(SettingsWarningEvent{
                .messageKey = msgKey,
                .detail = restoredBackup ? "Quarantined corrupt settings; restored .bak"
                                         : "Quarantined corrupt settings; restored defaults",
            });
        }
    }
}

Result<void> JsonSettingsStore::saveLocked() {
    const auto mkRes = fs_.ensureDirectory(configDir_);
    if (mkRes.isErr()) {
        return mkRes;
    }

    const std::string primary = settingsPath();
    if (fs_.exists(primary)) {
        const auto existing = fs_.readFile(primary);
        if (existing.isOk() && !Settings::fromJson(existing.value()).jsonMalformed) {
            (void)fs_.copyFile(primary, backupPath());
        }
    }

    const std::string serialized = Settings::toJson(data_);
    const auto writeRes = fs_.writeTempAndSync(tempPath(), serialized);
    if (writeRes.isErr()) {
        return writeRes;
    }

    return fs_.renameFile(tempPath(), primary);
}

Result<std::optional<SettingValue>> JsonSettingsStore::get(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (key == "playback.defaultVolume") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.playback.defaultVolume});
    }
    if (key == "playback.defaultSpeed") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.playback.defaultSpeed});
    }
    if (key == "playback.resumeThresholdMs") {
        return Result<std::optional<SettingValue>>::ok(
            SettingValue{data_.playback.resumeThresholdMs});
    }
    if (key == "ui.theme") {
        return Result<std::optional<SettingValue>>::ok(
            SettingValue{std::string(toString(data_.ui.theme))});
    }
    if (key == "ui.language") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.ui.language});
    }
    if (key == "ui.reducedMotion") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.ui.reducedMotion});
    }
    if (key == "privacy.recordHistory") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.privacy.recordHistory});
    }
    if (key == "privacy.requireNetworkConfirmation") {
        return Result<std::optional<SettingValue>>::ok(
            SettingValue{data_.privacy.requireNetworkConfirmation});
    }
    if (key == "library.enabled") {
        return Result<std::optional<SettingValue>>::ok(SettingValue{data_.library.enabled});
    }
    return Result<std::optional<SettingValue>>::ok(std::nullopt);
}

Result<void> JsonSettingsStore::set(std::string_view key, const SettingValue& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    const Settings::Data prev = data_;

    if (key == "playback.defaultVolume") {
        if (const auto* d = std::get_if<double>(&value)) {
            data_.playback.defaultVolume = *d;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "playback.defaultSpeed") {
        if (const auto* d = std::get_if<double>(&value)) {
            data_.playback.defaultSpeed = *d;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "playback.resumeThresholdMs") {
        if (const auto* i = std::get_if<std::int64_t>(&value)) {
            data_.playback.resumeThresholdMs = *i;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "ui.theme") {
        if (const auto* s = std::get_if<std::string>(&value)) {
            if (*s == "system") {
                data_.ui.theme = ThemeMode::System;
            } else if (*s == "light") {
                data_.ui.theme = ThemeMode::Light;
            } else if (*s == "dark") {
                data_.ui.theme = ThemeMode::Dark;
            } else {
                return Result<void>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.settings.value"));
            }
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "ui.language") {
        if (const auto* s = std::get_if<std::string>(&value); s && !s->empty()) {
            data_.ui.language = *s;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.value"));
        }
    } else if (key == "ui.reducedMotion") {
        if (const auto* b = std::get_if<bool>(&value)) {
            data_.ui.reducedMotion = *b;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "privacy.recordHistory") {
        if (const auto* b = std::get_if<bool>(&value)) {
            data_.privacy.recordHistory = *b;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "privacy.requireNetworkConfirmation") {
        if (const auto* b = std::get_if<bool>(&value)) {
            data_.privacy.requireNetworkConfirmation = *b;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else if (key == "library.enabled") {
        if (const auto* b = std::get_if<bool>(&value)) {
            data_.library.enabled = *b;
        } else {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.settings.type"));
        }
    } else {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationMissingKey, "error.settings.unknown_key"));
    }

    // Re-validate through Settings::fromJson to enforce clamping/invariants uniformly
    data_ = Settings::fromJson(Settings::toJson(data_)).settings;
    const auto saveRes = saveLocked();
    if (saveRes.isErr()) {
        data_ = prev;
    }
    return saveRes;
}

Result<void> JsonSettingsStore::remove(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    const Settings::Data def = Settings::defaults();
    if (key == "playback.defaultVolume") {
        data_.playback.defaultVolume = def.playback.defaultVolume;
    } else if (key == "playback.defaultSpeed") {
        data_.playback.defaultSpeed = def.playback.defaultSpeed;
    } else if (key == "playback.resumeThresholdMs") {
        data_.playback.resumeThresholdMs = def.playback.resumeThresholdMs;
    } else if (key == "ui.theme") {
        data_.ui.theme = def.ui.theme;
    } else if (key == "ui.language") {
        data_.ui.language = def.ui.language;
    } else if (key == "ui.reducedMotion") {
        data_.ui.reducedMotion = def.ui.reducedMotion;
    } else if (key == "privacy.recordHistory") {
        data_.privacy.recordHistory = def.privacy.recordHistory;
    } else if (key == "privacy.requireNetworkConfirmation") {
        data_.privacy.requireNetworkConfirmation = def.privacy.requireNetworkConfirmation;
    } else if (key == "library.enabled") {
        data_.library.enabled = def.library.enabled;
    } else {
        return Result<void>::ok();
    }
    return saveLocked();
}

bool JsonSettingsStore::contains(std::string_view key) const {
    return get(key).value().has_value();
}

Settings::Data JsonSettingsStore::data() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return data_;
}

Result<void> JsonSettingsStore::resetToDefaults() {
    std::lock_guard<std::mutex> lock(mutex_);
    data_ = Settings::defaults();
    return saveLocked();
}

void JsonSettingsStore::registerDeleteDataHook(DeleteDataHook hook) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (hook) {
        deleteHooks_.push_back(std::move(hook));
    }
}

Result<void> JsonSettingsStore::deleteAllAppData() {
    std::lock_guard<std::mutex> lock(mutex_);
    data_ = Settings::defaults();

    for (const auto& hook : deleteHooks_) {
        const auto res = hook();
        if (res.isErr()) {
            return res;
        }
    }

    if (fs_.exists(settingsPath())) {
        const auto r = fs_.removeFile(settingsPath());
        if (r.isErr()) {
            return r;
        }
    }
    if (fs_.exists(backupPath())) {
        (void)fs_.removeFile(backupPath());
    }
    if (fs_.exists(tempPath())) {
        (void)fs_.removeFile(tempPath());
    }
    return Result<void>::ok();
}

} // namespace aurora::app::storage
