#pragma once

#include "aurora/domain/errors/Error.hpp"

#include <string_view>

namespace aurora::playback::mpv {

/// Translates a libmpv error code into Aurora's typed Error model,
/// redacting any potential path/URL fragments from mpv_error_string().
[[nodiscard]] domain::errors::Error translateMpvError(
    int mpvErr,
    std::string_view operation
);

} // namespace aurora::playback::mpv
