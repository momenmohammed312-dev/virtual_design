# Virtual Design — Offline Silk-Screen Prepress Studio

<div dir="rtl">

**Virtual Design** محطة عمل مكتبية لتجهيز ما قبل طباعة السلك سكرين، تعمل **100% بدون إنترنت**. تستورد التصميم، تفصل الألوان Spot، تتيح تنظيف الأقنعة بالفرشاة، ثم تُخرج أفلام PDF أحادية **1-bit** بمقاس فيزيائي دقيق وعلامات تسجيل Vector — بواجهة عربية RTL أصلية وإنجليزية.

</div>

Virtual Design is a desktop prepress workstation for silk-screen print shops. It imports artwork, separates spot inks, lets operators clean plates by hand, and exports 1-bit film PDFs at exact physical size with vector registration marks.

> **Status:** M1 vertical slice in active development. Job setup, artwork import/preview, and the native film-export path are working today. The separation/plate-view UI is the next slice (`W9b`). The M1 gate (10 reference designs, 3 print shops, measured performance) has not been passed yet.

## What works today

| Capability | State | Where |
|---|---|---|
| Job template: 10 sheet presets + custom 100–2000 mm + ratio lock | ✅ v2 UI | `lib/v2/features/job_setup` |
| Artwork import (PNG / JPEG / TIFF / BMP) with RGBA8 preview | ✅ v2 UI + native core | `lib/v2/features/artwork`, `native/.../image` |
| Arabic RTL and English UI, generated l10n | ✅ v2 UI | `lib/v2/l10n` |
| ICC colour management (sRGB / CMYK / Lab) and CIEDE2000 | ✅ native core | `native/.../color` |
| Deterministic K-Means++ separation in Lab, white policy, fabric knockout | ✅ native core | `native/.../separation` |
| Plate store: 256×256 delta tiles, brush/eraser, undo/redo | ✅ native core | `native/.../mask` |
| Exact mm ↔ px ↔ pt geometry and vector registration marks | ✅ native core | `native/.../print` |
| 1-bit `DeviceGray` film PDF, CCITT G4, film polarity | ✅ native core + CLI | `native/.../pdf` |
| Separation/plate-view screen | ✅ v2 UI | `lib/v2` |
| Threshold / despeckle / morphology | ✅ native core | `native/.../raster` |
| Halftone, white underbase, trapping | ⛔ M2 | — |
| Project persistence (`.vdproj`) | ⛔ M2 | — |
| Measured performance on the reference machine | ⛔ W10 | — |

## Architecture

```text
┌──────────────────────────────────────────────────────┐
│ Flutter desktop UI                                   │
│   v2: Riverpod 3.x, Arabic RTL first                 │
│   v1: GetX legacy, kept running during migration     │
└───────────────────────┬──────────────────────────────┘
                        │ Dart FFI · stable C ABI v2
┌───────────────────────▼──────────────────────────────┐
│ PrepressCore · C++20                                 │
│   image decode · ICC/Lab · separation · plate store  │
│   print geometry · 1-bit film PDF                    │
└──────────────────────────────────────────────────────┘
```

- **In-process, offline.** The v2 product path has no Python, HTTP server, or subprocess bridge. The native library is loaded through Dart FFI.
- **Reference oracle only.** `python/` contains the v1 reference implementation used to compare golden outputs during migration. It is not shipped and is never called by the v2 UI.
- **Canonical mask polarity.** Every internal mask uses `Ink = 255` / `Empty = 0`. The only flip to film polarity (`Ink = 0`) happens inside `IPdfWriter`.
- **Arabic first.** All v2 strings go through `AppLocalizations`; dimensions keep Western digits for film headers, while the UI text is RTL.

## Repository layout

```text
lib/
├─ v2/                     # Riverpod UI, independent entrypoint
│  ├─ app/                 # theme, locale, app shell
│  ├─ core/                # formatting and l10n helpers
│  ├─ features/            # job_setup, artwork
│  └─ l10n/                # ARB files + generated V2Localizations
├─ core/native/            # Dart FFI bridge to PrepressCore
└─ ...                     # v1 GetX code, frozen during migration

native/prepress_core/
├─ include/prepress_c_api.h  # single source of truth for C ABI v2
├─ src/                      # C++20 core modules
└─ tests/                    # CTest suites

python/                      # reference oracle only — not shipped
tool/                        # build and verification scripts
planning/                    # v2 blueprint
VD/                          # project SOPs, issues and integration rules
test/                        # Flutter/Dart tests
```

