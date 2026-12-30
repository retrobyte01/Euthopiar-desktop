<p align="center">
  <img src="desktop/share/euthopiar.svg" alt="Euthopiar Desktop icon" width="96" height="96" />
</p>

<h1 align="center">Euthopiar Desktop</h1>

<p align="center">
  Native <strong>C++17 + Qt 6 / QML</strong> desktop port of <a href="https://github.com/TheARCreactorGUY/Euthopiar">Euthopiar</a> for <strong>Arch Linux</strong> and <strong>Windows</strong>.<br />
  Discover, track, and stream movies, TV series, and anime with VLC playback, Liquid Glass UI, and local-only storage.
</p>

<p align="center">
  <a href="https://github.com/retrobyte01/Euthopiar-desktop/releases"><img src="https://img.shields.io/github/v/release/retrobyte01/Euthopiar-desktop?label=release&color=D97757" alt="Latest Release" /></a>
  <img src="https://img.shields.io/badge/platform-Arch%20Linux%20%7C%20Windows-22211F" alt="Platforms" />
  <img src="https://img.shields.io/badge/Qt-6%20%2F%20QML-D97757" alt="Qt 6 / QML" />
  <img src="https://img.shields.io/badge/player-VLC-E89373" alt="VLC" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-5FA777" alt="MIT License" /></a>
</p>

<p align="center">
  <img src="desktop/share/screenshots/home.jpg" alt="Euthopiar Desktop home screen" width="900" />
</p>

## Screenshots

| Top 10 & Trending | Search |
| :---: | :---: |
| ![Top 10 and Trending](desktop/share/screenshots/top10.jpg) | ![Search](desktop/share/screenshots/search.jpg) |

| Discover | Library |
| :---: | :---: |
| ![Discover](desktop/share/screenshots/discover.jpg) | ![Library](desktop/share/screenshots/library.jpg) |

<p align="center">
  <img src="desktop/share/screenshots/settings.jpg" alt="Euthopiar Desktop Settings" width="900" />
</p>

---

## Features
- **Home & Top 10**: Full-bleed hero spotlight carousel, curated regional catalogs, Top 10 rankings, Continue Watching progress bars, and category filter pills (`All`, `Movies`, `TV Series`, `Anime`).
- **Search & Discover**: Fast TMDB metadata search (with automatic `catalog.nuvio.tv` fallback and stale-request cancellation), year/type filtering, and mood/genre discovery.
- **Details, Cast & Episodes**: Backdrops, transparent title logos, IMDb/TMDB ratings, season selector with episode stills and watched toggles, cast & crew, recommendations, and trailer playback.
- **VLC Media Player Backend**: External playback via `vlc` with `User-Agent`/`Referer` header forwarding, percent-encoded English-first external subtitles (`:input-slave=`), dynamic `--avcodec-hw` detection, and `oldrc` progress tracking (UNIX socket on Linux, localhost TCP on Windows).
- **External Plugin Support**: Compatible with user-installed QuickJS-style provider scripts executed in parallel via Node.js (`desktop/src/plugin_runner.mjs`). **No provider scripts are bundled.**
- **Local Library & Backup**: Atomic JSON persistence for Watchlist, Favorites, Completed, Continue Watching, History, and custom Playlists, with local JSON export/import. No account or cloud login required.
- **Terracotta Hearth & Liquid Glass**: Downsampled on-demand blurred glass UI (`Liquid Glass`, `Frosted Glass`, `Warm Solid`), System Theme support, and `2×` native mouse wheel scrolling.

---

## Install Guide

### Arch Linux

1. **Install runtime dependencies** (`vlc-plugin-ffmpeg` is required for H.264/HEVC decoding; `vlc-plugin-freetype` and `yt-dlp` are optional for subtitle rendering and trailers):
   ```bash
   sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-wayland vlc vlc-plugin-ffmpeg vlc-plugin-freetype nodejs yt-dlp
   ```

