#include "aurora/app/playback/RemoteInputMapper.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <sstream>

namespace aurora::app::playback {

using namespace aurora::domain::errors;

namespace {

std::string_view deviceKindName(InputDeviceKind k) noexcept {
    switch (k) {
    case InputDeviceKind::MediaKey:
        return "Media Key";
    case InputDeviceKind::HidConsumer:
        return "HID Consumer";
    case InputDeviceKind::Gamepad:
        return "Gamepad";
    case InputDeviceKind::IrRemote:
        return "IR Remote";
    }
    return "Unknown";
}

} // namespace

RemoteInputMapper::RemoteInputMapper() {
    defaultBindings_ = {
        {InputDeviceKind::MediaKey, "MediaPlayPause", "playback.play_pause"},
        {InputDeviceKind::MediaKey, "MediaNext", "queue.next"},
        {InputDeviceKind::MediaKey, "MediaPrevious", "queue.previous"},
        {InputDeviceKind::MediaKey, "VolumeUp", "audio.volume_up"},
        {InputDeviceKind::MediaKey, "VolumeDown", "audio.volume_down"},
        {InputDeviceKind::MediaKey, "VolumeMute", "audio.mute"},
        {InputDeviceKind::HidConsumer, "ChannelUp", "playback.chapter_next"},
        {InputDeviceKind::HidConsumer, "ChannelDown", "playback.chapter_previous"},
        {InputDeviceKind::IrRemote, "Subtitle", "tracks.cycle_subtitle"},
        {InputDeviceKind::IrRemote, "Audio", "tracks.cycle_audio"},
        {InputDeviceKind::Gamepad, "GamepadA", "playback.play_pause"},
        {InputDeviceKind::Gamepad, "GamepadB", "view.exit_fullscreen"},
        {InputDeviceKind::Gamepad, "GamepadL1", "playback.seek_back"},
        {InputDeviceKind::Gamepad, "GamepadR1", "playback.seek_forward"},
        {InputDeviceKind::Gamepad, "GamepadDpadUp", "audio.volume_up"},
        {InputDeviceKind::Gamepad, "GamepadDpadDown", "audio.volume_down"},
    };
}

std::string RemoteInputMapper::makeBindingKey(InputDeviceKind kind, std::string_view inputCode) {
    return std::to_string(static_cast<int>(kind)) + ":" + std::string(inputCode);
}

bool RemoteInputMapper::isRepeatableAction(std::string_view actionId) noexcept {
    return actionId == "playback.seek_back" || actionId == "playback.seek_forward" ||
           actionId == "audio.volume_up" || actionId == "audio.volume_down" ||
           actionId == "playback.chapter_next" || actionId == "playback.chapter_previous";
}

void RemoteInputMapper::setActiveProfile(std::string profileName) {
    activeProfile_ = profileName.empty() ? std::string("default") : std::move(profileName);
}

Result<void> RemoteInputMapper::setBinding(InputDeviceKind kind, std::string_view inputCode,
                                           std::string_view actionId,
                                           const ActionRegistry& registry) {
    if (inputCode.empty() || registry.findAction(actionId) == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.input.invalid_binding",
                                           "Unknown action or empty input code", false));
    }

    // Conflict check against keyboard shortcuts using the same key token.
    for (const auto& a : registry.actions()) {
        for (const auto& seq : registry.sequencesFor(a.id)) {
            if (seq == inputCode) {
                return Result<void>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.input.conflict_keyboard",
                              "Input code conflicts with an assigned keyboard shortcut", false));
            }
        }
    }

    // Conflict check against another input in the same profile.
    const std::string key = makeBindingKey(kind, inputCode);
    const auto& ovMap = profileOverrides_[activeProfile_];
    for (const auto& [k, a] : ovMap) {
        if (k != key && a == actionId) {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.input.conflict_profile",
                          "Action already mapped in active remote profile", false));
        }
    }

    profileOverrides_[activeProfile_].insert_or_assign(key, std::string(actionId));
    return Result<void>::ok();
}

