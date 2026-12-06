#include "aurora/app/playback/SubtitleLoader.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::app::playback {

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::string_view extractFilename(std::string_view path) noexcept {
    const auto slash = path.find_last_of("/\\");
    return (slash == std::string_view::npos) ? path : path.substr(slash + 1);
}

std::string_view extractDirectory(std::string_view path) noexcept {
    const auto slash = path.find_last_of("/\\");
    return (slash == std::string_view::npos) ? std::string_view{} : path.substr(0, slash);
}

std::string_view extractStem(std::string_view filename) noexcept {
    const auto dot = filename.find_last_of('.');
    return (dot == std::string_view::npos) ? filename : filename.substr(0, dot);
}

bool isBinaryControlByte(unsigned char b) noexcept {
    if (b == 0x00U) {
        return true;
    }
    return b < 0x20U && b != '\t' && b != '\n' && b != '\r';
}

} // namespace

bool isAllowedSubtitleExtension(std::string_view path) noexcept {
    const auto name = extractFilename(path);
    const auto dot = name.find_last_of('.');
    if (dot == std::string_view::npos || dot + 1 >= name.size()) {
        return false;
    }
    const std::string ext = toLowerAscii(name.substr(dot + 1));
    return ext == "srt" || ext == "ass" || ext == "ssa" || ext == "vtt" || ext == "sub";
}

SubtitleEncodingResult detectSubtitleEncoding(std::string_view bytes,
                                              std::string_view fallbackCodepage) {
    SubtitleEncodingResult result{};
    if (bytes.empty()) {
        result.isEmpty = true;
        return result;
    }

    // Check BOMs first
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEFU &&
        static_cast<unsigned char>(bytes[1]) == 0xBBU &&
        static_cast<unsigned char>(bytes[2]) == 0xBFU) {
        result.encoding = SubtitleEncoding::Utf8Bom;
        bytes.remove_prefix(3);
    } else if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xFFU &&
               static_cast<unsigned char>(bytes[1]) == 0xFEU) {
        result.encoding = SubtitleEncoding::Utf16LeBom;
        bytes.remove_prefix(2);
        if (bytes.empty() || (bytes.size() % 2 != 0)) {
            result.poorDecodeWarning = true;
            result.warningKey = "warning.subtitle.poor_decode";
        }
        return result;
    } else if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xFEU &&
               static_cast<unsigned char>(bytes[1]) == 0xFFU) {
        result.encoding = SubtitleEncoding::Utf16BeBom;
        bytes.remove_prefix(2);
        if (bytes.empty() || (bytes.size() % 2 != 0)) {
            result.poorDecodeWarning = true;
            result.warningKey = "warning.subtitle.poor_decode";
        }
        return result;
    } else {
        result.encoding = SubtitleEncoding::Utf8;
    }

    // Scan UTF-8 / raw bytes for binary garbage, invalid UTF-8, and U+FFFD replacement chars
    std::size_t totalUnits = 0;
    std::size_t badUnits = 0;
    std::size_t controlBytes = 0;
    bool hasNul = false;

    std::size_t i = 0;
    while (i < bytes.size()) {
        const auto b0 = static_cast<unsigned char>(bytes[i]);
        if (b0 == 0x00U) {
            hasNul = true;
            ++controlBytes;
            ++badUnits;
            ++totalUnits;
            ++i;
            continue;
        }
        if (isBinaryControlByte(b0)) {
            ++controlBytes;
            ++badUnits;
            ++totalUnits;
            ++i;
            continue;
        }
        if (b0 < 0x80U) {
            ++totalUnits;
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
            ++badUnits;
            ++totalUnits;
            ++i;
            continue;
        }
        if (i + seqLen > bytes.size()) {
            ++badUnits;
            ++totalUnits;
            break;
        }
        bool validCont = true;
        for (std::size_t k = 1; k < seqLen; ++k) {
            if ((static_cast<unsigned char>(bytes[i + k]) & 0xC0U) != 0x80U) {
                validCont = false;
                break;
            }
        }
        if (!validCont) {
            ++badUnits;
            ++totalUnits;
            ++i;
            continue;
        }
        // Check for literal U+FFFD (EF BF BD)
        if (seqLen == 3 && b0 == 0xEFU && static_cast<unsigned char>(bytes[i + 1]) == 0xBFU &&
            static_cast<unsigned char>(bytes[i + 2]) == 0xBDU) {
            ++badUnits;
        }
        ++totalUnits;
        i += seqLen;
    }

    const double ratio =
        totalUnits > 0 ? static_cast<double>(badUnits) / static_cast<double>(totalUnits) : 0.0;
    result.replacementRatio = ratio;

    const double controlRatio =
        bytes.size() > 0 ? static_cast<double>(controlBytes) / static_cast<double>(bytes.size())
                         : 0.0;

    if (hasNul || controlRatio > 0.15) {
        result.isBinary = true;
        result.encoding = SubtitleEncoding::InvalidBinary;
        return result;
    }

    if (ratio > kPoorDecodeReplacementRatio) {
        if (!fallbackCodepage.empty()) {
            result.encoding = SubtitleEncoding::FallbackCodepage;
        }
        result.poorDecodeWarning = true;
        result.warningKey = "warning.subtitle.poor_decode";
    }

    return result;
}

std::vector<std::string> discoverSiblingSubtitles(std::string_view mediaPath,
                                                  const std::vector<std::string>& directoryEntries,
                                                  bool autoDiscoveryEnabled,
                                                  std::size_t maxCandidates) {
    if (!autoDiscoveryEnabled || maxCandidates == 0) {
        return {};
    }

    const std::string_view mediaDir = extractDirectory(mediaPath);
    const std::string mediaStemLower = toLowerAscii(extractStem(extractFilename(mediaPath)));
    if (mediaStemLower.empty()) {
        return {};
    }

    std::vector<std::string> out;
    for (const auto& entry : directoryEntries) {
        if (out.size() >= maxCandidates) {
            break;
        }
        if (extractDirectory(entry) != mediaDir) {
            continue;
        }
        if (!isAllowedSubtitleExtension(entry)) {
            continue;
        }
        const std::string entryStemLower = toLowerAscii(extractStem(extractFilename(entry)));
        if (entryStemLower == mediaStemLower ||
            (entryStemLower.size() > mediaStemLower.size() &&
             entryStemLower.compare(0, mediaStemLower.size(), mediaStemLower) == 0 &&
             (entryStemLower[mediaStemLower.size()] == '.' ||
              entryStemLower[mediaStemLower.size()] == '_' ||
              entryStemLower[mediaStemLower.size()] == '-'))) {
            out.push_back(entry);
        }
    }
    return out;
}

} // namespace aurora::app::playback
