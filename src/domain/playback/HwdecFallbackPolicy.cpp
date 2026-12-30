#include "aurora/domain/playback/HwdecFallbackPolicy.hpp"

#include <algorithm>

namespace aurora::domain::playback {

namespace {

std::string makeComboKey(std::string_view codec, std::string_view api) {
    std::string key;
    key.reserve(codec.size() + 1 + api.size());
    key.append(codec);
    key.push_back('|');
    key.append(api);
    return key;
}

} // namespace

void HwdecFallbackPolicy::beginItem(std::string_view itemId) noexcept {
    currentItemId_ = std::string(itemId);
    fallenBackCurrentItem_ = false;
}

bool HwdecFallbackPolicy::shouldUseHardwareFor(std::string_view videoCodec,
                                               std::string_view hwdecApi) const {
    if (forceSoftwareOnly_ || fallenBackCurrentItem_) {
        return false;
    }
    return failedCombos_.find(makeComboKey(videoCodec, hwdecApi)) == failedCombos_.end();
}

HwdecFallbackDecision
HwdecFallbackPolicy::onHwdecFailure(HwdecFailureKind /*kind*/, std::string_view videoCodec,
                                    std::string_view hwdecApi,
                                    std::chrono::milliseconds currentPosition) {
    HwdecFallbackDecision decision;
    if (fallenBackCurrentItem_ || forceSoftwareOnly_) {
        return decision;
    }
    fallenBackCurrentItem_ = true;
    failedCombos_.insert(makeComboKey(videoCodec, hwdecApi));
    decision.shouldFallback = true;
    decision.resumePosition = std::max(std::chrono::milliseconds{0}, currentPosition);
    decision.noticeText = std::string(kFallbackNotice);
    return decision;
}

} // namespace aurora::domain::playback
