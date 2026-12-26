#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace aurora::platform {

enum class AndroidIntentAction : std::uint8_t { Unknown = 0, View = 1, Send = 2 };

struct IncomingIntentInput {
    std::string_view action{};
    std::string_view dataUri{};
    std::string_view streamUri{};
    std::string_view mimeType{};
    bool historyEnabled{false};
};

struct SanitizedIntentResult {
    bool accepted{false};
    AndroidIntentAction action{AndroidIntentAction::Unknown};
    std::string targetUri;
    bool shouldPersistPermission{false};
    std::string rejectReason;
};

class AndroidIntentSanitizer {
  public:
    static constexpr std::size_t kMaxUriLength = 4096;

    [[nodiscard]] static SanitizedIntentResult sanitize(const IncomingIntentInput& input);
};

} // namespace aurora::platform
