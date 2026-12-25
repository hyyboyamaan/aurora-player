# Linux Packaging & Desktop Integration (Slice 077)

- **Primary Format**: Flatpak (`packaging/linux/org.example.aurora.yml`, ADR-0017).
- **Runtime Dependencies**: Qt 6 (`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `OpenGL`, `Svg`), `libmpv` `0.42.0`, `FFmpeg`, Mesa/Vulkan/VA-API drivers, PipeWire/PulseAudio.
- **Known Issues / Quirks**:
  - Hardware decode (`vaapi`/`vdpau`) depends on host Mesa/GPU runtime extensions inside Flatpak.
  - Wayland fractional scaling & `QQuickFramebufferObject` OpenGL context sharing require `QT_QPA_PLATFORM=wayland` or `xcb` fallback.
