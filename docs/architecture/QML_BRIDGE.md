# QML ↔ Application Bridge — Aurora Player *(Provisional Codename)*

## 1. Boundary Rules

- **Allowed in `src/ui/bridge/`**: Narrow `QObject` view models (`PlaybackViewModel`, `AppViewModel`) registered under versioned QML URI `Aurora.Ui 1.0` (`QML_ELEMENT`).
- **Forbidden in `src/ui/`**: `IPlaybackEngine`, `src/playback/` headers, `libmpv` headers, `sqlite3`, and OS platform APIs.
- **What crosses the boundary**:
  - **Properties (`Q_PROPERTY` + `NOTIFY`)**: Primitive/value types (`QString`, `qint64`, `double`, `bool`) representing UI state.
  - **Intents (`Q_INVOKABLE`)**: User actions (`play()`, `pause()`, `stop()`, `seekAbsoluteMs()`, `navigateTo()`).
  - **Errors**: Only user-safe, translatable `errorMessageKey` strings cross into QML — never raw user file paths, URLs, or credentials.

## 2. Threading & Ownership

- All `QObject` property writes and `NOTIFY` signal emissions occur **exclusively on the Qt UI Thread**, marshalled via `IDispatcher` and guarded in debug builds by `AURORA_ASSERT_THREAD_AFFINITY`.
- View models are owned by the C++ application/composition lifetime (or QML parent when instantiated in QML) and never own `IPlaybackEngine` directly.
