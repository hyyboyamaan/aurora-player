#pragma once

#include "aurora/catalog/PerFilePreferences.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct ParsedEpisode final {
    std::string showTitle;
    int season{0};
    int episode{0};
    bool isSpecial{false};
    bool valid{false};
};

struct EpisodeEntry final {
    std::string mediaId;
    std::string folderKey;
    std::string filename;
    std::string overrideShowKey;
    int season{0};
    int episode{0};
};

enum class AutoplayMode {
    Off,
    Ask,
    Auto,
};

enum class AutoplayState {
    Idle,
    Countdown,
    AdvanceTriggered,
    Cancelled,
};

[[nodiscard]] ParsedEpisode parseEpisodeFilename(std::string_view filename);

[[nodiscard]] std::vector<EpisodeEntry> orderShowEpisodes(std::vector<EpisodeEntry> episodes,
                                                          bool enableFilenameParsing);

class NextEpisodeAutoplay final {
  public:
    void setMode(AutoplayMode mode) noexcept {
        mode_ = mode;
    }
    [[nodiscard]] AutoplayMode mode() const noexcept {
        return mode_;
    }
    [[nodiscard]] AutoplayState state() const noexcept {
        return state_;
    }

    void onEpisodeEnded(bool hasNextEpisode, bool repeatOneActive, std::uint64_t nowMs,
                        std::uint64_t countdownMs = 5000);
    void tick(std::uint64_t nowMs);
    void confirmNow();
    void cancel();
    void reset();

  private:
    AutoplayMode mode_{AutoplayMode::Ask};
    AutoplayState state_{AutoplayState::Idle};
    std::uint64_t deadlineMs_{0};
};

} // namespace aurora::catalog
