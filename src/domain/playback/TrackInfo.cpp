#include "aurora/domain/playback/TrackInfo.hpp"

#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>

namespace aurora::domain::playback {

namespace {

constexpr std::size_t kMaxDisplayNameBytes = 128;

std::string sanitizeUtf8(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    std::size_t i = 0;
    while (i < input.size()) {
        const auto b0 = static_cast<unsigned char>(input[i]);
        // Strip ASCII control characters (0x00..0x1F, 0x7F)
        if (b0 < 0x20U || b0 == 0x7FU) {
            ++i;
            continue;
        }
        if (b0 < 0x80U) {
            out.push_back(static_cast<char>(b0));
            ++i;
            continue;
        }
        std::size_t seqLen = 0;
        if ((b0 & 0xE0U) == 0xC0U) {
            seqLen = 2;
        } else if ((b0 & 0xF0U) == 0xE0U) {
            seqLen = 3;
        } else if ((b0 & 0xF8U) == 0xF0U) {
            seqLen = 4;
        } else {
            ++i; // Invalid leading UTF-8 byte
            continue;
        }
        if (i + seqLen > input.size()) {
            break; // Truncated trailing UTF-8 sequence
        }
        bool validCont = true;
        for (std::size_t k = 1; k < seqLen; ++k) {
            const auto bk = static_cast<unsigned char>(input[i + k]);
            if ((bk & 0xC0U) != 0x80U) {
                validCont = false;
                break;
            }
        }
        if (!validCont) {
            ++i;
            continue;
        }
        // Strip C1 control characters (U+0080..U+009F -> 0xC2 0x80..0x9F)
        if (seqLen == 2 && b0 == 0xC2U) {
            const auto b1 = static_cast<unsigned char>(input[i + 1]);
            if (b1 >= 0x80U && b1 <= 0x9FU) {
                i += 2;
                continue;
            }
        }
        out.append(input.substr(i, seqLen));
        i += seqLen;
    }
    return out;
}

std::string capUtf8Bytes(std::string_view input, std::size_t maxBytes) {
    if (input.size() <= maxBytes) {
        return std::string(input);
    }
    if (maxBytes <= 3) {
        return std::string(maxBytes, '.');
    }
    const std::size_t limit = maxBytes - 3;
    std::size_t end = 0;
    while (end < input.size()) {
        const auto b0 = static_cast<unsigned char>(input[end]);
        std::size_t seqLen = 1;
        if ((b0 & 0x80U) == 0x00U) {
            seqLen = 1;
        } else if ((b0 & 0xE0U) == 0xC0U) {
            seqLen = 2;
        } else if ((b0 & 0xF0U) == 0xE0U) {
            seqLen = 3;
        } else if ((b0 & 0xF8U) == 0xF0U) {
            seqLen = 4;
        }
        if (end + seqLen > limit) {
            break;
        }
        end += seqLen;
    }
    std::string capped(input.substr(0, end));
    capped.append("...");
    return capped;
}

} // namespace

std::string TrackInfo::displayName() const {
    std::ostringstream oss;

    const std::string cleanTitle = title.has_value() ? sanitizeUtf8(*title) : std::string{};
    if (!cleanTitle.empty()) {
        oss << cleanTitle;
    } else {
        oss << toString(kind) << " Track #" << id;
    }

    const std::string cleanLang = language.has_value() ? sanitizeUtf8(*language) : std::string{};
    const std::string cleanCodec = codec.has_value() ? sanitizeUtf8(*codec) : std::string{};
    const bool hasLang = !cleanLang.empty();
    const bool hasCodec = !cleanCodec.empty();
    if (hasLang || hasCodec) {
        oss << " (";
        if (hasLang) {
            oss << cleanLang;
        }
        if (hasLang && hasCodec) {
            oss << ", ";
        }
        if (hasCodec) {
            oss << cleanCodec;
        }
        oss << ")";
    }

    if (isDefault) {
        oss << " [Default]";
    }
    if (isForced) {
        oss << " [Forced]";
    }
    if (isExternal) {
        oss << " [External]";
    }

    return capUtf8Bytes(oss.str(), kMaxDisplayNameBytes);
}

} // namespace aurora::domain::playback
