# Euthopiar Desktop v1.1.0 (Linux & Windows)

Native **C++17 + Qt 6 / QML** desktop port of [Euthopiar](https://github.com/TheARCreactorGUY/Euthopiar) for Arch Linux and Windows. Tested on Omarchy.

## What's New in v1.1.0
- **Search Fixed (`504` eliminated)**: Switched TMDB metadata requests from `db.wecollege.net/3` to the active upstream endpoint (`euthopiar-vault.sehgalvansh716.workers.dev/3`) with automatic `catalog.nuvio.tv` search fallback, stale-request cancellation, and `350ms` debounce.
- **Much Lower CPU & RAM**: Downsampled the shared glass backdrop blur to `384×240` with on-demand `scheduleUpdate()`, stopped continuous idle mascot bobbing when not loading, replaced the mascot spark `Canvas` with lightweight `Text`, and added `sourceSize` bounds to all posters, thumbnails, stills, avatars, logos, and backdrops.
- **Simplified Local-Only Storage**: Removed Google Sign-In and Supabase cloud sync (`cloudsync.*`) while preserving local JSON backup export/import.
- **VLC Media Player Backend**: Native VLC playback (`vlc` + `vlc-plugin-ffmpeg` on Linux, `winget install VideoLAN.VLC` on Windows), with `oldrc` progress tracking and dynamic `--avcodec-hw` detection.

## Features
- **Home & Top 10**: Full-bleed Hero carousel, live curated Euthopiar catalogs (`home_global.json`, `home_<region>.json`, `anime.json`, `topten.json`), Continue Watching row with progress bars, and category filter pills.
- **Search & Discover**: Live TMDB multi-search (upstream proxy with `catalog.nuvio.tv` search fallback, or official TMDB API with your own key) and mood/genre/sort discovery.
- **Details, Cast & Episodes**: Full-bleed backdrops, transparent clear title logos, IMDb/TMDb ratings, Season selector with episode stills/overviews/progress, Cast & Crew, More Like This, and Trailer playback in `VLC` (via `yt-dlp`).
- **Euthopiar QuickJS Plugins**: Directly downloads and runs the official [TheARCreactorGUY/Plugins](https://github.com/TheARCreactorGUY/Plugins) providers (and custom repos or local `.js` scripts) in parallel via the bundled Node.js host (`src/plugin_runner.mjs`), with quality/audio/HDR/codec parsing and deduplication.
- **Native `VLC` Playback**: Forwards CDN `User-Agent` and `Referer` headers (respecting presigned storage and neutral-UA hosts), attaches external WebVTT/SRT subtitles via `:input-slave=`, resumes from saved position, and polls real-time playback progress over VLC's UNIX domain `oldrc` socket. Note: stock VLC 3.x CLI does not support arbitrary custom HTTP headers (such as `X-Api-Key`, `Origin`, or `Cookie`).
- **Library, Playlists & Local Backup**: Atomic JSON persistence (`~/.local/share/euthopiar/` on Linux, `%LOCALAPPDATA%\euthopiar\` on Windows) for Watchlist, Favorites, Completed, Continue Watching, History, and custom Playlists, with local JSON backup/restore.
- **Appearance**: Switch live between **Terracotta Hearth** (`#191918` + `#D97757`) and **System Theme** (`~/.config/euthopiar/theme/colors.toml` + Hyprland rounding) with Liquid Glass, Frosted Glass, or Warm Solid surfaces.

## Install v1.1.0 (Arch Linux)
Install runtime dependencies (including `vlc-plugin-ffmpeg` for H.264/HEVC decoding and optional `vlc-plugin-freetype` / `yt-dlp` for subtitles & trailers):
```bash
sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-wayland vlc vlc-plugin-ffmpeg vlc-plugin-freetype nodejs yt-dlp
```

### Option 1: Arch Package (`.pkg.tar.zst`)
```bash
curl -LO https://github.com/retrobyte01/Euthopiar-desktop/releases/download/desktop-v1.1.0/euthopiar-desktop-1.1.0-1-x86_64.pkg.tar.zst
sudo pacman -U euthopiar-desktop-1.1.0-1-x86_64.pkg.tar.zst
```

### Option 2: User-Local Tarball (`~/.local`)
```bash
curl -LO https://github.com/retrobyte01/Euthopiar-desktop/releases/download/desktop-v1.1.0/euthopiar-linux-release-x86_64.tar.gz
mkdir -p euthopiar-pkg && tar -xzf euthopiar-linux-release-x86_64.tar.gz -C euthopiar-pkg
./euthopiar-pkg/install.sh
```

## Keyboard Shortcuts
| Key | Action |
|---|---|
| `1` / `2` / `3` / `4` | Switch Home / Search / Discover / Library |
| `/` | Focus search |
| `S` | Open Settings & Plugins |
| `Escape` | Close dialog or go back |
| `?` | Show or hide shortcuts |
| `Q` | Quit |

## Build & Test Locally (Arch Linux)
```bash
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-svg qt6-wayland vlc vlc-plugin-ffmpeg nodejs
cd desktop
./bin/build
./bin/test -V
cmake --install build --prefix ~/.local
```

## Windows (Portable x64)
Windows builds are compiled and tested via **`.github/workflows/windows-desktop-build.yml`** (MSVC 2022 + Qt 6.8 + `windeployqt`) and attached to releases by **`.github/workflows/windows-desktop-release.yml`**.
1. Download `euthopiar-windows-release-x86_64.zip`, extract it, and run `euthopiar.exe`.
2. Install runtime tools (auto-detected on `PATH` and standard `Program Files` locations):
   ```powershell
   winget install VideoLAN.VLC OpenJS.NodeJS.LTS yt-dlp.yt-dlp
   ```
   - Progress tracking uses VLC's localhost TCP `oldrc` interface (`--extraintf=oldrc --rc-quiet --rc-host=127.0.0.1:<port>`).
   - Data is stored in `%LOCALAPPDATA%\euthopiar\`.

## GitHub Actions CI & Releases
- **`.github/workflows/linux-desktop-build.yml`**: Builds **Debug** and **Release** inside `archlinux:latest`, runs `ctest` offscreen, builds the Arch `.pkg.tar.zst` package via `makepkg`, and uploads artifacts.
- **`.github/workflows/windows-desktop-build.yml`**: Builds and tests **Release** on `windows-latest` with MSVC 2022 + Qt 6.8.3, bundles Qt DLLs/QML modules via `windeployqt`, and uploads `euthopiar-windows-release-x86_64.zip`.
- **`.github/workflows/linux-desktop-release.yml`** & **`.github/workflows/windows-desktop-release.yml`**: Triggered by pushing a `desktop-v*` tag (or manual `workflow_dispatch`) to publish Linux and Windows assets on GitHub Releases.

## First Launch
Open **Settings (`S`)** → click **Sync Official Plugins** to install Euthopiar's streaming providers, then pick any movie, series, or anime and press **Play**.

## Credits, License & Disclaimer
Licensed under the **MIT License** ([`LICENSE`](LICENSE)). See [`NOTICE.md`](NOTICE.md) for full credits, third-party attributions (including TMDB, Qt 6, VLC, Node.js, yt-dlp, David Heinemeier Hansson, and TheARCreactorGUY/Euthopiar), and legal disclaimers.

*This product uses the TMDB API but is not endorsed or certified by TMDB.* Euthopiar Desktop does not host, store, or bundle any copyrighted media or third-party streaming scripts.