## Build and run (Windows)

### Prerequisites

- Windows 10/11 x64
- Flutter **3.44.x** with Desktop support (Dart 3.12.x)
- Visual Studio 2022 with the **Desktop development with C++** workload and CMake tools
- `vcpkg` with the manifest dependencies restored (OpenCV 4.14, LittleCMS 2.19, libharu 2.4.6; `x64-windows-static-md`)
- For regenerating FFI bindings only: `libclang` (the repo can fetch it with `tool/setup_llvm.ps1`)

The native build script never downloads dependencies and never touches the network.

### Build the native core

```powershell
flutter pub get
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
```

`build_native.ps1` locates CMake (including the copy bundled with Visual Studio), builds `prepress_core.dll`, runs the ABI selftest, and copies the DLL next to an existing Flutter Windows runner.

### Run the v2 UI

```powershell
flutter run -d windows -t lib/v2/main_v2.dart
```

The v2 entrypoint is intentionally independent: v1 (`lib/main.dart`) keeps its existing GetX routes until each screen is migrated and accepted.

### Run the legacy v1 UI

```powershell
flutter run -d windows
```

v1 still uses its Python bridge. It is a migration reference, not the v2 product path.

### Build a release binary

```powershell
flutter build windows -t lib/v2/main_v2.dart
# build\windows\x64\runner\Release\virtual_design.exe
```

## Verification

```powershell
flutter analyze
flutter test
ctest --test-dir native\prepress_core\build -C Release --output-on-failure
```

Current evidence (2026-12-08):

| Gate | Result |
|---|---|
| `flutter analyze` | ✅ No issues found |
| `flutter test` | ✅ 63 passed, 2 skipped (v1 quarantine) |
| v2 UI tests (`flutter test test/v2`) | ✅ 33 passed |
| FFI smoke tests | ✅ 11 passed |
| `prepress_cli --selftest` | ✅ 61/61 — `SELFTEST PASSED` |
| CTest | ✅ 6/6 suites · colour 54, separation 52, mask 69, geometry 83, PDF 44 |
| Windows v2 build | ✅ `build\windows\x64\runner\Release\virtual_design.exe` |

No performance number is claimed yet. All budgets remain estimates until `prepress_bench` runs on the reference machine (`i5-6300U / 8 GB / Intel iGPU`).

## Design and licensing rules

- **Clean-room.** No GPL code, no Adobe/Corel code or assets, no proprietary binaries copied into the product.
- **Dependency licences.** OpenCV (Apache-2.0), LittleCMS (MIT), libharu (zlib), Flutter/Riverpod (BSD/MIT). Any new dependency needs a licence review and a recorded justification.
- **No network in the product.** No telemetry, no cloud calls, no local HTTP server, no Python in the v2 path.
- **No random state in processing.** Separation uses a fixed seed; time-dependent state goes through an injected clock.

## Roadmap

| Stage | Scope |
|---|---|
| **W9b** | Separation options, progress/cancel, plate strip and film preview |
| **W6** | Threshold, adaptive threshold, despeckle, morphological operations — ✅ native core; ABI/UI pending |
| **W10 / M1 gate** | Golden comparisons against the Python oracle, 10 reference designs, 3 print shops, measured performance |
| **M2** | Halftone, white underbase, choke/trapping, shop presets, `.vdproj` |
| **M3** | Professional mask editing (magic wand, lasso, feathering) |
| **M4** | Vector tracing and vector PDF, optional PDFium import |
| **M5** | Windows installer, licensing, crash recovery |

## Documentation

- [`AGENTS.md`](AGENTS.md) — operating contract for every agent working on this repo
- [`PROGRESS.md`](PROGRESS.md) — what is actually done, with evidence
- [`CHANGELOG.md`](CHANGELOG.md) — what changed and why
- [`planning/blueprint_v2_ar.md`](planning/blueprint_v2_ar.md) — the v2 engineering blueprint
- [`VD/INTEGRATION_LOCK.md`](VD/INTEGRATION_LOCK.md) — branch and merge rules
- [`native/prepress_core/include/prepress_c_api.h`](native/prepress_core/include/prepress_c_api.h) — the stable C ABI

## Author

**Moamen Mohamed** — Flutter Developer
[GitHub](https://github.com/momenmohammed312-dev)
