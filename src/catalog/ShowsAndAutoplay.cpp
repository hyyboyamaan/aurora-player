#include "aurora/catalog/ShowsAndAutoplay.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::catalog {

namespace {

bool parseTwoOrMoreDigits(std::string_view s, std::size_t& pos, int& outVal) noexcept {
    if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) {
        return false;
    }
    int val = 0;
    std::size_t digits = 0;
    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos])) && digits < 4) {
        val = val * 10 + (s[pos] - '0');
        ++pos;
        ++digits;
    }
    outVal = val;
    return digits >= 1;
}

} // namespace

ParsedEpisode parseEpisodeFilename(std::string_view filename) {
    ParsedEpisode out;
    const std::size_t scanLen = std::min<std::size_t>(filename.size(), 256U);
    const std::string_view s = filename.substr(0, scanLen);

    for (std::size_t i = 0; i + 3 < scanLen; ++i) {
        const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
        // Pattern 1: SxxExx
        if (c == 'S' && std::isdigit(static_cast<unsigned char>(s[i + 1]))) {
            std::size_t p = i + 1;
            int season = 0;
            if (parseTwoOrMoreDigits(s, p, season) && p < scanLen &&
                std::toupper(static_cast<unsigned char>(s[p])) == 'E') {
                ++p;
                int ep = 0;
                if (parseTwoOrMoreDigits(s, p, ep)) {
                    out.season = season;
                    out.episode = ep;
                    out.isSpecial = (season == 0);
                    out.showTitle = std::string(s.substr(0, i));
                    out.valid = true;
                    return out;
                }
            }
        }
        // Pattern 2: 1x02
        if (std::isdigit(static_cast<unsigned char>(s[i]))) {
            std::size_t p = i;
            int season = 0;
            if (parseTwoOrMoreDigits(s, p, season) && p < scanLen && (s[p] == 'x' || s[p] == 'X')) {
                ++p;
                int ep = 0;
                if (parseTwoOrMoreDigits(s, p, ep)) {
                    out.season = season;
                    out.episode = ep;
                    out.isSpecial = (season == 0);
                    out.showTitle = std::string(s.substr(0, i));
                    out.valid = true;
                    return out;
                }
            }
        }
    }
    return out;
}

std::vector<EpisodeEntry> orderShowEpisodes(std::vector<EpisodeEntry> episodes,
                                            bool enableFilenameParsing) {
    if (enableFilenameParsing) {
        for (auto& ep : episodes) {
            const auto parsed = parseEpisodeFilename(ep.filename);
            if (parsed.valid) {
                ep.season = parsed.season;
                ep.episode = parsed.episode;
            }
        }
    }

    std::sort(episodes.begin(), episodes.end(), [](const EpisodeEntry& a, const EpisodeEntry& b) {
        const std::string& ka = a.overrideShowKey.empty() ? a.folderKey : a.overrideShowKey;
        const std::string& kb = b.overrideShowKey.empty() ? b.folderKey : b.overrideShowKey;
        if (ka != kb) {
            return ka < kb;
        }
        if (a.season != b.season) {
            return a.season < b.season;
        }
        if (a.episode != b.episode) {
            return a.episode < b.episode;
        }
        return a.filename < b.filename;
    });
    return episodes;
}

void NextEpisodeAutoplay::onEpisodeEnded(bool hasNextEpisode, bool repeatOneActive,
                                         std::uint64_t nowMs, std::uint64_t countdownMs) {
    if (!hasNextEpisode || repeatOneActive || mode_ == AutoplayMode::Off) {
        state_ = AutoplayState::Idle;
        return;
    }
    if (mode_ == AutoplayMode::Auto && countdownMs == 0) {
        state_ = AutoplayState::AdvanceTriggered;
        return;
    }
    state_ = AutoplayState::Countdown;
    deadlineMs_ = nowMs + countdownMs;
}

void NextEpisodeAutoplay::tick(std::uint64_t nowMs) {
    if (state_ == AutoplayState::Countdown && nowMs >= deadlineMs_) {
        state_ = AutoplayState::AdvanceTriggered;
    }
}

void NextEpisodeAutoplay::confirmNow() {
    if (state_ == AutoplayState::Countdown) {
        state_ = AutoplayState::AdvanceTriggered;
    }
}

void NextEpisodeAutoplay::cancel() {
    if (state_ == AutoplayState::Countdown) {
        state_ = AutoplayState::Cancelled;
    }
}

void NextEpisodeAutoplay::reset() {
    state_ = AutoplayState::Idle;
    deadlineMs_ = 0;
}

} // namespace aurora::catalog
