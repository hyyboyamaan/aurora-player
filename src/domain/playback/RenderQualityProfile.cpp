#include <aurora/domain/playback/RenderQualityProfile.hpp>

namespace aurora::domain::playback {

RenderProfileSpec specForProfile(RenderProfileId id) {
    switch (id) {
    case RenderProfileId::Fast:
        return RenderProfileSpec{
            RenderProfileId::Fast, "bilinear", "bilinear", "bilinear", false, false, "oversample",
        };
    case RenderProfileId::Balanced:
        return RenderProfileSpec{
            RenderProfileId::Balanced,
            "spline36",
            "bilinear",
            "hermite",
            false,
            false,
            "oversample",
        };
    case RenderProfileId::Quality:
        return RenderProfileSpec{
            RenderProfileId::Quality,
            "ewa_lanczossharp",
            "mitchell",
            "hermite",
            true,
            true,
            "oversample",
        };
    }
    return specForProfile(RenderProfileId::Balanced);
}

std::vector<RenderOptionEntry> mapRenderProfileOptions(RenderProfileId id,
                                                       const RenderCapabilities& caps) {
    const auto spec = specForProfile(id);
    std::vector<RenderOptionEntry> out;
    if (caps.customScalers) {
        out.push_back({"scale", spec.scale});
        out.push_back({"cscale", spec.cscale});
        out.push_back({"dscale", spec.dscale});
    }
    if (caps.deband) {
        out.push_back({"deband", spec.deband ? "yes" : "no"});
    }
    if (caps.interpolation) {
        out.push_back({"interpolation", spec.interpolation ? "yes" : "no"});
        if (spec.interpolation) {
            out.push_back({"tscale", spec.tscale});
        }
    }
    return out;
}

std::string toString(RenderProfileId id) {
    switch (id) {
    case RenderProfileId::Fast:
        return "fast";
    case RenderProfileId::Balanced:
        return "balanced";
    case RenderProfileId::Quality:
        return "quality";
    }
    return "balanced";
}

} // namespace aurora::domain::playback
