# WinUI3Style

A WinUI 3 `QStyle` for Qt Widgets (Qt 6.5+, with Qt 5.12 fallback), modeled after Windows App SDK 2.4. It styles stock Qt widgets without QSS stylesheet: painting, state animations, light/dark themes, system accent colors, Standard/Compact density, Fluent glyphs, and Windows Mica/Acrylic backdrops.

[![Live 60 fps Light/Dark demo: stock Qt widgets driven by real mouse and keyboard input](https://github.com/JulienMaille/WinUI3Style/releases/download/v0.4/winui3style-widgets-live.webp)](https://github.com/JulienMaille/WinUI3Style/releases/download/v0.4/winui3style-widgets-live.mp4)

Below the dark and light mode captured with Mica enabled:
![WinUI3Style gallery, light theme](https://github.com/JulienMaille/WinUI3Style/releases/download/v0.4/hero-gallery-light.png)
![WinUI3Style gallery, dark theme](https://github.com/JulienMaille/WinUI3Style/releases/download/v0.4/hero-gallery-dark.png)

> **Work in progress** Control parity is tracked in [docs/coverage.md](docs/coverage.md); see [tools/poc/README.md](tools/poc/README.md) for the portable Windows x64 gallery package.

## Usage

### As a Qt style plugin

Deploy the `qwinui3style` plugin (`qwinui3style.dll` on Windows) into Qt's `styles/` plugin directory. Launch any Qt Widgets app with `-style winui3` or `-style winui3compact`, or load it in code:

```cpp
QApplication::setStyle(QStyleFactory::create(QStringLiteral("winui3")));
```

### From CMake

When included via `add_subdirectory()` or `FetchContent`, tests and the gallery default to `OFF`:

```cmake
add_subdirectory(third_party/WinUI3Style)
target_link_libraries(app PRIVATE WinUI3::Widgets)
```

## Performance

WinUI3Style is measured against Qt's Fusion style with the opt-in render benchmark
(`tests/benchmarks/render_benchmark.cpp`). Standing ratios on Linux offscreen (lower is better,
1.0 = Fusion):

| Scene | WinUI3Style / Fusion (p50) |
|---|---:|
| Dense chrome (48 toolbar actions, 16 tabs, 48 buttons) | ~1.1–1.2× |
| Rich surface (toolbar + tabs + scrolling table) | ~0.9× |
| List / tree / table views, 10 000 rows | ~0.7–1.3× |
| Single button panel paint | ~1.8× (an order of magnitude before the resting panel raster cache) |

Known platform gap: on Windows with Qt 6.8.3 the rich-surface scene measures ~1.8× Fusion
(Qt 6.12.1 measures ~0.8×), a Qt 6.8 raster characteristic queued for optimization. The
Windows perf-budget step therefore carries a standing 2.0 ceiling for that scene only.

CI enforces a budget ceiling, not a baseline: the `perf-budget` steps at the end of the
linux-gcc and windows-msvc jobs fail only when a gated scene exceeds 1.5× Fusion's p50 on the
same runner, so real paint regressions are caught without gating on runner noise. Run the
comparison locally:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DWINUI_ENABLE_TESTS=OFF \
  -DWINUI3STYLE_BUILD_DEMO=OFF -DWINUI3STYLE_BUILD_BENCHMARKS=ON
cmake --build build --target winui3style_render_benchmark
QT_QPA_PLATFORM=offscreen python3 tools/perf_compare.py \
  --binary build/tests/benchmarks/winui3style_render_benchmark --report-only
```

To compare the Windows Mica backdrop against no backdrop, run the same
comparison on a live desktop (the scenes render to a `QImage`, so the p50 is
the client paint cost in each mode; DWM's own backdrop sampling is not on the
client's clock):

```sh
QT_QPA_PLATFORM=windows python3 tools/perf_compare.py \
  --binary build/tests/benchmarks/winui3style_render_benchmark --compare-backdrop
```

The mica run must report `backdrop-effective=composited`; on any other
platform (or offscreen) it reports the opaque `painted` fallback instead, and
the comparison refuses to present those numbers as a DWM backdrop measurement.

## Widget variants and density

Variants are configured on stock widgets via dynamic properties (in C++ or Qt Designer's Property Editor):

| Property | Applies to | Values / behavior |
|----------|------------|-------------------|
| `winuiToggleSwitch` | `QCheckBox` | Renders as a ToggleSwitch (`winuiOnText` / `winuiOffText` optional) |
| `winuiControlRole` | Buttons | `standard`, `accent`, `subtle`, `navigation`, `destructive` |
| `winuiVerticalSpinButtons` | `QSpinBox`, `QDoubleSpinBox` | `true` for stacked spin buttons (default is inline) |
| `winuiSettingsCard` | `QFrame`, `QGroupBox` | Styles as a SettingsCard (`winuiSettingsCardExpansion=true` on child, `winuiSettingsCardExpanded` for state) |
| `winuiNavigationView` | Item views | Styles as a NavigationView |
| `winuiContentDialog` | `QDialog` | ContentDialog surface and motion (automatic for `QMessageBox`) |
| `winuiBackdrop` | Top-level window | `none`, `mica`, `mica-alt`, `acrylic` (Windows) |
| `winuiSurface` | Client widgets | `content` or `layer` over a native backdrop |
| `winuiDensity` | Any widget / container | `standard` or `compact` (inherited) |

Global density defaults to Standard for `winui3` and Compact for `winui3compact`, and can be switched at runtime via `style()->setProperty("densityMode", 1)`.

Minimal one-widget-per-file Designer examples live in [`examples/designer-ui/`](examples/designer-ui/README.md): copy the widget and its dynamic property into your form — no promoted custom widgets or stylesheets needed.

### System backdrop (Mica / Acrylic)

Ask for a backdrop on a **top-level window** with the `winuiBackdrop` dynamic property (the same property can be set in Designer's Property Editor, or in C++ via `WinUI3::applyBackdrop(window, WinUI3::Backdrop::Mica)`):

```cpp
window->setProperty("winuiBackdrop", QStringLiteral("mica"));
// later: restores the opaque surface
window->setProperty("winuiBackdrop", QStringLiteral("none"));
```

| Value | Material |
|-------|----------|
| `mica` | Mica (`DWMSBT_MAINWINDOW`) |
| `mica-alt` | Mica Alt (`DWMSBT_TABBEDWINDOW`) |
| `acrylic` | Desktop Acrylic (`DWMSBT_TRANSIENTWINDOW`) |
| `none` | No backdrop; the window's original opaque surface is restored |

Notes:

- Windows 11 with DWM composition only. On other platforms the request is a safe no-op, and if DWM refuses the material the window keeps its opaque painted surface — never a transparent hole.
- The property can be toggled at runtime; reapplying the same value is idempotent, and `none` restores the remembered opaque attributes.
- What Mica looks like is up to Windows, not the style: DWM tints the material from a blurred sample of the **wallpaper**. A flat or dark wallpaper therefore reads as a barely visible tint (slightly bluish/grey), while a colourful wallpaper shows the soft gradients in the Gallery screenshots above. A faint, flat tint on a plain wallpaper is the correct result, not a missing effect — try a colourful wallpaper, or `acrylic`, if you want to confirm the material is live.
- Content surfaces (cards, panes, editors) still paint their veiled fills over the material, as in WinUI; only the bare window chrome shows Mica directly, so most of a dense window will rightly look near-opaque.

## Build and test

### Windows (MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.9.2/msvc2022_64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Linux / macOS

Windows-only features (Mica/Acrylic backdrops, system appearance watcher, native compositor tests) compile out elsewhere:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure -LE native
```

Pass `-DWINUI_ENABLE_TESTS=OFF` or `-DWINUI3STYLE_BUILD_DEMO=OFF` to omit tests or `winui3style_gallery`. See [docs/METHODOLOGY.md](docs/METHODOLOGY.md) for the visual verification workflow and [docs/coverage.md](docs/coverage.md) for supported controls.
