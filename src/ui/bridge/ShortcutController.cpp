#include "aurora/ui/bridge/ShortcutController.hpp"

#include <Qt>
#include <algorithm>

namespace aurora::ui::bridge {

using namespace aurora::app::playback;

namespace {

constexpr double kVolumeStep = 0.05;
constexpr double kSpeedStep = 0.25;
constexpr qint64 kShortSeekMs = 5000;
constexpr qint64 kLongSeekMs = 30000;
constexpr qint64 kSubDelayStepMs = 100;

QString qtKeyName(int qtKey) {
    switch (qtKey) {
    case Qt::Key_Space:
        return QStringLiteral("Space");
    case Qt::Key_Left:
        return QStringLiteral("Left");
    case Qt::Key_Right:
        return QStringLiteral("Right");
    case Qt::Key_Up:
        return QStringLiteral("Up");
    case Qt::Key_Down:
        return QStringLiteral("Down");
    case Qt::Key_Escape:
        return QStringLiteral("Esc");
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return QStringLiteral("Return");
    case Qt::Key_BracketLeft:
        return QStringLiteral("[");
    case Qt::Key_BracketRight:
        return QStringLiteral("]");
    default:
        break;
    }

    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) {
        const char ch = static_cast<char>('A' + (qtKey - Qt::Key_A));
        return QString(QChar::fromLatin1(ch));
    }
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) {
        const char ch = static_cast<char>('0' + (qtKey - Qt::Key_0));
        return QString(QChar::fromLatin1(ch));
    }
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F12) {
        return QStringLiteral("F%1").arg(1 + (qtKey - Qt::Key_F1));
    }
    return {};
}

} // namespace

ShortcutController::ShortcutController(PlaybackViewModel* viewModel,
                                       aurora::app::ISettingsStore* settingsStore, QObject* parent)
    : QObject(parent), viewModel_(viewModel), settingsStore_(settingsStore) {
    if (settingsStore_ != nullptr) {
        registry_.loadFromSettings(*settingsStore_);
    }
}

void ShortcutController::setViewModel(PlaybackViewModel* viewModel) noexcept {
    viewModel_ = viewModel;
}

void ShortcutController::setSettingsStore(aurora::app::ISettingsStore* settingsStore) {
    settingsStore_ = settingsStore;
    if (settingsStore_ != nullptr) {
        registry_.loadFromSettings(*settingsStore_);
        emit shortcutsChanged();
    }
}

QString ShortcutController::sequenceFromQtKey(int qtKey, int qtModifiers) {
    const QString keyName = qtKeyName(qtKey);
    if (keyName.isEmpty()) {
        return {};
    }

    const auto mods = Qt::KeyboardModifiers::fromInt(static_cast<unsigned int>(qtModifiers));
    QStringList parts;
    if (mods.testFlag(Qt::ControlModifier)) {
        parts.push_back(QStringLiteral("Ctrl"));
    }
    if (mods.testFlag(Qt::ShiftModifier)) {
        parts.push_back(QStringLiteral("Shift"));
    }
    if (mods.testFlag(Qt::AltModifier)) {
        parts.push_back(QStringLiteral("Alt"));
    }
    parts.push_back(keyName);
    return parts.join(QLatin1Char('+'));
}

bool ShortcutController::dispatchKeyEvent(int qtKey, int qtModifiers, bool textInputHasFocus,
                                          bool focusedControlIsButton) {
    if (textInputHasFocus || viewModel_ == nullptr) {
        return false;
    }

    // Prevent Space from double-triggering when a button/toggle/menu item has focus.
    if (qtKey == Qt::Key_Space && focusedControlIsButton) {
        return false;
    }

    const QString seq = sequenceFromQtKey(qtKey, qtModifiers);
    if (seq.isEmpty()) {
        return false;
    }

    const auto actionId = registry_.findActionForSequence(seq.toUtf8().toStdString());
    if (!actionId.has_value()) {
        return false;
    }

    const ActionContext ctx{
        .hasMedia = viewModel_->playbackState() != QStringLiteral("Idle"),
        .seekSupported = viewModel_->seekSupported(),
        .speedSupported = viewModel_->speedSupported(),
        .isFullscreen = viewModel_->fullscreen(),
    };
    if (!registry_.isActionEnabled(*actionId, ctx)) {
        return false;
    }

    return executeAction(*actionId);
}

