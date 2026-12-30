# Build Reproducibility & Verification (Slice 151)

## 1. Controls Applied

- **Pinned Toolchain & Dependencies:** All C++/Qt/libmpv/libplacebo/CI Action dependencies are pinned by exact version and SHA-256 / commit SHA (`tools/scripts/check-pins.py`, `verify-action-pins.py`).
- **Timestamp Normalization:** Set `SOURCE_DATE_EPOCH` in release builds and deterministic archive flags (`--sort=name --mtime=@$SOURCE_DATE_EPOCH --numeric-owner`).
- **Path Prefix Mapping:** Pass `-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.` so build directory paths do not leak into debug symbols or assertions.

## 2. Known Platform-Inherent Differences

| Artifact / Platform | Difference Source | Classification |
|---|---|---|
| Linux binary (`aurora_desktop`) | Fixed via `-ffile-prefix-map` + `SOURCE_DATE_EPOCH` | **Reproducible** |
| Windows PE / Authenticode | PE COFF timestamp / Authenticode signature block | **Platform-inherent (strip/compare unsigned)** |
| macOS `.app` / Notarization | Code-signing & notarization ticket | **Platform-inherent** |

## 3. Verification

```bash
bash tools/release/repro-check.sh
```
