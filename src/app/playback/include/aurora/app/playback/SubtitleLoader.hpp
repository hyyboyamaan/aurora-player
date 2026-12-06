#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

inline constexpr std::size_t kMaxExternalSubtitleBytes = 10ULL * 1024ULL * 1024ULL; // 10 MB
inline constexpr double kPoorDecodeReplacementRatio = 0.05;
inline constexpr std::size_t kMaxSiblingSubtitleCandidates = 16;

enum class SubtitleEncoding {
    Utf8 = 0,
    Utf8Bom = 1,
    Utf16LeBom = 2,
    Utf16BeBom = 3,
    FallbackCodepage = 4,
    InvalidBinary = 5,
};

struct SubtitleEncodingResult {
    SubtitleEncoding encoding{SubtitleEncoding::Utf8};
    bool isEmpty{false};
    bool isBinary{false};
    bool poorDecodeWarning{false};
    double replacementRatio{0.0};
    std::string warningKey{};
};

/// Returns true iff path ends with an allowed subtitle extension
/// (.srt, .ass, .ssa, .vtt, .sub), matched case-insensitively.
[[nodiscard]] bool isAllowedSubtitleExtension(std::string_view path) noexcept;

/// Pure encoding & readability check over raw subtitle bytes.
/// Detects UTF-8/UTF-16 LE/UTF-16 BE BOMs, binary garbage, and poor UTF-8 decodes
/// (replacement-character / invalid-sequence ratio exceeding threshold).
[[nodiscard]] SubtitleEncodingResult detectSubtitleEncoding(std::string_view bytes,
                                                            std::string_view fallbackCodepage = {});

/// Pure sibling-file auto-discovery policy (OFF by default).
/// When autoDiscoveryEnabled is false, returns an empty list immediately.
/// Otherwise selects same-directory files matching media stem + allowed subtitle extension,
/// capped at maxCandidates.
[[nodiscard]] std::vector<std::string> discoverSiblingSubtitles(
    std::string_view mediaPath, const std::vector<std::string>& directoryEntries,
    bool autoDiscoveryEnabled, std::size_t maxCandidates = kMaxSiblingSubtitleCandidates);

} // namespace aurora::app::playback
