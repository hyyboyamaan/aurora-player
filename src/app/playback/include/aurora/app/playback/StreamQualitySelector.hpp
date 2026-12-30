#pragma once

#include <aurora/domain/errors/Error.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aurora::app::playback {

struct StreamVariant {
    std::string id;
    std::int64_t bitrateBps = 0;
    int width = 0;
    int height = 0;
    std::string codec;

    bool operator==(const StreamVariant&) const = default;
};

enum class StreamSelectionMode { Auto = 0, Fixed, MaxResolution, MaxBitrate };

struct StreamQualityPolicy {
    StreamSelectionMode mode = StreamSelectionMode::Auto;
    std::string fixedVariantId;
    int maxHeight = 0;
    std::int64_t maxBitrateBps = 0;
    std::int64_t minSwitchIntervalMs = 2000;

    bool operator==(const StreamQualityPolicy&) const = default;
};

struct StreamSwitchResult {
    bool applied = false;
    bool rateLimited = false;
    std::optional<StreamVariant> selectedVariant;
    std::optional<aurora::domain::errors::Error> error;
};

class StreamQualitySelector {
  public:
    void setSourceContext(bool isNetworkStream, bool engineSupportsVariants);
    void setVariants(std::vector<StreamVariant> variants);

    [[nodiscard]] bool isQualityMenuVisible() const;
    [[nodiscard]] const std::vector<StreamVariant>& variants() const;
    [[nodiscard]] const StreamQualityPolicy& policy() const;
    [[nodiscard]] std::optional<StreamVariant> activeVariant() const;

    [[nodiscard]] StreamSwitchResult applyPolicy(const StreamQualityPolicy& policy,
                                                 std::int64_t nowMs);

  private:
    bool isNetworkStream_ = false;
    bool engineSupportsVariants_ = true;
    std::vector<StreamVariant> variants_;
    StreamQualityPolicy policy_{};
    std::optional<StreamVariant> activeVariant_;
    std::int64_t lastSwitchMs_ = -1000000;
};

} // namespace aurora::app::playback
