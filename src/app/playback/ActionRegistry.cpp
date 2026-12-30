#include "aurora/app/playback/ActionRegistry.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>
#include <variant>

namespace aurora::app::playback {

using namespace aurora::domain::errors;

namespace {

std::string trimAscii(std::string_view s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return std::string(s.substr(start, end - start));
}

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::optional<std::string> normalizeKeyToken(std::string_view token) {
    const std::string lower = toLowerAscii(trimAscii(token));
    if (lower.empty()) {
        return std::nullopt;
    }
    if (lower == "space" || lower == " ") {
        return std::string("Space");
    }
    if (lower == "left") {
        return std::string("Left");
    }
    if (lower == "right") {
        return std::string("Right");
    }
    if (lower == "up") {
        return std::string("Up");
    }
    if (lower == "down") {
        return std::string("Down");
    }
    if (lower == "esc" || lower == "escape") {
        return std::string("Esc");
    }
    if (lower == "return" || lower == "enter") {
        return std::string("Return");
    }
    if (lower == "[" || lower == "bracketleft") {
        return std::string("[");
    }
    if (lower == "]" || lower == "bracketright") {
        return std::string("]");
    }
    if (lower == "pgup" || lower == "pageup") {
        return std::string("PgUp");
    }
    if (lower == "pgdown" || lower == "pagedown" || lower == "pgdn") {
        return std::string("PgDown");
    }
    if (lower == "," || lower == "comma") {
        return std::string(",");
    }
    if (lower == "." || lower == "period") {
        return std::string(".");
    }
    if (lower.size() == 1 && std::isalnum(static_cast<unsigned char>(lower[0]))) {
        return std::string(1,
                           static_cast<char>(std::toupper(static_cast<unsigned char>(lower[0]))));
    }
    if (lower.size() >= 2 && lower[0] == 'f') {
        bool allDigits = true;
        for (std::size_t i = 1; i < lower.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(lower[i]))) {
                allDigits = false;
                break;
            }
        }
        if (allDigits) {
            return std::string("F") + lower.substr(1);
        }
    }
    return std::nullopt;
}

std::string escapeJson(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (const char c : s) {
        if (c == '\\' || c == '"') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return out;
}

std::string serializeOverridesJson(
    const std::map<std::string, std::vector<std::string>, std::less<>>& overrides) {
    std::ostringstream oss;
    oss << "{";
    bool firstAction = true;
    for (const auto& [actionId, seqs] : overrides) {
        if (!firstAction) {
            oss << ",";
        }
        firstAction = false;
        oss << "\"" << escapeJson(actionId) << "\":[";
        for (std::size_t i = 0; i < seqs.size(); ++i) {
            if (i > 0) {
                oss << ",";
            }
            oss << "\"" << escapeJson(seqs[i]) << "\"";
        }
        oss << "]";
    }
    oss << "}";
    return oss.str();
}

std::map<std::string, std::vector<std::string>, std::less<>>
parseOverridesJson(std::string_view json) {
    std::map<std::string, std::vector<std::string>, std::less<>> out;
    std::size_t pos = 0;
    auto skipWs = [&]() {
        while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
            ++pos;
        }
    };
    auto parseString = [&]() -> std::optional<std::string> {
        skipWs();
        if (pos >= json.size() || json[pos] != '"') {
            return std::nullopt;
        }
        ++pos;
        std::string s;
        while (pos < json.size()) {
            const char c = json[pos++];
            if (c == '"') {
                return s;
            }
            if (c == '\\' && pos < json.size()) {
                s.push_back(json[pos++]);
            } else {
                s.push_back(c);
            }
        }
        return std::nullopt;
    };

    skipWs();
    if (pos >= json.size() || json[pos] != '{') {
        return out;
    }
    ++pos;
    while (pos < json.size()) {
        skipWs();
        if (pos < json.size() && json[pos] == '}') {
            break;
        }
        auto key = parseString();
        if (!key.has_value()) {
            break;
        }
        skipWs();
        if (pos >= json.size() || json[pos] != ':') {
            break;
        }
        ++pos;
        skipWs();
        if (pos >= json.size() || json[pos] != '[') {
            break;
        }
        ++pos;
        std::vector<std::string> seqs;
        while (pos < json.size()) {
            skipWs();
            if (pos < json.size() && json[pos] == ']') {
                ++pos;
                break;
            }
            auto val = parseString();
            if (!val.has_value()) {
                break;
            }
            seqs.push_back(std::move(*val));
            skipWs();
            if (pos < json.size() && json[pos] == ',') {
                ++pos;
            }
        }
        out.insert_or_assign(std::move(*key), std::move(seqs));
        skipWs();
        if (pos < json.size() && json[pos] == ',') {
            ++pos;
        }
    }
    return out;
}

} // namespace

