#include "aurora/plugins/PluginManagerModel.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <utility>

namespace aurora::plugins {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

} // namespace

PluginManagerModel::PluginManagerModel(SemVer currentAppVersion)
    : currentAppVersion_(currentAppVersion) {
    broker_.setDenyAllMode(true);
}

void PluginManagerModel::setPluginsEnabled(bool enabled) {
    pluginsEnabled_ = enabled;
    broker_.setDenyAllMode(!enabled);
    if (!enabled) {
        for (auto& entry : plugins_) {
            entry.enabled = false;
        }
    }
}

Result<void>
PluginManagerModel::installPlugin(const PluginManifest& manifest,
                                  const std::vector<std::string>& consentedCapabilities) {
    auto validRes = validatePluginManifest(manifest, currentAppVersion_);
    if (validRes.isErr()) {
        return validRes;
    }

    std::vector<PluginManifest> existing;
    existing.reserve(plugins_.size());
    for (const auto& entry : plugins_) {
        existing.push_back(entry.manifest);
    }
    auto dupRes = checkDuplicatePluginId(existing, manifest);
    if (dupRes.isErr()) {
        return dupRes;
    }

    std::vector<std::string> granted;
    for (const auto& cap : consentedCapabilities) {
        const bool requested =
            std::find(manifest.requestedCapabilities.begin(), manifest.requestedCapabilities.end(),
                      cap) != manifest.requestedCapabilities.end();
        if (!requested || !isKnownCapability(cap)) {
            return Result<void>::err(
                makeError(ErrorCode::PlatformPermissionDenied, "error.plugin.consent_mismatch",
                          "Consented capability was not requested by manifest", false));
        }
        if (std::find(granted.begin(), granted.end(), cap) == granted.end()) {
            granted.push_back(cap);
            broker_.grantCapability(manifest.id, cap);
        }
    }

    ManagedPluginEntry entry;
    entry.manifest = manifest;
    entry.enabled = false;
    entry.faulted = false;
    entry.grantedCapabilities = std::move(granted);
    plugins_.push_back(std::move(entry));
    return Result<void>::ok();
}

Result<void> PluginManagerModel::enablePlugin(std::string_view pluginId) {
    if (!pluginsEnabled_) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.master_disabled",
                                           "Plugins master switch is disabled", false));
    }
    auto* entry = findMutable(pluginId);
    if (entry == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.not_found", "Plugin not found", false));
    }
    if (entry->faulted) {
        return Result<void>::err(
            makeError(ErrorCode::InternalInvalidState, "error.plugin.faulted",
                      "Faulted plugin requires explicit fault reset before re-enable", false));
    }
    entry->enabled = true;
    return Result<void>::ok();
}

Result<void> PluginManagerModel::clearFaultAndEnable(std::string_view pluginId) {
    if (!pluginsEnabled_) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.master_disabled",
                                           "Plugins master switch is disabled", false));
    }
    auto* entry = findMutable(pluginId);
    if (entry == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.not_found", "Plugin not found", false));
    }
    entry->faulted = false;
    entry->faultReason.clear();
    entry->enabled = true;
    return Result<void>::ok();
}

Result<void> PluginManagerModel::disablePlugin(std::string_view pluginId) {
    auto* entry = findMutable(pluginId);
    if (entry == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.not_found", "Plugin not found", false));
    }
    entry->enabled = false;
    return Result<void>::ok();
}

void PluginManagerModel::markPluginFaulted(std::string_view pluginId, std::string reason) {
    if (auto* entry = findMutable(pluginId); entry != nullptr) {
        entry->faulted = true;
        entry->enabled = false;
        entry->faultReason = std::move(reason);
    }
}

Result<void> PluginManagerModel::revokeCapability(std::string_view pluginId,
                                                  std::string_view capability) {
    auto* entry = findMutable(pluginId);
    if (entry == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.not_found", "Plugin not found", false));
    }
    broker_.revokeCapability(pluginId, capability);
    std::erase(entry->grantedCapabilities, capability);
    return Result<void>::ok();
}

Result<void> PluginManagerModel::removePlugin(std::string_view pluginId) {
    const auto it =
        std::find_if(plugins_.begin(), plugins_.end(),
                     [&](const ManagedPluginEntry& e) { return e.manifest.id == pluginId; });
    if (it == plugins_.end()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.not_found", "Plugin not found", false));
    }
    broker_.revokeAll(pluginId);
    it->pluginData.clear();
    plugins_.erase(it);
    return Result<void>::ok();
}

void PluginManagerModel::setPluginData(std::string_view pluginId, std::string key,
                                       std::string value) {
    if (auto* entry = findMutable(pluginId); entry != nullptr) {
        entry->pluginData.insert_or_assign(std::move(key), std::move(value));
    }
}

const ManagedPluginEntry* PluginManagerModel::findPlugin(std::string_view pluginId) const {
    const auto it =
        std::find_if(plugins_.begin(), plugins_.end(),
                     [&](const ManagedPluginEntry& e) { return e.manifest.id == pluginId; });
    return it == plugins_.end() ? nullptr : &(*it);
}

ManagedPluginEntry* PluginManagerModel::findMutable(std::string_view pluginId) {
    const auto it =
        std::find_if(plugins_.begin(), plugins_.end(),
                     [&](const ManagedPluginEntry& e) { return e.manifest.id == pluginId; });
    return it == plugins_.end() ? nullptr : &(*it);
}

std::string PluginManagerModel::formatAttributionLabel(std::string_view pluginId,
                                                       std::string_view content) const {
    const auto* entry = findPlugin(pluginId);
    const std::string name = entry != nullptr ? entry->manifest.name : std::string(pluginId);
    return "Plugin: " + name + " | " + std::string(content);
}

std::string PluginManagerModel::describeCapabilityPlainLanguage(std::string_view capability) {
    if (capability == "playback.read_state") {
        return "Read current playback state (playing, paused, position)";
    }
    if (capability == "playback.read_metadata") {
        return "Read title and artist metadata of the active media item";
    }
    if (capability == "ui.now_playing_badge") {
        return "Display an attributed status badge in the player UI";
    }
    if (capability == "network.allowlisted_http") {
        return "Send HTTPS requests only to explicitly approved servers";
    }
    if (capability == "storage.plugin_kv") {
        return "Store small plugin settings in an isolated private container";
    }
    return "Unknown capability";
}

} // namespace aurora::plugins
