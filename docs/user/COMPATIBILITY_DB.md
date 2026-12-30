# Compatibility Feedback & Anonymized Database Format (Slice 158)

## 1. Privacy-First Reporting Flow

- Triggered **only** by explicit user action ("Report a playback problem").
- `CompatReportBuilder` generates a local, redacted bundle and displays a preview + diff of removed fields before allowing the user to **Save to file**, **Copy to clipboard**, or **Open prefilled issue form**.
- Zero automatic transmission and zero background telemetry.

## 2. Anonymized Compatibility Database Schema

Maintainers curate verified compatibility reports into a static anonymized table:

```json
{
  "schema_version": 1,
  "entries": [
    {
      "os": "Windows 11 24H2",
      "gpu_vendor": "NVIDIA / AMD / Intel",
      "container": "mkv",
      "codec": "av1",
      "hwdec": "d3d11va",
      "status": "supported",
      "notes": "Verified with hardware decode"
    }
  ]
}
```
