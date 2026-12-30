#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/plugins/CapabilityBroker.hpp"
#include "aurora/plugins/PluginManifest.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::plugins {

struct ManagedPluginEntry final {
    PluginManifest manifest;
    bool enabled{false};
    bool faulted{false};
    std::string faultReason;
    std::vector<std::string> grantedCapabilities;
    std::unordered_map<std::string, std::string> pluginData;
};

class PluginManagerModel final {
  public:
    explicit PluginManagerModel(SemVer currentAppVersion = SemVer{0, 2, 0});

    [[nodiscard]] bool pluginsEnabled() const noexcept {
        return pluginsEnabled_;
    }
    void setPluginsEnabled(bool enabled);

    [[nodiscard]] domain::errors::Result<void>
    installPlugin(const PluginManifest& manifest,
                  const std::vector<std::string>& consentedCapabilities);

    [[nodiscard]] domain::errors::Result<void> enablePlugin(std::string_view pluginId);
    [[nodiscard]] domain::errors::Result<void> clearFaultAndEnable(std::string_view pluginId);
    [[nodiscard]] domain::errors::Result<void> disablePlugin(std::string_view pluginId);

    void markPluginFaulted(std::string_view pluginId, std::string reason);

    [[nodiscard]] domain::errors::Result<void> revokeCapability(std::string_view pluginId,
                                                                std::string_view capability);
    [[nodiscard]] domain::errors::Result<void> removePlugin(std::string_view pluginId);

    void setPluginData(std::string_view pluginId, std::string key, std::string value);

    [[nodiscard]] const ManagedPluginEntry* findPlugin(std::string_view pluginId) const;
    [[nodiscard]] const std::vector<ManagedPluginEntry>& plugins() const noexcept {
        return plugins_;
    }

    [[nodiscard]] std::string formatAttributionLabel(std::string_view pluginId,
                                                     std::string_view content) const;

    [[nodiscard]] static std::string describeCapabilityPlainLanguage(std::string_view capability);

    [[nodiscard]] CapabilityBroker& broker() noexcept {
        return broker_;
    }
    [[nodiscard]] const CapabilityBroker& broker() const noexcept {
        return broker_;
    }
    [[nodiscard]] const std::vector<CapabilityAuditEntry>& auditLog() const noexcept {
        return broker_.auditLog();
    }

  private:
    ManagedPluginEntry* findMutable(std::string_view pluginId);

    SemVer currentAppVersion_;
    bool pluginsEnabled_{false};
    std::vector<ManagedPluginEntry> plugins_;
    CapabilityBroker broker_;
};

} // namespace aurora::plugins
