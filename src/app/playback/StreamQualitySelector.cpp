#include <algorithm>
#include <aurora/app/playback/StreamQualitySelector.hpp>

namespace aurora::app::playback {

void StreamQualitySelector::setSourceContext(bool isNetworkStream, bool engineSupportsVariants) {
    isNetworkStream_ = isNetworkStream;
    engineSupportsVariants_ = engineSupportsVariants;
    if (!isNetworkStream_) {
        variants_.clear();
        activeVariant_.reset();
    }
}

void StreamQualitySelector::setVariants(std::vector<StreamVariant> variants) {
    variants_ = std::move(variants);
    std::sort(variants_.begin(), variants_.end(),
              [](const StreamVariant& a, const StreamVariant& b) {
                  if (a.height != b.height) {
                      return a.height < b.height;
                  }
                  return a.bitrateBps < b.bitrateBps;
              });
}

bool StreamQualitySelector::isQualityMenuVisible() const {
    return isNetworkStream_ && engineSupportsVariants_ && variants_.size() > 1;
}

const std::vector<StreamVariant>& StreamQualitySelector::variants() const {
    return variants_;
}

const StreamQualityPolicy& StreamQualitySelector::policy() const {
    return policy_;
}

std::optional<StreamVariant> StreamQualitySelector::activeVariant() const {
    return activeVariant_;
}

StreamSwitchResult StreamQualitySelector::applyPolicy(const StreamQualityPolicy& policy,
                                                      std::int64_t nowMs) {
    if (!isNetworkStream_ || !engineSupportsVariants_) {
        return StreamSwitchResult{
            false,
            false,
            std::nullopt,
            aurora::domain::errors::makeError(
                aurora::domain::errors::ErrorCode::PlatformUnavailable,
                "error.playback.stream_quality_unavailable",
                "variant selection unavailable for local or unsupported source"),
        };
    }
    if (variants_.empty()) {
        return StreamSwitchResult{
            false,
            false,
            std::nullopt,
            aurora::domain::errors::makeError(
                aurora::domain::errors::ErrorCode::PlaybackTrackNotFound,
                "error.playback.no_stream_variants", "no variants available"),
        };
    }
    if (nowMs - lastSwitchMs_ < policy.minSwitchIntervalMs) {
        return StreamSwitchResult{false, true, activeVariant_, std::nullopt};
    }

    std::optional<StreamVariant> chosen;
    switch (policy.mode) {
    case StreamSelectionMode::Auto:
        chosen = variants_.back();
        break;
    case StreamSelectionMode::Fixed: {
        const auto it =
            std::find_if(variants_.begin(), variants_.end(),
                         [&](const StreamVariant& v) { return v.id == policy.fixedVariantId; });
        if (it == variants_.end()) {
            return StreamSwitchResult{
                false,
                false,
                activeVariant_,
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::PlaybackTrackNotFound,
                    "error.playback.variant_not_found", "requested variant id not found"),
            };
        }
        chosen = *it;
        break;
    }
    case StreamSelectionMode::MaxResolution: {
        if (policy.maxHeight <= 0) {
            return StreamSwitchResult{
                false,
                false,
                activeVariant_,
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::ConfigurationInvalid,
                    "error.playback.invalid_max_height", "maxHeight must be positive"),
            };
        }
        for (const auto& v : variants_) {
            if (v.height <= policy.maxHeight) {
                chosen = v;
            }
        }
        if (!chosen.has_value()) {
            chosen = variants_.front();
        }
        break;
    }
    case StreamSelectionMode::MaxBitrate: {
        if (policy.maxBitrateBps <= 0) {
            return StreamSwitchResult{
                false,
                false,
                activeVariant_,
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::ConfigurationInvalid,
                    "error.playback.invalid_max_bitrate", "maxBitrateBps must be positive"),
            };
        }
        for (const auto& v : variants_) {
            if (v.bitrateBps <= policy.maxBitrateBps) {
                chosen = v;
            }
        }
        if (!chosen.has_value()) {
            chosen = variants_.front();
        }
        break;
    }
    }

    policy_ = policy;
    activeVariant_ = chosen;
    lastSwitchMs_ = nowMs;
    return StreamSwitchResult{true, false, activeVariant_, std::nullopt};
}

} // namespace aurora::app::playback