std::optional<std::string> RemoteInputMapper::resolve(InputDeviceKind kind,
                                                      std::string_view inputCode,
                                                      InputEventPhase phase,
                                                      std::int64_t timestampMs) {
    const std::string key = makeBindingKey(kind, inputCode);
    std::optional<std::string> actionId;
    if (const auto profIt = profileOverrides_.find(activeProfile_);
        profIt != profileOverrides_.end()) {
        if (const auto it = profIt->second.find(key); it != profIt->second.end()) {
            actionId = it->second;
        }
    }
    if (!actionId.has_value()) {
        for (const auto& b : defaultBindings_) {
            if (b.deviceKind == kind && b.inputCode == inputCode) {
                actionId = b.actionId;
                break;
            }
        }
    }

    std::optional<std::string> dispatched;
    if (actionId.has_value() && phase != InputEventPhase::Release) {
        const auto lastIt = lastEventMs_.find(key);
        const bool debounced =
            (lastIt != lastEventMs_.end()) && ((timestampMs - lastIt->second) < kDefaultDebounceMs);
        if (!debounced) {
            if (phase == InputEventPhase::Press || isRepeatableAction(*actionId)) {
                lastEventMs_[key] = timestampMs;
                dispatched = actionId;
            }
        }
    }

    if (diagnostics_.size() >= kMaxDiagnosticEvents) {
        diagnostics_.erase(diagnostics_.begin());
    }
    diagnostics_.push_back(
        DetectedInputEvent{kind, std::string(inputCode), phase, timestampMs, dispatched});
    return dispatched;
}

std::string RemoteInputMapper::serializeProfileOverridesJson() const {
    std::ostringstream oss;
    oss << "{";
    bool firstProf = true;
    for (const auto& [prof, map] : profileOverrides_) {
        if (!firstProf) {
            oss << ",";
        }
        firstProf = false;
        oss << "\"" << prof << "\":{";
        bool firstKey = true;
        for (const auto& [k, v] : map) {
            if (!firstKey) {
                oss << ",";
            }
            firstKey = false;
            oss << "\"" << k << "\":\"" << v << "\"";
        }
        oss << "}";
    }
    oss << "}";
    return oss.str();
}

void RemoteInputMapper::loadProfileOverridesJson(std::string_view json) {
    profileOverrides_.clear();
    std::size_t pos = 0;
    auto readQuoted = [&]() -> std::optional<std::string> {
        const auto q1 = json.find('"', pos);
        if (q1 == std::string_view::npos) {
            return std::nullopt;
        }
        const auto q2 = json.find('"', q1 + 1);
        if (q2 == std::string_view::npos) {
            return std::nullopt;
        }
        pos = q2 + 1;
        return std::string(json.substr(q1 + 1, q2 - q1 - 1));
    };
    while (pos < json.size()) {
        auto prof = readQuoted();
        if (!prof.has_value()) {
            break;
        }
        const auto openBrace = json.find('{', pos);
        const auto closeBrace = json.find('}', pos);
        if (openBrace == std::string_view::npos || closeBrace == std::string_view::npos) {
            break;
        }
        pos = openBrace + 1;
        while (pos < closeBrace) {
            auto k = readQuoted();
            if (!k.has_value() || pos >= closeBrace) {
                break;
            }
            auto v = readQuoted();
            if (!v.has_value()) {
                break;
            }
            profileOverrides_[*prof].insert_or_assign(*k, *v);
        }
        pos = closeBrace + 1;
    }
}

std::string RemoteInputMapper::generateInputMarkdown() const {
    std::ostringstream oss;
    oss << "# Remote, Media Key & Gamepad Input Mappings\n\n"
        << "_Generated from `aurora::app::playback::RemoteInputMapper`. Do not edit by hand._\n\n"
        << "| Device | Input Code | Action ID |\n"
        << "| --- | --- | --- |\n";
    for (const auto& b : defaultBindings_) {
        oss << "| " << deviceKindName(b.deviceKind) << " | `" << b.inputCode << "` | `"
            << b.actionId << "` |\n";
    }
    return oss.str();
}

} // namespace aurora::app::playback
