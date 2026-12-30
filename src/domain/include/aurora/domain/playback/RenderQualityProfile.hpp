#pragma once

#include <string>
#include <vector>

namespace aurora::domain::playback {

enum class RenderProfileId { Fast = 0, Balanced, Quality };

struct RenderCapabilities {
    bool customScalers = true;
    bool deband = true;
    bool interpolation = true;
};

struct RenderOptionEntry {
    std::string key;
    std::string value;

    bool operator==(const RenderOptionEntry&) const = default;
};

struct RenderProfileSpec {
    RenderProfileId id = RenderProfileId::Balanced;
    std::string scale = "spline36";
    std::string cscale = "bilinear";
    std::string dscale = "hermite";
    bool deband = false;
    bool interpolation = false;
    std::string tscale = "oversample";

    bool operator==(const RenderProfileSpec&) const = default;
};

[[nodiscard]] RenderProfileSpec specForProfile(RenderProfileId id);

[[nodiscard]] std::vector<RenderOptionEntry>
mapRenderProfileOptions(RenderProfileId id, const RenderCapabilities& caps);

[[nodiscard]] std::string toString(RenderProfileId id);

} // namespace aurora::domain::playback
