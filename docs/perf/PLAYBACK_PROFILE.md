# Playback Profiling & Evidence-Based Tuning (Slice 138)

> **Banner:** measurements, not marketing

## 1. Measured Baseline

- **Benchmark (`tools/benchmarks/run.py --all --reps 2` at `ebbb34c`):**
  - `playback_seek_and_open` (`app.seek` + `app.playback_transport`): `191.21 ms` median.
- **Integration & Contract Verification:**
  - `playback.mpv_integration` (real MP4/MKV/FLAC seeks + `Ended -> Playing`)
  - `playback.hwdec_fallback` & `playback.protocols`

## 2. Evaluated Engine Options (One Variable Policy)

| Option | Decision | Rationale |
|---|---|---|
| `hwdec=auto-safe` | **Accepted** | Safe HW decode with automatic software fallback on driver/codec failure (Slice 102/103) |
| `vo=libmpv` | **Accepted** | Zero-copy Qt Quick RHI render integration without external window embedding |
| `cache-secs` / `demuxer-max-bytes` | **Bounded** | Bounded demuxer readahead prevents OOM on low-RAM targets (Slice 139) while avoiding starvation on HLS/HTTP streams (Slice 112) |
| Speculative `video-sync` / `framedrop` overrides | **Rejected (pending HW matrix)** | No tuning adopted without paired dropped-frame + A/V sync drift measurements on target hardware |

## 3. Hardware Matrix (Manual Sign-Off)

| Resolution / Codec / Decode | Target FPS | Status |
|---|---|---|
| 1080p H.264 (HW/SW) | 24 / 30 / 60 | Covered in headless fixture smoke; full GPU frame-pacing manual |
| 4K HEVC / AV1 / VP9 (HW/SW) | 24 / 30 / 60 | Pending physical reference hardware measurement |
