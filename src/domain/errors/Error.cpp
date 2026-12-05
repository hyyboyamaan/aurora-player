#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/Redaction.hpp"

#include <sstream>
#include <utility>

namespace aurora::domain::errors {

Error Error::withCause(Error underlying) const {
    Error copy = *this;
    copy.cause = std::make_shared<const Error>(std::move(underlying));
    return copy;
}

std::string Error::format(bool includeRawDiagnostics) const {
    std::ostringstream oss;
    oss << "[" << toString(category()) << ":" << toString(code) << "("
        << static_cast<std::uint32_t>(code) << ")]"
        << " key=" << (userMessageKey.empty() ? "<none>" : userMessageKey)
        << " retryable=" << (retryable ? "true" : "false");

    if (!diagnosticDetail.empty()) {
        const std::string detail =
            includeRawDiagnostics ? diagnosticDetail : redactSensitiveText(diagnosticDetail);
        oss << " detail=\"" << detail << "\"";
    }

    if (cause) {
        oss << " <- caused_by: " << cause->format(includeRawDiagnostics);
    }

    return oss.str();
}

Error makeError(
    ErrorCode code,
    std::string userMessageKey,
    std::string diagnosticDetail,
    bool retryable
) {
    return Error{
        .code = code,
        .userMessageKey = std::move(userMessageKey),
        .diagnosticDetail = std::move(diagnosticDetail),
        .cause = nullptr,
        .retryable = retryable,
    };
}

} // namespace aurora::domain::errors