bool ShortcutController::executeAction(const std::string& actionId) {
    if (viewModel_ == nullptr) {
        return false;
    }

    if (actionId == "playback.play_pause") {
        viewModel_->togglePlayPause();
        return true;
    }
    if (actionId == "playback.seek_back") {
        viewModel_->skipBackward();
        return true;
    }
    if (actionId == "playback.seek_forward") {
        viewModel_->skipForward();
        return true;
    }
    if (actionId == "playback.ab_loop_cycle") {
        viewModel_->cycleAbLoop();
        return true;
    }
    if (actionId == "playback.seek_back_short") {
        viewModel_->seekRelativeMs(-kShortSeekMs);
        return true;
    }
    if (actionId == "playback.seek_forward_short") {
        viewModel_->seekRelativeMs(kShortSeekMs);
        return true;
    }
    if (actionId == "playback.seek_back_long") {
        viewModel_->seekRelativeMs(-kLongSeekMs);
        return true;
    }
    if (actionId == "playback.seek_forward_long") {
        viewModel_->seekRelativeMs(kLongSeekMs);
        return true;
    }
    if (actionId == "audio.volume_up") {
        viewModel_->setVolume(std::clamp(viewModel_->volume() + kVolumeStep, 0.0, 1.5));
        return true;
    }
    if (actionId == "audio.volume_down") {
        viewModel_->setVolume(std::clamp(viewModel_->volume() - kVolumeStep, 0.0, 1.5));
        return true;
    }
    if (actionId == "audio.mute") {
        viewModel_->setMuted(!viewModel_->muted());
        return true;
    }
    if (actionId == "view.fullscreen") {
        viewModel_->setFullscreen(!viewModel_->fullscreen());
        return true;
    }
    if (actionId == "view.exit_fullscreen") {
        viewModel_->setFullscreen(false);
        return true;
    }
    if (actionId == "playback.speed_down") {
        return viewModel_->setCustomSpeed(std::clamp(viewModel_->speed() - kSpeedStep, 0.25, 4.0));
    }
    if (actionId == "playback.speed_up") {
        return viewModel_->setCustomSpeed(std::clamp(viewModel_->speed() + kSpeedStep, 0.25, 4.0));
    }
    if (actionId == "queue.next") {
        viewModel_->next();
        return true;
    }
    if (actionId == "queue.previous") {
        viewModel_->previous();
        return true;
    }
    if (actionId == "tracks.cycle_subtitle") {
        viewModel_->cycleSubtitleTrack();
        return true;
    }
    if (actionId == "tracks.cycle_audio") {
        viewModel_->cycleAudioTrack();
        return true;
    }
    if (actionId == "subtitles.delay_minus") {
        viewModel_->adjustSubDelayMs(-kSubDelayStepMs);
        return true;
    }
    if (actionId == "subtitles.delay_plus") {
        viewModel_->adjustSubDelayMs(kSubDelayStepMs);
        return true;
    }
    return false;
}

QString ShortcutController::shortcutFor(const QString& actionId) const {
    const std::string seq = registry_.primaryShortcut(actionId.toUtf8().toStdString());
    return QString::fromUtf8(seq.data(), static_cast<qsizetype>(seq.size()));
}

QString ShortcutController::tooltipWithShortcut(const QString& actionId,
                                                const QString& baseText) const {
    const QString sc = shortcutFor(actionId);
    if (sc.isEmpty()) {
        return baseText;
    }
    return QStringLiteral("%1 (%2)").arg(baseText, sc);
}

bool ShortcutController::remapShortcut(const QString& actionId, const QString& newSequence) {
    const auto res = registry_.remapAction(actionId.toUtf8().toStdString(),
                                           {newSequence.toUtf8().toStdString()}, settingsStore_);
    if (res.isErr()) {
        const auto& detail = res.error().diagnosticDetail;
        lastConflictMessage_ =
            QString::fromUtf8(detail.data(), static_cast<qsizetype>(detail.size()));
        emit shortcutsChanged();
        return false;
    }
    lastConflictMessage_.clear();
    emit shortcutsChanged();
    return true;
}

QVariantList ShortcutController::shortcutItems() const {
    QVariantList list;
    for (const auto& spec : registry_.actions()) {
        const auto active = registry_.sequencesFor(spec.id);
        QString activeStr;
        for (std::size_t i = 0; i < active.size(); ++i) {
            if (i > 0) {
                activeStr += QStringLiteral(", ");
            }
            activeStr +=
                QString::fromUtf8(active[i].data(), static_cast<qsizetype>(active[i].size()));
        }
        QString defaultStr;
        for (std::size_t i = 0; i < spec.defaultSequences.size(); ++i) {
            if (i > 0) {
                defaultStr += QStringLiteral(", ");
            }
            defaultStr +=
                QString::fromUtf8(spec.defaultSequences[i].data(),
                                  static_cast<qsizetype>(spec.defaultSequences[i].size()));
        }
        QVariantMap row;
        row.insert(QStringLiteral("id"),
                   QString::fromUtf8(spec.id.data(), static_cast<qsizetype>(spec.id.size())));
        row.insert(QStringLiteral("label"),
                   QString::fromUtf8(spec.label.data(), static_cast<qsizetype>(spec.label.size())));
        row.insert(
            QStringLiteral("category"),
            QString::fromUtf8(spec.category.data(), static_cast<qsizetype>(spec.category.size())));
        row.insert(QStringLiteral("keys"), activeStr);
        row.insert(QStringLiteral("defaultKeys"), defaultStr);
        row.insert(QStringLiteral("isModified"), active != spec.defaultSequences);
        list.push_back(row);
    }
    return list;
}

bool ShortcutController::remapFromQtKey(const QString& actionId, int qtKey, int qtModifiers) {
    const QString seq = sequenceFromQtKey(qtKey, qtModifiers);
    if (seq.isEmpty()) {
        return false;
    }
    return remapShortcut(actionId, seq);
}

bool ShortcutController::resetShortcut(const QString& actionId) {
    const auto* spec = registry_.findAction(actionId.toUtf8().toStdString());
    if (spec == nullptr) {
        return false;
    }
    const auto res = registry_.remapAction(spec->id, spec->defaultSequences, settingsStore_);
    if (res.isErr()) {
        const auto& detail = res.error().diagnosticDetail;
        lastConflictMessage_ =
            QString::fromUtf8(detail.data(), static_cast<qsizetype>(detail.size()));
        emit shortcutsChanged();
        return false;
    }
    lastConflictMessage_.clear();
    emit shortcutsChanged();
    return true;
}

void ShortcutController::clearConflictMessage() {
    if (!lastConflictMessage_.isEmpty()) {
        lastConflictMessage_.clear();
        emit shortcutsChanged();
    }
}

void ShortcutController::resetToDefaults() {
    registry_.resetToDefaults(settingsStore_);
    lastConflictMessage_.clear();
    emit shortcutsChanged();
}

} // namespace aurora::ui::bridge
