# HDR & Color Pipeline Architecture

## Scope

Aurora Player supports **SDR output by default** with validated HDR10 and HLG detection and SDR tone-mapping via `libmpv` (`0.42.0`). Dolby Vision is handled only when a compatible SDR/HDR10 base layer is present.

## Source Color Metadata

- **Primaries**: `bt.2020` (HDR) vs `bt.709` (SDR).
- **Transfer (`gamma`)**: `pq` (`smpte-st-2084`, HDR10), `hlg` (`arib-std-b67`), `bt.1886` (SDR).
- **Color Range (`colorlevels`)**: `limited` (16–235) vs `full` (0–255).

## Default Safe Policy

- **Setting**: `HDR / Tone Mapping` (`Auto` | `Force SDR tone-map`).
- On non-HDR displays or when `Force SDR tone-map` is selected:
  - `tone-mapping=bt.2446a` (with `hdr-compute-peak=auto`)
  - `target-colorspace-hint=no`
- Color range mismatch guard: preserves `limited` vs `full` signaling so SDR content is neither washed out nor black-crushed.
- **No unsupported HDR passthrough claims** are made until verified on physical HDR hardware in `docs/qa/HDR_MATRIX.md`.
