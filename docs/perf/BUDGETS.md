# Memory and Cache Budgets (Slice 139)

## 1. Per-Platform Ceilings (`PlatformMemoryBudgets::defaults`)

| Cache / Queue | Desktop Default | Low-RAM Mobile Default | Enforcement |
|---|---:|---:|---|
| Thumbnail Cache | `64 MiB` | `16 MiB` | `BoundedLruByteCache` + disk cap |
| Metadata Cache | `16 MiB` | `4 MiB` | `BoundedLruByteCache` |
| Scan Queue | `10,000` items | `2,000` items | Bounded batch queue |
| Engine Demux Cache | `64 MiB` | `16 MiB` | `demuxer-max-bytes` property |
| Log Buffer | `4 MiB` | `1 MiB` | `RotatingJsonFileLogger` rotation |
| UI Image Cache | `32 MiB` | `8 MiB` | `QQuickImageProvider` / `sourceSize` |
| Event Queue | `2,048` items | `512` items | Bounded dispatcher queue |

## 2. OS Memory Pressure (`onTrimMemory`)

- `TrimLevel::Moderate`: Shrinks registered caches to `50%` of budget.
- `TrimLevel::Background`: Shrinks registered caches to `25%` of budget.
- `TrimLevel::Critical`: Evicts caches to `0` bytes.
- Debug builds assert `currentBytes <= budgetBytes` on every `BoundedLruByteCache::put` and `MemoryBudgetManager::updateUsage`.
