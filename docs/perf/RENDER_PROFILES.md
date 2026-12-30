# Render Quality Profiles (Slice 177)

## Verified mpv 0.42 Options (`mpv --list-options`)

| Option | Type / Choices | Fast | Balanced (Default) | Quality |
|---|---|---|---|---|
| `scale` | Choices (`bilinear`, `spline36`, `ewa_lanczossharp`, ...) | `bilinear` | `spline36` | `ewa_lanczossharp` |
| `cscale` | Choices (`bilinear`, `mitchell`, ...) | `bilinear` | `bilinear` | `mitchell` |
| `dscale` | Choices (`bilinear`, `hermite`, ...) | `bilinear` | `hermite` | `hermite` |
| `deband` | Flag (`yes` / `no`) | `no` | `no` | `yes` |
| `interpolation` | Flag (`yes` / `no`) | `no` | `no` | `yes` |
| `tscale` | Choices (`oversample`, ...) | — | — | `oversample` |

## Capability Gating

- `RenderCapabilities::customScalers`: omits `scale`/`cscale`/`dscale` when render backend does not expose scaler selection.
- `RenderCapabilities::deband`: omits `deband` when unsupported.
- `RenderCapabilities::interpolation`: omits `interpolation`/`tscale` when unsupported.

## Notes & Interactive Hardware Measurement Status

- `Balanced` is selected as the default profile because it avoids debanding and frame interpolation overhead while using `spline36`/`hermite` scaling without requiring high-end GPU shader bandwidth.
- Windowed real-GPU frame-time and dropped-frame measurements on this PC (`needs-hw;interactive-session-only`): **not run in headless batch** (tracked for interactive QA).
