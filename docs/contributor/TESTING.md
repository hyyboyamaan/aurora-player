# Testing Guide — Aurora Player *(Provisional Codename)*

## 1. Core Test Rules

- **No real-time sleeps in unit/contract tests**: Time-dependent logic must use `aurora::tests::playback::FakeClock` (`tests/playback/support/TestClock.hpp`) or an injected clock abstraction.
- **No copyrighted media files**: Never commit `.mp4`, `.mkv`, `.mp3`, etc. Use `MockEngine` for unit/contract tests or generate synthetic streams at test time for adapter integration tests.
- **Headless domain & contract tests**: `aurora_core_tests` runs without Qt GUI or `libmpv`.

## 2. Adding a New Engine to `EngineContractTests`

Every `IPlaybackEngine` implementation (including the `libmpv` adapter in Slice 031) must pass `aurora::tests::playback::runEngineContractSuite(...)` defined in [`tests/playback/contract/EngineContractTests.hpp`](../../tests/playback/contract/EngineContractTests.hpp):

1. Provide an `EngineContractConfig`:
   - `createEngine`: factory returning `std::unique_ptr<IPlaybackEngine>`.
   - `validLocator`: a valid `MediaLocator` for the engine under test (e.g., synthetic generated file for `libmpv`).
   - `driveLoadToReady`: optional hook that drives async load completion if the engine does not transition synchronously.
2. Call `runEngineContractSuite(cfg)` inside a Catch2 `TEST_CASE` tagged `[engine_contract]`.
3. Run via CTest:
   ```sh
   ctest --preset dev-debug -R engine_contract
   ```
