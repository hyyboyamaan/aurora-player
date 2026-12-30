#pragma once

#include <string>
#include <vector>

namespace aurora::app {

struct OnboardingStep final {
    int index{0};
    std::string title;
    std::string body;
};

struct HelpSection final {
    std::string title;
    std::string summary;
};

class OnboardingModel final {
  public:
    OnboardingModel();

    [[nodiscard]] bool isVisible() const noexcept {
        return !completed_ && !skipped_;
    }
    [[nodiscard]] bool isCompleted() const noexcept {
        return completed_;
    }
    [[nodiscard]] bool isSkipped() const noexcept {
        return skipped_;
    }
    [[nodiscard]] int currentStep() const noexcept {
        return currentStep_;
    }
    [[nodiscard]] static constexpr int totalSteps() noexcept {
        return 3;
    }

    [[nodiscard]] const std::vector<OnboardingStep>& steps() const noexcept {
        return steps_;
    }
    [[nodiscard]] std::vector<HelpSection> helpSections() const;
    [[nodiscard]] std::string bundledWhatsNew() const;

    void nextStep();
    void previousStep();
    void skip();
    void onMediaOpenedDuringOnboarding();
    void reset();

    void loadPersistedCompleted(bool completed) noexcept {
        completed_ = completed;
    }

  private:
    bool completed_{false};
    bool skipped_{false};
    int currentStep_{0};
    std::vector<OnboardingStep> steps_;
};

} // namespace aurora::app
