# HDR & Color Test Matrix

| Display | OS | GPU | File | Output Path | Result | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| SDR Monitor (100% sRGB) | Windows 11 | Local | `hdr10_sample.mkv` (PQ / bt.2020) | Qt OpenGL + libmpv `bt.2446a` | `BLOCKED` | Pending manual visual inspection on SDR & HDR monitors. |
| HDR10 Monitor | Windows 11 | Local | `hdr10_sample.mkv` (PQ / bt.2020) | Qt OpenGL + libmpv | `BLOCKED` | Pending physical HDR display verification. |
| Headless Offscreen | Linux CI | SwiftShader/llvmpipe | `h264_aac.mp4` (`bt.709` / `limited`) | `vo=null` | `PASS` (unit/pipeline) | Automated metadata & option validation in `playback.hdr_color`. |
