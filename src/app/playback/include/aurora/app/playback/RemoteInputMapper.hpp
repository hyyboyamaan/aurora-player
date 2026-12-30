#pragma once

#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

enum class InputDeviceKind : std::uint8_t {
    MediaKey = 0,
    HidConsumer = 1,
    Gamepad = 2,
    IrRemote = 3,
};

enum class InputEventPhase : std::uint8_t {
    Press = 0,
    Repeat = 1,
    LongPress = 2,
    Release = 3,
};

struct RemoteBinding {
    InputDeviceKind deviceKind{InputDeviceKind::MediaKey};
    std::string inputCode;
    std::string actionId;
};

struct DetectedInputEvent {
    InputDeviceKind deviceKind{InputDeviceKind::MediaKey};
    std::string inputCode;
    InputEventPhase phase{InputEventPhase::Press};
    std::int64_t timestampMs{0};
    std::optional<std::string> resolvedActionId;
};

class RemoteInputMapper {
  public:
    static constexpr std::int64_t kDefaultDebounceMs = 60;
    static constexpr std::size_t kMaxDiagnosticEvents = 32;

    RemoteInputMapper();

    void setActiveProfile(std::string profileName);
    [[nodiscard]] const std::string& activeProfile() const noexcept {
        return activeProfile_;
    }

    [[nodiscard]] domain::errors::Result<void> setBinding(InputDeviceKind kind,
                                                          std::string_view inputCode,
                                                          std::string_view actionId,
                                                          const ActionRegistry& registry);

    [[nodiscard]] std::optional<std::string> resolve(InputDeviceKind kind,
                                                     std::string_view inputCode,
                                                     InputEventPhase phase,
                                                     std::int64_t timestampMs);

    [[nodiscard]] const std::vector<RemoteBinding>& defaultBindings() const noexcept {
        return defaultBindings_;
    }
    [[nodiscard]] const std::vector<DetectedInputEvent>& sessionDiagnostics() const noexcept {
        return diagnostics_;
    }

    [[nodiscard]] std::string serializeProfileOverridesJson() const;
    void loadProfileOverridesJson(std::string_view json);

    [[nodiscard]] std::string generateInputMarkdown() const;

  private:
    static std::string makeBindingKey(InputDeviceKind kind, std::string_view inputCode);
    static bool isRepeatableAction(std::string_view actionId) noexcept;

    std::string activeProfile_{"default"};
    std::vector<RemoteBinding> defaultBindings_;
    std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>>
        profileOverrides_;
    std::map<std::string, std::int64_t, std::less<>> lastEventMs_;
    std::vector<DetectedInputEvent> diagnostics_;
};

} // namespace aurora::app::playback
