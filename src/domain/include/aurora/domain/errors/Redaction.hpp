#pragma once

#include <string>
#include <string_view>

namespace aurora::domain::errors {

/// Redacts file system paths (Windows, POSIX, UNC) and URLs (including credentials)
/// from diagnostic strings so user-private locations are never emitted by default.
[[nodiscard]] std::string redactSensitiveText(std::string_view input);

} // namespace aurora::domain::errors
