# Audacity Databending

An **Audacity 4** fork for **audio databending**: import raw/uncompressed images as audio, apply audio effects, and view or save the resulting image live.

> **Download:** Get the prebuilt Windows (x64) portable `.zip` from [Releases](../../releases/latest).

## What Changed (vs. Upstream Audacity 4)
- **Live Image Viewer** (docked below the waveform; **View → Image viewer**):
  - Updates automatically on import, effects, undo/redo, and track changes.
  - Supports **RGB/RGBA/BGR/BGRA/Grayscale**, **Planar RGB/RGBA** (per-channel), **Unsigned/Signed 8/16/24/32-bit**, **32-bit Float**, **U-Law**, **A-Law**, **BE** (big-endian), **Interleave**, **Width/Height/Auto**, **Offset**, **Zoom/Pan/Fit**, and **All tracks (Mix)**.
  - **Save Image…** exports directly to `.png`, `.bmp`, or uncompressed `.tif` (built-in TIFF writer).
- **`File → Import → Raw Data…`**: Restores raw binary import (`*.*`) with encoding, endianness, mono/stereo, offset, and sample rate options, auto-syncing encoding to the Image viewer.
- **Dither-Free RAW Export**: Disables dither on `RAW (header-less)` export so 8-bit raw exports don't corrupt image headers.

## Build & Run (Windows)
**Prerequisites:** Git (with `git submodule update --init --recursive --depth 1`), CMake (≥ 3.24), Ninja, VS 2022 C++ Build Tools (`x64`), Qt `6.11.x` (`win64_msvc2022_64` + `qt5compat`, `qtnetworkauth`, `qtshadertools`, `qtwebsockets`, `qtgraphs`, `qtquick3d`).

From **x64 Native Tools Command Prompt for VS 2022** (use a short build path like `F:\ab` to avoid Windows `MAX_PATH`):
```bat
set PATH=E:\Qt\6.11.2\msvc2022_64\bin;%PATH%
cmake -S . -B F:/ab -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_PREFIX_PATH=E:/Qt/6.11.2/msvc2022_64
cmake --build F:/ab
cmake --install F:/ab --prefix "E:/Programs/Programs Files/Audacity"
```
Run `"E:\Programs\Programs Files\Audacity\bin\Audacity4.exe"`.

## Usage
1. Save an uncompressed image (e.g., uncompressed `.tif` with IBM PC byte order, Interleaved or Per-Channel).
2. **File → Import → Raw Data…** → pick **Unsigned 8-bit PCM** *(or **U-Law**)*, **2 Channels (Stereo)**, Offset `0`.
3. In the **Image viewer**, set **Width** (and **Height** or `0` for Auto), choose **RGB (24-bit)** *(Interleaved)* or **Planar RGB** *(Per-Channel)*, keep **Interleave** checked, and adjust **Offset** if needed.
4. Apply audio effects to the waveform *(avoid the start/end if exporting back to `.tif`)*, then click **Save Image…** to export `.png`/`.tif`/`.bmp`.

## License
Based on [Audacity](https://www.audacityteam.org) (GPLv3; see [LICENSE.txt](LICENSE.txt) and [BUILDING.md](BUILDING.md)).
