# Aurora Player — Qt Quick / libmpv Rendering Architecture

## 1. Pinned Versions & API Reference

- **Qt**: `6.12.1` (MSYS2 UCRT64: `qt6-base 6.12.1-2`, `qt6-declarative 6.12.1-1`)
- **libmpv**: `0.42.0` (Client API `2.6`, MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-mpv 0.42.0-2`)
- **Headers**: `<mpv/render.h>`, `<mpv/render_gl.h>` (included **only** inside `src/playback/mpv/`)

### Exact `libmpv` Render API Signatures (from installed `<mpv/render.h>` and `<mpv/render_gl.h>`)

```c
// Opaque render context handle
typedef struct mpv_render_context mpv_render_context;

// Parameter passing struct (arrays terminated by type == MPV_RENDER_PARAM_INVALID == 0)
typedef struct mpv_render_param {
    enum mpv_render_param_type type;
    void *data;
} mpv_render_param;

// API type string for OpenGL
#define MPV_RENDER_API_TYPE_OPENGL "opengl"

// OpenGL init & target structs (render_gl.h)
typedef struct mpv_opengl_init_params {
    void *(*get_proc_address)(void *ctx, const char *name);
    void *get_proc_address_ctx;
} mpv_opengl_init_params;

typedef struct mpv_opengl_fbo {
    int fbo;
    int w, h;
    int internal_format;
} mpv_opengl_fbo;

// Update callback signature
typedef void (*mpv_render_update_fn)(void *cb_ctx);

// Functions (render.h)
int mpv_render_context_create(mpv_render_context **res, mpv_handle *mpv,
                              mpv_render_param *params);

void mpv_render_context_set_update_callback(mpv_render_context *ctx,
                                            mpv_render_update_fn callback,
                                            void *callback_ctx);

uint64_t mpv_render_context_update(mpv_render_context *ctx);
// Bit flag returned by mpv_render_context_update():
//   MPV_RENDER_UPDATE_FRAME = 1 << 0

int mpv_render_context_render(mpv_render_context *ctx, mpv_render_param *params);

void mpv_render_context_report_swap(mpv_render_context *ctx);

void mpv_render_context_free(mpv_render_context *ctx);
```

### Parameter Types Used

- `MPV_RENDER_PARAM_API_TYPE` (`char*` = `MPV_RENDER_API_TYPE_OPENGL`)
- `MPV_RENDER_PARAM_OPENGL_INIT_PARAMS` (`mpv_opengl_init_params*`)
- `MPV_RENDER_PARAM_ADVANCED_CONTROL` (`int*`, optional; not required for basic `QQuickFramebufferObject` integration)
- `MPV_RENDER_PARAM_OPENGL_FBO` (`mpv_opengl_fbo*`)
- `MPV_RENDER_PARAM_FLIP_Y` (`int*`: `1` when rendering into Qt Quick `QOpenGLFramebufferObject` so Y matches QSG texture orientation, or `0` depending on FBO origin)
- `MPV_RENDER_PARAM_INVALID` (`0`, terminator)

## 2. Qt 6 RHI Defaults & OpenGL Enforcement

Qt 6 selects a platform-native RHI backend by default instead of OpenGL:

| Platform | Qt 6 Default RHI Backend | Aurora Slice 042 Configuration | Status |
|---|---|---|---|
| **Windows** | Direct3D 11 (`QSGRendererInterface::Direct3D11`) | Force `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)` before any `QQuickWindow` is created; fail fast with a clear diagnostic if `QSGRendererInterface::OpenGL` is unavailable | **Tested** (Windows 11, Intel Iris Xe OpenGL 4.6 under `QT_QPA_PLATFORM=windows`) |
| **macOS** | Metal (`QSGRendererInterface::Metal`) | Force `QSGRendererInterface::OpenGL` (requires CGL context) | **Untested** |
| **Linux (X11)** | OpenGL (`QSGRendererInterface::OpenGL`) | OpenGL (GLX/EGL); may require `MPV_RENDER_PARAM_X11_DISPLAY` for hwdec | **Untested** |
| **Linux (Wayland)** | OpenGL (`QSGRendererInterface::OpenGL`) | OpenGL (EGL); may require `MPV_RENDER_PARAM_WL_DISPLAY` for hwdec | **Untested** |
| **Android** | OpenGL ES / Vulkan | OpenGL ES 2.0+ via `QSGRendererInterface::OpenGL` | **Untested** |

### Platform Caveats

- **Windows**:
  - `QT_QPA_PLATFORM=offscreen` fails OpenGL context creation on this host because `opengl32sw.dll` is absent; interactive desktop and hardware-backed render smoke tests must run under `QT_QPA_PLATFORM=windows`.
  - Direct3D 11 native `mpv_render_context` (`MPV_RENDER_API_TYPE_D3D11`) is not used in Slice 042; forcing `QSGRendererInterface::OpenGL` provides a single cross-platform `QQuickFramebufferObject` path.
- **macOS (untested)**: Deprecated Apple OpenGL (`CGL`) works with `MPV_RENDER_API_TYPE_OPENGL`, but future Apple Silicon / Metal-only targets may require a native Metal/IOSurface bridge.
- **Linux X11 / Wayland (untested)**: Software/GLX/EGL rendering works with `get_proc_address`; zero-copy hardware decoding requires passing `MPV_RENDER_PARAM_X11_DISPLAY` or `MPV_RENDER_PARAM_WL_DISPLAY` at `mpv_render_context_create()` time.
- **Android (untested)**: Requires OpenGL ES 2.0+ and `eglGetProcAddress` fallback in `get_proc_address`.

## 3. Ownership, Threading & Lifecycle Contract

1. **Boundary Isolation**:
   - Only `src/playback/mpv/` includes `<mpv/render.h>` and `<mpv/render_gl.h>`.
   - `src/ui/bridge/` interacts exclusively with `aurora::playback::IVideoRenderer` (defined in `src/playback/interface/`).
   - QML (`VideoSurface` in `PlayerScreen.qml`) binds only to `PlaybackViewModel` and never references `mpv` or `IPlaybackEngine`.
2. **Engine Configuration**:
   - Headless tests keep `MpvEngineConfig{.vo = "null", .ao = "null"}`.
   - Video rendering uses `MpvEngineConfig{.vo = "libmpv", ...}`.
3. **Thread Discipline**:
   - `mpv_render_context_create()`, `mpv_render_context_update()`, `mpv_render_context_render()`, `mpv_render_context_report_swap()`, and `mpv_render_context_free()` are called **only on the Qt Quick Scene Graph render thread** while the window's OpenGL context is current.
   - The `mpv_render_update_fn` callback may fire on any internal `mpv` thread and **never** calls any `mpv_*` function; it invokes `QMetaObject::invokeMethod(item, "update", Qt::QueuedConnection)` (queued signal/slot) to schedule `QQuickFramebufferObject::Renderer::render()`.
4. **Creation & Destruction Order**:
   - `mpv_handle` is created and initialized (`mpv_create` + `mpv_initialize`) in `MpvEngine` **before** `mpv_render_context_create()` can run.
   - `mpv_render_context_free()` **must** run **before** `mpv_terminate_destroy()` in `MpvEngine::shutdown()`.
   - `MpvEngine::shutdown()` asserts (`assert(!videoRenderer->isInitialized())`) that the render context has already been destroyed before `mpv_terminate_destroy()` is invoked.
5. **Zero-Size Surfaces & Context Loss / Surface Loss**:
   - If the `VideoSurface` item has width `<= 0` or height `<= 0` (e.g., window minimized), `VideoSurfaceRenderer` skips `renderOpenGL()` **without** destroying the active `mpv_render_context`, so restoring or toggling fullscreen/resize reuses the single context (`contextsCreated == 1`).
   - On `QQuickWindow::sceneGraphInvalidated` (GPU reset, display sleep, context loss) or `VideoSurface::handleSurfaceLoss()`, `releaseOpenGL()` frees `mpv_render_context` and emits a non-modal `surfaceNotice` (`"notice.video.surface_lost_recovering"`). The next `synchronize()` recreates the context (`"notice.video.surface_recovered"`) or reports `"error.video.surface_lost"` without crashing. **Status**: simulated only (`FakeVideoRenderer` in `ui.render_lifecycle`); real GPU reset / display sleep not yet tested on hardware.
6. **Resource Accounting (`RenderResourceCounters`)**:
   - `IVideoRenderer::resourceCounters()` tracks `contextsCreated/Destroyed`, `framebuffersCreated/Destroyed`, and `texturesCreated/Destroyed` for both `MpvVideoRenderer` (windowed) and `FakeVideoRenderer` (headless).
   - `MpvEngine::shutdown()` enforces `resourceCounters().assertAllZero("MpvEngine::shutdown")` (debug assertion + release `std::cerr` error log).

## 4. Known Issues & Platform Status (Slice 043)

- **Windows 11 (`QT_QPA_PLATFORM=windows`, Intel Iris Xe OpenGL 4.6)**: **Tested** (`ui.render_smoke`, `ui.render_stress` 500 resize/fullscreen toggles with `contextsCreated=1`, `activeContexts=0`, `activeFbos=0`). `QT_QPA_PLATFORM=offscreen` has no OpenGL (`opengl32sw.dll` absent).
- **Linux (`ubuntu-24.04` CI, `QT_QPA_PLATFORM=offscreen`)**: Headless `ui.render_lifecycle` runs under ASan + TSan; windowed OpenGL (`ui.render_smoke`, `ui.render_stress`) is **untested / excluded** (`-LE needs-hw`) on headless runners without an interactive GPU/display session.
- **macOS / Linux X11 / Linux Wayland / Android windowed rendering**: **Untested**.
