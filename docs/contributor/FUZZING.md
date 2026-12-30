# Fuzzing App-Owned Parsers (Slice 132)

> [!IMPORTANT]
> Aurora Player fuzzes **only app-owned parsers and validators**. Third-party engine/codec internals (`libmpv`, `FFmpeg`) are NOT fuzzed here; upstream vulnerabilities in codecs/demuxers are tracked via Slice 142 and fixed by rapid dependency updates.

## Covered Targets (`tests/fuzz/fuzz_targets.cpp`)

1. M3U/M3U8 playlist parser (`M3uPlaylistCodec::importM3u`)
2. Playlist JSON deserializer (`deserializePlaylistFromJson`)
3. Plugin manifest JSON parser (`parsePluginManifest`)
4. Central path validator (`validateSafePath`)
5. Central URL validator (`validateSafeUrl`)
6. Archive entry validator (`validateArchiveEntry`)
7. Plugin IPC frame decoder (`decodeIpcFrame`)
8. Redaction scanner (`redactSensitiveText`)

## Running Locally & in Linux CI

- **Windows / MinGW smoke corpus** (runs everywhere):
  ```powershell
  ctest --preset dev-debug -R "^security\.fuzz_smoke$" --output-on-failure
  ```
- **Linux Clang libFuzzer + ASan/UBSan** (`cmake --preset fuzz`):
  ```bash
  cmake --preset fuzz -DCMAKE_CXX_COMPILER=clang++
  cmake --build --preset fuzz
  ctest --preset fuzz --output-on-failure
  ```
  In CI, a bounded `60 s` libFuzzer run (`-max_total_time=60 -dict=tests/fuzz/dictionaries/aurora.dict`) can be executed per target, and any crasher input is added directly to `tests/fuzz/fuzz_targets.cpp` as a permanent regression case.
