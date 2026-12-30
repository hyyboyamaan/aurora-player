#include "aurora/app/OnboardingModel.hpp"

namespace aurora::app {

OnboardingModel::OnboardingModel() {
    steps_ = {
        {0, "Open Your Media",
         "Open local files, folders, or drag-and-drop media directly into Aurora Player."},
        {1, "Controls & Shortcuts",
         "Use Space to play/pause, Left/Right to seek, F for fullscreen, and ? for all shortcuts."},
        {2, "Private & Offline by Default",
         "Your library, history, and settings stay on your device. Zero telemetry, zero ads, zero "
         "accounts."},
    };
}

void OnboardingModel::nextStep() {
    if (currentStep_ + 1 < totalSteps()) {
        ++currentStep_;
    } else {
        completed_ = true;
    }
}

void OnboardingModel::previousStep() {
    if (currentStep_ > 0) {
        --currentStep_;
    }
}

void OnboardingModel::skip() {
    skipped_ = true;
    completed_ = true;
}

void OnboardingModel::onMediaOpenedDuringOnboarding() {
    // Onboarding must never block local playback.
    completed_ = true;
}

void OnboardingModel::reset() {
    completed_ = false;
    skipped_ = false;
    currentStep_ = 0;
}

std::vector<HelpSection> OnboardingModel::helpSections() const {
    return {
        {"Keyboard Shortcuts", "Generated from ActionRegistry (Space Play/Pause, Left/Right Seek, "
                               "M Mute, F Fullscreen, Esc Exit)."},
        {"File Access & Permissions", "Uses OS-native file pickers (Android SAF, macOS "
                                      "Security-Scoped Bookmarks, Linux XDG Portals)."},
        {"Local Documentation", "Full manual available offline under docs/user/ (Quick Start, "
                                "Subtitles, Audio, Troubleshooting)."},
    };
}

std::string OnboardingModel::bundledWhatsNew() const {
    return "Aurora Player MVP: offline local playback, hardware-accelerated rendering, library "
           "search, "
           "accessibility & TV navigation, and sandboxed optional plugins (disabled by default).";
}

} // namespace aurora::app
