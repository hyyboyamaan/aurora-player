#include "aurora/domain/playback/TrackInfo.hpp"

#include <sstream>

namespace aurora::domain::playback {

std::string TrackInfo::displayName() const {
    std::ostringstream oss;

    if (title.has_value() && !title->empty()) {
        oss << *title;
    } else {
        oss << toString(kind) << " Track #" << id;
    }

    const bool hasLang = language.has_value() && !language->empty();
    const bool hasCodec = codec.has_value() && !codec->empty();
    if (hasLang || hasCodec) {
        oss << " (";
        if (hasLang) {
            oss << *language;
        }
        if (hasLang && hasCodec) {
            oss << ", ";
        }
        if (hasCodec) {
            oss << *codec;
        }
        oss << ")";
    }

    if (isDefault) {
        oss << " [Default]";
    }
    if (isForced) {
        oss << " [Forced]";
    }
    if (isExternal) {
        oss << " [External]";
    }

    return oss.str();
}

} // namespace aurora::domain::playback