ActionRegistry::ActionRegistry() {
    auto always = [](const ActionContext&) { return true; };
    auto needsMedia = [](const ActionContext& ctx) { return ctx.hasMedia; };
    auto needsSeek = [](const ActionContext& ctx) { return ctx.hasMedia && ctx.seekSupported; };
    auto needsSpeed = [](const ActionContext& ctx) { return ctx.speedSupported; };
    auto needsFullscreen = [](const ActionContext& ctx) { return ctx.isFullscreen; };
    auto needsChapters = [](const ActionContext& ctx) { return ctx.hasMedia && ctx.hasChapters; };

    actions_ = {
        {"playback.play_pause", "Play / Pause", "Playback", {"Space"}, needsMedia},
        {"playback.seek_back", "Seek Backward", "Playback", {"Left"}, needsSeek},
        {"playback.seek_forward", "Seek Forward", "Playback", {"Right"}, needsSeek},
        {"playback.seek_back_short",
         "Seek Backward (Short)",
         "Playback",
         {"Shift+Left"},
         needsSeek},
        {"playback.seek_forward_short",
         "Seek Forward (Short)",
         "Playback",
         {"Shift+Right"},
         needsSeek},
        {"playback.seek_back_long", "Seek Backward (Long)", "Playback", {"Ctrl+Left"}, needsSeek},
        {"playback.seek_forward_long",
         "Seek Forward (Long)",
         "Playback",
         {"Ctrl+Right"},
         needsSeek},
        {"playback.speed_down", "Decrease Speed", "Playback", {"["}, needsSpeed},
        {"playback.speed_up", "Increase Speed", "Playback", {"]"}, needsSpeed},
        {"playback.frame_step_back", "Frame Step Backward", "Playback", {","}, needsMedia},
        {"playback.frame_step_forward", "Frame Step Forward", "Playback", {"."}, needsMedia},
        {"playback.ab_loop_cycle", "Cycle A-B Repeat", "Playback", {"L"}, needsSeek},
        {"queue.previous", "Previous Item", "Navigation", {"P"}, needsMedia},
        {"queue.next", "Next Item", "Navigation", {"N"}, needsMedia},
        {"playback.chapter_previous", "Previous Chapter", "Navigation", {"PgUp"}, needsChapters},
        {"playback.chapter_next", "Next Chapter", "Navigation", {"PgDown"}, needsChapters},
        {"audio.volume_up", "Volume Up", "Audio", {"Up"}, always},
        {"audio.volume_down", "Volume Down", "Audio", {"Down"}, always},
        {"audio.mute", "Mute / Unmute", "Audio", {"M"}, always},
        {"tracks.cycle_subtitle", "Cycle Subtitle Track", "Tracks & Subtitles", {"S"}, needsMedia},
        {"tracks.cycle_audio", "Cycle Audio Track", "Tracks & Subtitles", {"A"}, needsMedia},
        {"subtitles.delay_minus",
         "Subtitle Delay -100 ms",
         "Tracks & Subtitles",
         {"Z"},
         needsMedia},
        {"subtitles.delay_plus", "Subtitle Delay +100 ms", "Tracks & Subtitles", {"X"}, needsMedia},
        {"view.fullscreen", "Toggle Fullscreen", "View", {"F"}, always},
        {"view.exit_fullscreen", "Exit Fullscreen", "View", {"Esc"}, needsFullscreen},
        {"view.toggle_stats", "Toggle Playback Stats", "View", {"I"}, always},
    };
}

