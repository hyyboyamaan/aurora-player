#include "aurora/app/LocalizationManager.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <utility>

namespace aurora::app {

namespace {

std::string insertGrouping(std::string digits, char sep) {
    if (digits.size() <= 3) {
        return digits;
    }
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && (count % 3) == 0 && *it != '-') {
            out.push_back(sep);
        }
        out.push_back(*it);
        ++count;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

} // namespace

LocalizationManager::LocalizationManager() {
    catalogs_["en"] = {
        {"error.playback.open_failed", "Unable to open media file."},
        {"error.plugin.deny_all", "Plugins are currently disabled."},
        {"ui.play", "Play"},
        {"ui.pause", "Pause"},
        {"ui.open_file", "Open File"},
        {"ui.settings", "Settings"},
        {"ui.items_singular", "%n item"},
        {"ui.items_plural", "%n items"},
    };
    catalogs_["de"] = {
        {"error.playback.open_failed", "Mediendatei konnte nicht geoeffnet werden."},
        {"error.plugin.deny_all", "Erweiterungen sind derzeit deaktiviert."},
        {"ui.play", "Wiedergeben"},
        {"ui.pause", "Pausieren"},
        {"ui.open_file", "Datei oeffnen"},
        {"ui.settings", "Einstellungen"},
        {"ui.items_singular", "%n Element"},
        {"ui.items_plural", "%n Elemente"},
    };
    catalogs_["ar"] = {
        {"error.playback.open_failed", "تعذر فتح ملف الوسائط."},
        {"error.plugin.deny_all", "الإضافات معطلة حاليا."},
        {"ui.play", "تشغيل"},
        {"ui.pause", "إيقاف مؤقت"},
        {"ui.open_file", "فتح ملف"},
        {"ui.settings", "الإعدادات"},
        {"ui.items_singular", "%n عنصر"},
        {"ui.items_plural", "%n عناصر"},
    };
    catalogs_["pseudo"] = {
        {"error.playback.open_failed", "[!! Ûñåbłę tô ôpęñ mêdîå fîłę !!]"},
        {"error.plugin.deny_all", "[!! Plûgîñš åřę dîšåbłęd !!]"},
        {"ui.play", "[!! Plåý !!]"},
        {"ui.pause", "[!! Påûšę !!]"},
        {"ui.open_file", "[!! Ôpęñ Fîłę !!]"},
        {"ui.settings", "[!! Šęttîñgš !!]"},
        {"ui.items_singular", "[!! %n îtęm !!]"},
        {"ui.items_plural", "[!! %n îtęmš !!]"},
    };
}

std::vector<LocaleDescriptor> LocalizationManager::availableLocales() const {
    return {
        {"system", "System Default", LayoutDirection::LeftToRight},
        {"en", "English", LayoutDirection::LeftToRight},
        {"de", "Deutsch (German)", LayoutDirection::LeftToRight},
        {"ar", "العربية (Arabic)", LayoutDirection::RightToLeft},
        {"pseudo", "Pseudo-Locale (Expanded)", LayoutDirection::LeftToRight},
    };
}

std::string LocalizationManager::effectiveLocale() const {
    if (selectedLocale_ == "system") {
        return catalogs_.contains(systemLocale_) ? systemLocale_ : "en";
    }
    return catalogs_.contains(selectedLocale_) ? selectedLocale_ : "en";
}

LayoutDirection LocalizationManager::effectiveDirection() const {
    return effectiveLocale() == "ar" ? LayoutDirection::RightToLeft : LayoutDirection::LeftToRight;
}

bool LocalizationManager::setSelectedLocale(std::string_view localeCode) {
    for (const auto& loc : availableLocales()) {
        if (loc.code == localeCode) {
            selectedLocale_ = std::string(localeCode);
            return true;
        }
    }
    return false;
}

void LocalizationManager::setSystemLocaleForTesting(std::string_view localeCode) {
    systemLocale_ = std::string(localeCode);
}

std::string LocalizationManager::translateErrorKey(std::string_view errorKey) const {
    return translateUi(errorKey, -1);
}

std::string LocalizationManager::translateUi(std::string_view key, int pluralCount) const {
    std::string lookupKey(key);
    if (pluralCount >= 0 && key == "ui.items") {
        lookupKey = (pluralCount == 1) ? "ui.items_singular" : "ui.items_plural";
    }

    const auto& loc = effectiveLocale();
    std::string text;
    if (const auto catIt = catalogs_.find(loc); catIt != catalogs_.end()) {
        if (const auto msgIt = catIt->second.find(lookupKey); msgIt != catIt->second.end()) {
            text = msgIt->second;
        }
    }
    if (text.empty()) {
        const auto& en = catalogs_.at("en");
        if (const auto msgIt = en.find(lookupKey); msgIt != en.end()) {
            text = msgIt->second;
        } else {
            text = std::string(key);
        }
    }
    if (pluralCount >= 0) {
        const auto pos = text.find("%n");
        if (pos != std::string::npos) {
            text.replace(pos, 2, std::to_string(pluralCount));
        }
    }
    return text;
}

std::string LocalizationManager::formatDuration(std::int64_t milliseconds) const {
    const std::int64_t totalSec = milliseconds < 0 ? 0 : milliseconds / 1000;
    const std::int64_t hours = totalSec / 3600;
    const std::int64_t minutes = (totalSec % 3600) / 60;
    const std::int64_t seconds = totalSec % 60;

    std::ostringstream oss;
    if (hours > 0) {
        oss << hours << ":" << std::setw(2) << std::setfill('0') << minutes << ":" << std::setw(2)
            << std::setfill('0') << seconds;
    } else {
        oss << minutes << ":" << std::setw(2) << std::setfill('0') << seconds;
    }
    return oss.str();
}

std::string LocalizationManager::formatFileSize(std::uint64_t bytes) const {
    const auto loc = effectiveLocale();
    const char decimalSep = (loc == "de") ? ',' : '.';
    const std::uint64_t mib = bytes / (1024ULL * 1024ULL);
    if (mib > 0) {
        const std::uint64_t tenths = ((bytes % (1024ULL * 1024ULL)) * 10ULL) / (1024ULL * 1024ULL);
        return std::to_string(mib) + decimalSep + std::to_string(tenths) + " MiB";
    }
    const std::uint64_t kib = bytes / 1024ULL;
    return std::to_string(kib) + " KiB";
}

std::string LocalizationManager::formatNumber(std::int64_t value) const {
    const auto loc = effectiveLocale();
    const char groupSep = (loc == "de") ? '.' : ',';
    return insertGrouping(std::to_string(value), groupSep);
}

std::string LocalizationManager::formatDate(int year, int month, int day) const {
    const auto loc = effectiveLocale();
    std::ostringstream oss;
    if (loc == "de") {
        oss << std::setw(2) << std::setfill('0') << day << "." << std::setw(2) << std::setfill('0')
            << month << "." << year;
    } else {
        oss << year << "-" << std::setw(2) << std::setfill('0') << month << "-" << std::setw(2)
            << std::setfill('0') << day;
    }
    return oss.str();
}

} // namespace aurora::app
