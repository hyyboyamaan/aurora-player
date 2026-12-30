#pragma once

#include "aurora/app/ISettingsStore.hpp"
#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

/// Runtime UI state evaluated by ActionSpec::enabledPredicate.
struct ActionContext {
    bool hasMedia{false};
    bool seekSupported{true};
    bool speedSupported{true};
    bool isFullscreen{false};
    bool hasChapters{false};
};

struct ActionSpec {
    std::string id;
    std::string label;
    std::string category;
    std::vector<std::string> defaultSequences;
    std::function<bool(const ActionContext&)> enabledPredicate;
};

/// Single-source registry for keyboard-activatable actions, default shortcuts,
/// user overrides, conflict detection, and documentation generation.
class ActionRegistry {
  public:
    ActionRegistry();

    /// Returns all registered actions in deterministic display order.
    [[nodiscard]] const std::vector<ActionSpec>& actions() const noexcept {
        return actions_;
    }

    /// Finds an action by id, or nullptr if unknown.
    [[nodiscard]] const ActionSpec* findAction(std::string_view actionId) const noexcept;

    /// Returns the active key sequences for actionId (user override if set, else default).
    [[nodiscard]] std::vector<std::string> sequencesFor(std::string_view actionId) const;

    /// Returns the primary display shortcut string (e.g. "Space") for menus/tooltips.
    [[nodiscard]] std::string primaryShortcut(std::string_view actionId) const;

    /// Returns true if the action is enabled under the given ActionContext.
    [[nodiscard]] bool isActionEnabled(std::string_view actionId,
                                       const ActionContext& ctx) const noexcept;

    /// Normalizes a shortcut string (e.g. "ctrl+left" -> "Ctrl+Left", "escape" -> "Esc").
    /// Returns std::nullopt if the sequence is empty or invalid.
    [[nodiscard]] static std::optional<std::string> normalizeSequence(std::string_view raw);

    /// Looks up the action id bound to the normalized key sequence, if any.
    [[nodiscard]] std::optional<std::string> findActionForSequence(std::string_view sequence) const;

    /// Remaps an action to newSequences, blocking conflicts with any other action.
    /// When settingsStore is non-null, persists overrides under "ui.shortcuts.overrides".
    [[nodiscard]] domain::errors::Result<void>
    remapAction(std::string_view actionId, const std::vector<std::string>& newSequences,
                ISettingsStore* settingsStore = nullptr);

    /// Clears all user overrides and persists the reset if settingsStore is non-null.
    void resetToDefaults(ISettingsStore* settingsStore = nullptr);

    /// Loads persisted shortcut overrides from settingsStore (ignoring invalid/conflicting rows).
    void loadFromSettings(const ISettingsStore& settingsStore);

    /// Generates docs/user/SHORTCUTS.md content directly from the registry.
    [[nodiscard]] std::string generateShortcutsMarkdown() const;

    static constexpr std::string_view kSettingsKey = "ui.shortcuts.overrides";

  private:
    void persistOverrides(ISettingsStore* settingsStore) const;

    std::vector<ActionSpec> actions_;
    std::map<std::string, std::vector<std::string>, std::less<>> overrides_;
};

} // namespace aurora::app::playback
