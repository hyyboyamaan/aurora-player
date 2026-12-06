#pragma once

#include "aurora/domain/errors/ErrorCode.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace aurora::domain::errors {

struct Error {
    ErrorCode code{ErrorCode::InternalUnexpected};
    std::string userMessageKey{};
    std::string diagnosticDetail{};
    std::shared_ptr<const Error> cause{};
    bool retryable{false};

    [[nodiscard]] constexpr ErrorCategory category() const noexcept {
        return categoryOf(code);
    }

    [[nodiscard]] Error withCause(Error underlying) const;

    /// Formats the error for logs or diagnostics.
    /// Redacts paths and URLs by default; raw diagnostics require explicit opt-in.
    [[nodiscard]] std::string format(bool includeRawDiagnostics = false) const;
};

[[nodiscard]] Error makeError(ErrorCode code, std::string userMessageKey,
                              std::string diagnosticDetail = {}, bool retryable = false);

} // namespace aurora::domain::errors
