#include "aurora/app/OnboardingModel.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 145: Skippable onboarding and in-app help never block playback", "[onboarding]") {
    SECTION("skip at step 0 dismisses onboarding and persists") {
        OnboardingModel model;
        REQUIRE(model.isVisible());
        REQUIRE(model.currentStep() == 0);

        model.skip();
        REQUIRE_FALSE(model.isVisible());
        REQUIRE(model.isSkipped());
        REQUIRE(model.isCompleted());

        model.reset();
        REQUIRE(model.isVisible());
        REQUIRE(model.currentStep() == 0);
    }

    SECTION("stepping through all 3 steps completes onboarding") {
        OnboardingModel model;
        model.nextStep();
        REQUIRE(model.currentStep() == 1);
        model.nextStep();
        REQUIRE(model.currentStep() == 2);
        model.nextStep();
        REQUIRE_FALSE(model.isVisible());
        REQUIRE(model.isCompleted());
    }

    SECTION("opening media during onboarding immediately unblocks playback") {
        OnboardingModel model;
        REQUIRE(model.isVisible());
        model.onMediaOpenedDuringOnboarding();
        REQUIRE_FALSE(model.isVisible());
        REQUIRE(model.isCompleted());
    }

    SECTION("in-app help sections and bundled whats new are offline") {
        OnboardingModel model;
        REQUIRE(model.helpSections().size() == 3);
        REQUIRE(model.bundledWhatsNew().find("offline") != std::string::npos);
    }
}
