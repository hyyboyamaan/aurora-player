#pragma once

#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/domain/settings/Settings.hpp"

#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::storage {

struct SettingsWarningEvent {
    std::string messageKey;
    std::string detail;
};

/// Resolves the platform-appropriate configuration directory using IPlatformInfo.
[[nodiscard]] std::string
resolveSettingsConfigDirectory(const IPlatformInfo& platformInfo,
                               std::function<std::string(std::string_view)> envLookup = {},
                               std::string_view appDirName = "AuroraPlayer");

/// Crash-safe, atomic JSON settings store (write temp -> fsync -> rename) with .bak
/// backup and timestamped corruption quarantine.
class JsonSettingsStore final : public ISettingsStore {
  public:
    using WarningCallback = std::function<void(const SettingsWarningEvent&)>;
    using DeleteDataHook = std::function<domain::errors::Result<void>()>;

    JsonSettingsStore(std::string configDir, IFileSystem& fs, IClock& clock,
                      domain::logging::ILogger& logger, WarningCallback onWarning = {});

    [[nodiscard]] domain::errors::Result<std::optional<SettingValue>>
    get(std::string_view key) const override;
    domain::errors::Result<void> set(std::string_view key, const SettingValue& value) override;
    domain::errors::Result<void> remove(std::string_view key) override;
    [[nodiscard]] bool contains(std::string_view key) const override;

    [[nodiscard]] domain::settings::Settings::Data data() const;
    domain::errors::Result<void> resetToDefaults();

    void registerDeleteDataHook(DeleteDataHook hook);
    domain::errors::Result<void> deleteAllAppData();

  private:
    void loadOrRecover();
    domain::errors::Result<void> saveLocked();
    [[nodiscard]] std::string settingsPath() const;
    [[nodiscard]] std::string backupPath() const;
    [[nodiscard]] std::string tempPath() const;

    std::string configDir_;
    IFileSystem& fs_;
    IClock& clock_;
    domain::logging::ILogger& logger_;
    WarningCallback onWarning_;

    mutable std::mutex mutex_{};
    domain::settings::Settings::Data data_{};
    std::vector<DeleteDataHook> deleteHooks_{};
};

} // namespace aurora::app::storage