2. **Option A — Install Arch package (`.pkg.tar.zst`, recommended):**
   ```bash
   curl -LO https://github.com/retrobyte01/Euthopiar-desktop/releases/latest/download/euthopiar-desktop-1.1.0-1-x86_64.pkg.tar.zst
   sudo pacman -U euthopiar-desktop-1.1.0-1-x86_64.pkg.tar.zst
   ```

3. **Option B — Install user-local tarball (`~/.local`, no `sudo`):**
   ```bash
   curl -LO https://github.com/retrobyte01/Euthopiar-desktop/releases/latest/download/euthopiar-linux-release-x86_64.tar.gz
   mkdir -p euthopiar-pkg && tar -xzf euthopiar-linux-release-x86_64.tar.gz -C euthopiar-pkg
   ./euthopiar-pkg/install.sh
   ```

4. **Launch:** Run `euthopiar` from your terminal or app launcher. Data is stored in `~/.local/share/euthopiar/`.

### Windows (Portable x64)

1. Download **`euthopiar-windows-release-x86_64.zip`** from the [Releases](https://github.com/retrobyte01/Euthopiar-desktop/releases/latest) page.
2. Extract the archive to any folder and run **`euthopiar.exe`**.
3. Install external runtime tools (auto-detected on `PATH` and standard `Program Files` / WinGet locations):
   ```powershell
   winget install VideoLAN.VLC OpenJS.NodeJS.LTS yt-dlp.yt-dlp
   ```
4. Data is stored in `%LOCALAPPDATA%\euthopiar\`.

### Build from Source (Arch Linux)
```bash
git clone https://github.com/retrobyte01/Euthopiar-desktop.git
cd Euthopiar-desktop/desktop
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-svg qt6-wayland vlc vlc-plugin-ffmpeg nodejs
./bin/build
./bin/test -V
cmake --install build --prefix ~/.local
```

---

## First Launch & Shortcuts
Open **Settings (`S`)** → click **Sync Official Plugins** to configure external streaming providers (or import a local `.js` script), then pick any title and press **Play**.

| Key | Action |
|---|---|
| `1` / `2` / `3` / `4` | Switch Home / Search / Discover / Library |
| `/` | Focus search |
| `S` | Open Settings & Plugins |
| `Escape` | Close dialog or go back |
| `?` | Show or hide shortcuts |
| `Q` / `Ctrl+Q` | Quit |

---

## Repository Layout
- `desktop/` — Qt 6 / QML source code, `CMakeLists.txt`, `PKGBUILD`, `install.sh`, unit tests, icons, and detailed docs ([`desktop/README.md`](desktop/README.md))
- `.github/workflows/linux-desktop-build.yml` & `linux-desktop-release.yml` — Arch Linux CI and release builds
- `.github/workflows/windows-desktop-build.yml` & `windows-desktop-release.yml` — Windows MSVC 2022 + Qt 6.8.3 CI and release builds

## Credits & Attribution
- Inspired by [TheARCreactorGUY/Euthopiar](https://github.com/TheARCreactorGUY/Euthopiar).
- Desktop template files Copyright (c) David Heinemeier Hansson (MIT).
- Built with [Qt 6](https://www.qt.io/) (LGPLv3 / GPLv3, dynamically linked). Uses optional external tools [VLC](https://www.videolan.org/), [Node.js](https://nodejs.org/), and [yt-dlp](https://github.com/yt-dlp/yt-dlp) (not bundled).
- *This product uses the TMDB API but is not endorsed or certified by TMDB.*

See [`NOTICE.md`](NOTICE.md) for full third-party attribution and notices.

## License & Disclaimer
Licensed under the **MIT License** — see [`LICENSE`](LICENSE).

Euthopiar Desktop does **not** host, store, upload, stream, or distribute any copyrighted media files or third-party streaming provider scripts. Users are solely responsible for complying with applicable copyright laws and terms of service in their jurisdiction. This independent project is not affiliated with, endorsed by, or sponsored by any third-party brand or service provider.
