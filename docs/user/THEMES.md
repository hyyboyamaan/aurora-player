# User Themes, Accent Colors & Density (Slice 176)

User themes are **data-only JSON** files (`version: 1`, `<= 16 KiB`) that override design tokens without scripts, QML, URLs, or external fonts. High-Contrast mode can never be overridden.

## Example Theme (`midnight-blue.aurora-theme.json`)

```json
{
  "version": 1,
  "name": "Midnight Blue",
  "accent": "#60A5FA",
  "surface": "#0F172A",
  "surfaceVariant": "#1E293B",
  "onSurface": "#F8FAFC",
  "density": "comfortable"
}
```

- `density`: `"compact"` (`0.8x`), `"comfortable"` (`1.0x`), `"spacious"` (`1.25x`).
- `onSurface` vs `surface` contrast must meet WCAG AA (`>= 4.5:1`).
