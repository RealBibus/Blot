# Blot

[![GitHub](https://img.shields.io/badge/GitHub-RealBibus%2FBlot-181717?logo=github)](https://github.com/RealBibus/Blot)
[![Maintained](https://img.shields.io/badge/Maintained-bug%20fixes%20%26%20critical%20patches-yellow)](https://github.com/RealBibus/Blot)
[![OBS Studio 28+](https://img.shields.io/badge/OBS%20Studio-28%2B-1E88E5)](https://obsproject.com/)

![Blot](docs/blot-hero.png)

**Blot** is a source-available GPU video filter for OBS Studio. It hides a selected region of a source with solid black, pixelation, blur, or static noise. No extra windows, services, or gimmicks: just one filter in the standard OBS pipeline.

- Source-available under the [RealBibus Source-Available License 1.0](LICENSE).
- Uses only the official stable libobs/OBS API.
- Settings are exposed only through `obs_properties` — the native OBS filter UI, with no Qt and no custom GUI.
- The frame is processed entirely on the GPU by one `.effect`; only uniform values are updated on the CPU.
- The same render path is used for preview and output: no ghost preview and no output hacks.
- No telemetry, network calls, cloud, chat, donations, OCR, neural networks, inpainting, or heavy CPU frame processing.

Tested on **OBS Studio 33.0.1 / Windows 11 / Direct3D 11**. Minimum OBS version is 28+ because the effect uses modern syntax such as `image.Sample(...)` and `: TARGET`.

---

## Screenshots

![Hide modes](docs/blot-modes.png)

![Mask shapes](docs/blot-shapes.png)

![Hold-to-hide and cursor hole](docs/blot-extra.png)

Raw verification frames are available in `docs/verify/`.

---

## Features

| Feature | Description |
|---|---|
| Modes | `Black`, `Pixelate`, `Blur`, `Static Noise` |
| Mask shapes | `Rectangle`, `Circle` (ellipse), `Crop` (hide everything outside a rectangle) |
| Position and size | Normalized `0..1` X, Y, width and height values, clamped on the CPU |
| Inversion | `Invert mask` swaps the hidden and visible areas |
| Pixelate | Blocks from 2 to 128 px; the control is shown only in `Pixelate` mode |
| Blur | 49 GPU samples (7×7 kernel), strength 1–96; hidden pixels become fully opaque |
| Static Noise | Grid noise, speed 0–30; `0` freezes the pattern |
| Hold-to-Hide | While the hotkey is held, the whole frame is hidden regardless of the mask |
| Ignore cursor | A small transparent hole around the system cursor; Windows only, best effort |
| Fail-safe | If `blot.effect` is missing or fails to compile, the filter becomes a transparent pass-through instead of crashing OBS |

The filter is registered as `blot_filter`, shown as **Blot** in the filter list, and uses `OBS_NO_DIRECT_RENDERING` with `GS_RGBA`.

---

## Installation

### Windows

Modern OBS plugin layout:

```
%ProgramData%\obs-studio\plugins\blot\
├── bin\64bit\blot.dll
└── data\
    ├── blot.effect
    └── locale\en-US.ini
```

For a portable OBS build, use `<OBS folder>\plugins\blot\` with the same structure. Restart OBS after copying the files.

The GitHub release contains two assets: `blot-1.0.0-windows-x64-setup.exe` for automatic installation and `blot-1.0.0-windows-x64-plugin.zip` for manual installation.

The installer is a small self-contained Windows executable. If OBS Studio is running, press **CLOSE OBS** first, then **INSTALL**. Restart OBS after installation. The installer does not download anything and does not add telemetry.

![Blot installer](docs/blot-installer.png)

### Linux

User-level installation:

```
~/.config/obs-studio/plugins/blot/
├── bin\64bit\blot.so
└── data\
    ├── blot.effect
    └── locale\en-US.ini
```

A system install via `cmake --install` places `blot.so` in `<prefix>/lib/obs-plugins/` and `blot.effect` plus locale files in `<prefix>/share/obs/obs-plugins/blot/`. Linux support is best effort; Windows is the priority platform.

---

## Usage

1. Right-click a source → **Filters** → **+** → **Blot**.
2. Choose `Hide mode` and `Mask shape`.
3. Adjust `Mask X`, `Mask Y`, `Mask width`, and `Mask height`. Values from `0` to `1` are relative to the source size.
4. Enable `Invert mask` if needed.
5. `Pixelate`, `Blur`, and `Static Noise` reveal their own controls.
6. In the source Hotkeys section, bind a key to **“Blot: Hold to hide”**. While it is held, the whole frame is hidden.
7. On Windows, enable `Ignore cursor (keep it visible)` and set `Cursor hole size (px)` if desired.

Use one Blot filter per source: the source hotkey has the stable name `blot.hold_to_hide`, so multiple Blot filters on the same source react to the same key.

---

## Building from source

### Windows

You need Visual Studio 2022 with the **Desktop development with C++** workload and CMake. Get the official Windows SDK from the OBS Studio CI artifacts (`obs-studio-...-Windows-SDK.zip`) or build OBS from source. The SDK root must contain `include/` and `lib/libobs.lib`.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
      -DLIBOBS_ROOT="C:\path\to\obs-sdk"
cmake --build build --config Release
```

The result is `build\Release\blot.dll`. If the headers are not under `<LIBOBS_ROOT>\include`, add `-DBLOT_OBS_INCLUDE="C:\path\to\sdk\include"`.

The project also builds successfully with MinGW-w64 and Ninja. `libobs.dll` is provided by the installed OBS and is not copied next to the plugin.

### Linux

```bash
sudo apt install cmake ninja-build libobs-dev
cmake -S . -B build -G Ninja
cmake --build build
sudo cmake --install build --prefix /usr/local
```

### Windows installer

The release installer is a self-contained C# executable built with the .NET Framework compiler included with Windows. Its source is in `installer/`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File installer\build-installer.ps1 -PluginDll build\blot.dll
```

For a Visual Studio build, pass `build\Release\blot.dll` instead. The script embeds the DLL, effect, locale, blurred background, icon, and manifest into `release\blot-1.0.0-windows-x64-setup.exe`.

---

## Verification

All main functions were checked, not only a visual smoke test:

- [x] `blot.dll` loads in OBS 33.0.1 and all 8 filters are created without shader errors.
- [x] `Black` + `Rectangle`: the region is fully black and the rest of the frame is unchanged.
- [x] `Pixelate` + `Circle`: pixelation inside the ellipse, unchanged pixels outside.
- [x] `Blur` + `Crop`: blur outside the region, original image inside.
- [x] `Static Noise` + `Invert`: noise outside the mask, original image inside.
- [x] Moved small mask: position and size are applied correctly.
- [x] `Blur` at maximum strength 96: details are fully blurred.
- [x] Hold-to-Hide on F12: the whole frame turns black while held and returns on release.
- [x] Ignore cursor: the hole appears only under the cursor inside the hidden area, with no hole outside the mask.
- [x] Missing `blot.effect`: OBS logs a warning and the filter becomes pass-through.
- [x] PE exports `obs_module_load` and `obs_module_unload` are present.

---

## Limitations

- libobs has no API for the system cursor position. `Ignore cursor` uses Win32 `GetCursorPos` plus scene-item transformation; this is best effort and works best with full-screen Display Capture at the native screen resolution. The option is hidden on other operating systems.
- While the hotkey is held, the cursor hole is disabled because the whole frame is hidden.
- Multiple Blot filters on one source share the same hotkey name. Use one filter per source.
- This is not an inpainting or recognition tool. Blot only covers a region; it does not recover what is underneath.

---

## Repository layout

```
Blot/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── src/
│   ├── blot-common.hpp
│   ├── blot-plugin.cpp
│   └── blot-filter.cpp
├── data/
│   ├── blot.effect
│   └── locale/en-US.ini
├── cmake/
├── installer/
│   ├── BlotSetup.cs
│   ├── BlotSetup.manifest
│   ├── build-installer.ps1
│   ├── installer-bg.png
│   └── installer.ico
└── docs/
```

The GitHub release contains only the Windows x64 installer and the plugin archive — no SDK, temporary scripts, test scenes, or OBS sources. Documentation and verification screenshots live in the repository, not in the release assets.

---

## License

Licensed under the [RealBibus Source-Available License 1.0](LICENSE). Non-commercial use requires attribution to RealBibus. Commercial use requires prior written agreement and a revenue share of 2–5%.

---

Maintained - bug fixes and critical patches only.