const ActionSpec* ActionRegistry::findAction(std::string_view actionId) const noexcept {
    for (const auto& a : actions_) {
        if (a.id == actionId) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<std::string> ActionRegistry::sequencesFor(std::string_view actionId) const {
    if (const auto it = overrides_.find(actionId); it != overrides_.end()) {
        return it->second;
    }
    if (const auto* spec = findAction(actionId)) {
        return spec->defaultSequences;
    }
    return {};
}

std::string ActionRegistry::primaryShortcut(std::string_view actionId) const {
    const auto seqs = sequencesFor(actionId);
    return seqs.empty() ? std::string{} : seqs.front();
}

bool ActionRegistry::isActionEnabled(std::string_view actionId,
                                     const ActionContext& ctx) const noexcept {
    const auto* spec = findAction(actionId);
    if (!spec) {
        return false;
    }
    return spec->enabledPredicate ? spec->enabledPredicate(ctx) : true;
}

std::optional<std::string> ActionRegistry::normalizeSequence(std::string_view raw) {
    const std::string trimmed = trimAscii(raw);
    if (trimmed.empty()) {
        return std::nullopt;
    }

    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    std::string keyPart;

    std::size_t start = 0;
    while (start <= trimmed.size()) {
        const std::size_t plus = trimmed.find('+', start);
        const std::string_view part = (plus == std::string_view::npos)
                                          ? std::string_view(trimmed).substr(start)
                                          : std::string_view(trimmed).substr(start, plus - start);
        const std::string lower = toLowerAscii(trimAscii(part));
        if (plus != std::string_view::npos) {
            if (lower == "ctrl" || lower == "control") {
                ctrl = true;
            } else if (lower == "shift") {
                shift = true;
            } else if (lower == "alt") {
                alt = true;
            } else {
                return std::nullopt;
            }
            start = plus + 1;
        } else {
            auto norm = normalizeKeyToken(part);
            if (!norm.has_value()) {
                return std::nullopt;
            }
            keyPart = *norm;
            break;
        }
    }

    if (keyPart.empty()) {
        return std::nullopt;
    }

    std::string out;
    if (ctrl) {
        out += "Ctrl+";
    }
    if (shift) {
        out += "Shift+";
    }
    if (alt) {
        out += "Alt+";
    }
    out += keyPart;
    return out;
}

std::optional<std::string> ActionRegistry::findActionForSequence(std::string_view sequence) const {
    const auto norm = normalizeSequence(sequence);
    if (!norm.has_value()) {
        return std::nullopt;
    }
    for (const auto& action : actions_) {
        const auto seqs = sequencesFor(action.id);
        for (const auto& s : seqs) {
            if (s == *norm) {
                return action.id;
            }
        }
    }
    return std::nullopt;
}

Result<void> ActionRegistry::remapAction(std::string_view actionId,
                                         const std::vector<std::string>& newSequences,
                                         ISettingsStore* settingsStore) {
    const auto* target = findAction(actionId);
    if (!target) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.shortcuts.unknown_action",
                                           "Unknown shortcut action"));
    }
    if (newSequences.empty()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid, "error.shortcuts.empty",
                                           "Shortcut cannot be empty"));
    }

    std::vector<std::string> normalized;
    normalized.reserve(newSequences.size());
    for (const auto& raw : newSequences) {
        auto norm = normalizeSequence(raw);
        if (!norm.has_value()) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.shortcuts.invalid_key",
                                               "Invalid key sequence"));
        }
        for (const auto& other : actions_) {
            if (other.id == actionId) {
                continue;
            }
            const auto otherSeqs = sequencesFor(other.id);
            if (std::find(otherSeqs.begin(), otherSeqs.end(), *norm) != otherSeqs.end()) {
                return Result<void>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.shortcuts.conflict",
                              "Shortcut '" + *norm + "' conflicts with '" + other.label + "'"));
            }
        }
        if (std::find(normalized.begin(), normalized.end(), *norm) == normalized.end()) {
            normalized.push_back(std::move(*norm));
        }
    }

    if (normalized == target->defaultSequences) {
        overrides_.erase(std::string(actionId));
    } else {
        overrides_.insert_or_assign(std::string(actionId), std::move(normalized));
    }
    persistOverrides(settingsStore);
    return Result<void>::ok();
}

void ActionRegistry::resetToDefaults(ISettingsStore* settingsStore) {
    overrides_.clear();
    persistOverrides(settingsStore);
}

void ActionRegistry::loadFromSettings(const ISettingsStore& settingsStore) {
    overrides_.clear();
    const auto res = settingsStore.get(kSettingsKey);
    if (res.isErr() || !res.value().has_value()) {
        return;
    }
    const auto* rawJson = std::get_if<std::string>(&*res.value());
    if (!rawJson || rawJson->empty()) {
        return;
    }
    const auto parsed = parseOverridesJson(*rawJson);
    for (const auto& [actionId, seqs] : parsed) {
        (void)remapAction(actionId, seqs, nullptr);
    }
}

void ActionRegistry::persistOverrides(ISettingsStore* settingsStore) const {
    if (settingsStore == nullptr) {
        return;
    }
    if (overrides_.empty()) {
        (void)settingsStore->set(kSettingsKey, std::string("{}"));
    } else {
        (void)settingsStore->set(kSettingsKey, serializeOverridesJson(overrides_));
    }
}

std::string ActionRegistry::generateShortcutsMarkdown() const {
    std::ostringstream oss;
    oss << "# Keyboard Shortcuts\n\n";
    oss << "_Generated from `aurora::app::playback::ActionRegistry`. Do not edit by hand._\n\n";
    oss << "| Category | Action | Action ID | Default Shortcut |\n";
    oss << "| --- | --- | --- | --- |\n";
    for (const auto& action : actions_) {
        oss << "| " << action.category << " | " << action.label << " | `" << action.id << "` | `";
        for (std::size_t i = 0; i < action.defaultSequences.size(); ++i) {
            if (i > 0) {
                oss << ", ";
            }
            oss << action.defaultSequences[i];
        }
        oss << "` |\n";
    }
    return oss.str();
}

} // namespace aurora::app::playback
