#pragma once

#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace aurora::ui::bridge {

/// QML bridge over aurora::app::playback::ActionRegistry for shortcut dispatch,
/// conflict-checked remapping, text-input suppression, and single-source tooltips.
class ShortcutController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString lastConflictMessage READ lastConflictMessage NOTIFY shortcutsChanged)
    Q_PROPERTY(QVariantList shortcutItems READ shortcutItems NOTIFY shortcutsChanged)

  public:
    explicit ShortcutController(PlaybackViewModel* viewModel = nullptr,
                                aurora::app::ISettingsStore* settingsStore = nullptr,
                                QObject* parent = nullptr);

    void setViewModel(PlaybackViewModel* viewModel) noexcept;
    void setSettingsStore(aurora::app::ISettingsStore* settingsStore);

    [[nodiscard]] const aurora::app::playback::ActionRegistry& registry() const noexcept {
        return registry_;
    }

    [[nodiscard]] QString lastConflictMessage() const noexcept {
        return lastConflictMessage_;
    }

    [[nodiscard]] QVariantList shortcutItems() const;

    /// Converts a Qt::Key + Qt::KeyboardModifiers pair into a normalized shortcut string
    /// using key codes so non-US keyboard layouts remain consistent.
    [[nodiscard]] static QString sequenceFromQtKey(int qtKey, int qtModifiers);

    /// Dispatches a keyboard shortcut for (qtKey, qtModifiers).
    /// Returns false when suppressed (text input focused, Space on focused button, disabled
    /// predicate, or unbound key).
    Q_INVOKABLE bool dispatchKeyEvent(int qtKey, int qtModifiers, bool textInputHasFocus,
                                      bool focusedControlIsButton = false);

    /// Returns the active shortcut string for actionId (e.g. "Space").
    [[nodiscard]] Q_INVOKABLE QString shortcutFor(const QString& actionId) const;

    /// Formats a tooltip or menu label with its active shortcut from the registry.
    [[nodiscard]] Q_INVOKABLE QString tooltipWithShortcut(const QString& actionId,
                                                          const QString& baseText) const;

    /// Attempts to remap actionId to newSequence; blocks conflicts and sets lastConflictMessage.
    Q_INVOKABLE bool remapShortcut(const QString& actionId, const QString& newSequence);

    /// Captures a Qt key + modifiers pair and remaps actionId.
    Q_INVOKABLE bool remapFromQtKey(const QString& actionId, int qtKey, int qtModifiers);

    /// Resets a single action to its default shortcut sequence(s).
    Q_INVOKABLE bool resetShortcut(const QString& actionId);

    /// Clears lastConflictMessage without changing bindings.
    Q_INVOKABLE void clearConflictMessage();

    /// Resets all shortcuts to registry defaults and persists if a settings store is attached.
    Q_INVOKABLE void resetToDefaults();

  signals:
    void shortcutsChanged();

  private:
    bool executeAction(const std::string& actionId);

    PlaybackViewModel* viewModel_{nullptr};
    aurora::app::ISettingsStore* settingsStore_{nullptr};
    aurora::app::playback::ActionRegistry registry_{};
    QString lastConflictMessage_{};
};

} // namespace aurora::ui::bridge
