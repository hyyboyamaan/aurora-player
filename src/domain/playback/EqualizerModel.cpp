#include "aurora/domain/playback/EqualizerModel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>

namespace aurora::domain::playback {

namespace {

double clampFinite(double v, double lo, double hi, double fallback) noexcept {
    if (!std::isfinite(v)) {
        return fallback;
    }
    return std::clamp(v, lo, hi);
}

std::string formatFixed2(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return std::string(buf);
}

} // namespace

EqualizerState EqualizerModel::sanitize(const EqualizerState& raw) noexcept {
    EqualizerState out = raw;
    for (double& g : out.bandsDb) {
        g = clampFinite(g, EqualizerState::kMinGainDb, EqualizerState::kMaxGainDb, 0.0);
    }
    out.preampDb =
        clampFinite(out.preampDb, EqualizerState::kMinGainDb, EqualizerState::kMaxGainDb, 0.0);
    out.balance = clampFinite(out.balance, -1.0, 1.0, 0.0);
    return out;
}

EqualizerState EqualizerModel::fromPreset(EqualizerPreset preset) {
    EqualizerState s;
    s.enabled = (preset != EqualizerPreset::Flat);
    s.limiterEnabled = true;
    switch (preset) {
    case EqualizerPreset::Flat:
        s.presetName = "Flat";
        s.bandsDb = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        break;
    case EqualizerPreset::BassBoost:
        s.presetName = "BassBoost";
        s.bandsDb = {6.0, 5.0, 3.5, 1.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        break;
    case EqualizerPreset::Vocal:
        s.presetName = "Vocal";
        s.bandsDb = {-2.0, -1.0, 0.0, 2.0, 4.0, 4.5, 3.0, 1.0, 0.0, -1.0};
        break;
    case EqualizerPreset::Treble:
        s.presetName = "Treble";
        s.bandsDb = {0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.5, 4.0, 5.0, 5.5};
        break;
    case EqualizerPreset::Night:
        s.presetName = "Night";
        s.bandsDb = {-2.0, -1.0, 0.0, 1.5, 2.5, 2.5, 1.5, 0.0, -1.5, -2.5};
        s.nightModeDrc = true;
        break;
    }
    return s;
}

double EqualizerModel::peakBoostDb(const EqualizerState& state) noexcept {
    const auto s = sanitize(state);
    double maxBand = 0.0;
    for (double g : s.bandsDb) {
        maxBand = std::max(maxBand, g);
    }
    return s.preampDb + maxBand;
}

bool EqualizerModel::isClippingRisk(const EqualizerState& state, double volume01) noexcept {
    const auto s = sanitize(state);
    const double vol = clampFinite(volume01, 0.0, 2.0, 1.0);
    return (s.enabled && peakBoostDb(s) > 0.0) || (vol > 1.0);
}

bool EqualizerModel::isSoftBoostAllowed(const EqualizerState& state, double volume01) noexcept {
    if (!std::isfinite(volume01) || volume01 <= 1.0) {
        return true;
    }
    return state.limiterEnabled;
}

std::string EqualizerModel::buildMpvAfFilterChain(const EqualizerState& state) {
    const auto s = sanitize(state);
    std::vector<std::string> filters;

    if (s.enabled) {
        if (std::abs(s.preampDb) >= 0.05) {
            filters.push_back("lavfi=[volume=" + formatFixed2(s.preampDb) + "dB]");
        }
        for (std::size_t i = 0; i < s.bandsDb.size(); ++i) {
            if (std::abs(s.bandsDb[i]) >= 0.05) {
                filters.push_back(
                    "lavfi=[equalizer=f=" + std::to_string(EqualizerState::kBandFrequenciesHz[i]) +
                    ":t=q:w=1.41:g=" + formatFixed2(s.bandsDb[i]) + "]");
            }
        }
    }

    if (s.nightModeDrc) {
        filters.push_back("lavfi=[acompressor=threshold=-20dB:ratio=4:attack=10:release=150]");
    }

    if (std::abs(s.balance) >= 0.01) {
        const double leftGain = (s.balance > 0.0) ? (1.0 - s.balance) : 1.0;
        const double rightGain = (s.balance < 0.0) ? (1.0 + s.balance) : 1.0;
        filters.push_back("lavfi=[pan=stereo|c0=" + formatFixed2(leftGain) +
                          "*c0|c1=" + formatFixed2(rightGain) + "*c1]");
    }

    if (s.limiterEnabled && !filters.empty()) {
        filters.push_back("lavfi=[alimiter=limit=0.98:attack=5:release=50]");
    }

    std::string joined;
    for (std::size_t i = 0; i < filters.size(); ++i) {
        if (i > 0) {
            joined.push_back(',');
        }
        joined += filters[i];
    }
    return joined;
}

std::string EqualizerModel::serializeJson(const EqualizerState& state) {
    const auto s = sanitize(state);
    std::ostringstream oss;
    oss << "{\"enabled\":" << (s.enabled ? "true" : "false")
        << ",\"preampDb\":" << formatFixed2(s.preampDb)
        << ",\"balance\":" << formatFixed2(s.balance)
        << ",\"nightModeDrc\":" << (s.nightModeDrc ? "true" : "false")
        << ",\"limiterEnabled\":" << (s.limiterEnabled ? "true" : "false") << ",\"bandsDb\":[";
    for (std::size_t i = 0; i < s.bandsDb.size(); ++i) {
        if (i > 0) {
            oss << ",";
        }
        oss << formatFixed2(s.bandsDb[i]);
    }
    oss << "]}";
    return oss.str();
}

EqualizerState EqualizerModel::deserializeJson(std::string_view json) {
    EqualizerState s;
    auto findBool = [&](std::string_view key, bool fallback) {
        const auto pos = json.find(key);
        if (pos == std::string_view::npos) {
            return fallback;
        }
        const auto colon = json.find(':', pos);
        if (colon == std::string_view::npos) {
            return fallback;
        }
        const auto sub = json.substr(colon + 1, 8);
        if (sub.find("true") != std::string_view::npos) {
            return true;
        }
        if (sub.find("false") != std::string_view::npos) {
            return false;
        }
        return fallback;
    };
    auto findDouble = [&](std::string_view key, double fallback) {
        const auto pos = json.find(key);
        if (pos == std::string_view::npos) {
            return fallback;
        }
        const auto colon = json.find(':', pos);
        if (colon == std::string_view::npos) {
            return fallback;
        }
        try {
            return std::stod(std::string(json.substr(colon + 1, 16)));
        } catch (...) {
            return fallback;
        }
    };

    s.enabled = findBool("\"enabled\"", false);
    s.preampDb = findDouble("\"preampDb\"", 0.0);
    s.balance = findDouble("\"balance\"", 0.0);
    s.nightModeDrc = findBool("\"nightModeDrc\"", false);
    s.limiterEnabled = findBool("\"limiterEnabled\"", true);

    const auto arrKey = json.find("\"bandsDb\"");
    if (arrKey != std::string_view::npos) {
        const auto lb = json.find('[', arrKey);
        const auto rb = json.find(']', arrKey);
        if (lb != std::string_view::npos && rb != std::string_view::npos && rb > lb) {
            std::string arrStr(json.substr(lb + 1, rb - lb - 1));
            std::istringstream iss(arrStr);
            std::string tok;
            std::size_t idx = 0;
            while (std::getline(iss, tok, ',') && idx < s.bandsDb.size()) {
                try {
                    s.bandsDb[idx++] = std::stod(tok);
                } catch (...) {
                    s.bandsDb[idx++] = 0.0;
                }
            }
        }
    }
    return sanitize(s);
}

} // namespace aurora::domain::playback
