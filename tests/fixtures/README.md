# tests/fixtures/

- **Purpose**: Test fixture manifests, synthetic metadata, and deterministic generator inputs only.
- **Allowed Dependencies**: Standard scripting / `ffmpeg` `lavfi` test-data generators.
- **Owner Role**: Quality & Test Maintainer.

## Licensing & Policy

- **100% Synthetic**: All media and subtitle fixtures listed in [`manifest.json`](manifest.json) are generated deterministically at build/test time by [`tools/fixtures/generate.py`](../../tools/fixtures/generate.py) using `ffmpeg` `lavfi` sources (`testsrc2`, `sine`, `smptebars`) and synthetic text payloads.
- **Zero Third-Party Content**: No copyrighted, scraped, or third-party media files are used or committed to this repository.
- **Build-Dir Only**: Fixtures are generated into `build/fixtures/` (never into the source tree).

## Usage

```sh
python3 tools/fixtures/generate.py --out build/fixtures
python3 tools/fixtures/verify.py --out build/fixtures
```
