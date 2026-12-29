# Euthopiar Desktop (Arch Linux)

Native **C++17 + Qt 6 / QML** Linux desktop port of [Euthopiar](https://github.com/TheARCreactorGUY/Euthopiar) for Arch Linux. Tested on Omarchy.

## Features
- **Home & Top 10**: Full-bleed Hero carousel, live curated Euthopiar catalogs (`home_global.json`, `home_<region>.json`, `anime.json`, `topten.json`), Continue Watching row with progress bars, and category filter pills.
- **Search & Discover**: Live TMDB multi-search (`db.wecollege.net/3`, or official TMDB API with your own key) and mood/genre/sort discovery.
- **Details, Cast & Episodes**: Full-bleed backdrops, transparent clear title logos, IMDb/TMDb ratings, Season selector with episode stills/overviews/progress, Cast & Crew, More Like This, and Trailer playback in `VLC` (via `yt-dlp`).
- **Euthopiar QuickJS Plugins**: Directly downloads and runs the official [TheARCreactorGUY/Plugins](https://github.com/TheARCreactorGUY/Plugins) providers (and custom repos or local `.js` scripts) in parallel via the bundled Node.js host (`src/plugin_runner.mjs`), with quality/audio/HDR/codec parsing and deduplication.
- **Native `VLC` Playback**: Forwards CDN `User-Agent` and `Referer` headers (respecting presigned storage and neutral-UA hosts), attaches external WebVTT/SRT subtitles via `:input-slave=`, resumes from saved position, and polls real-time playback progress over VLC's UNIX domain RC socket.
- **Library & Playlists**: Atomic JSON persistence (`~/.local/share/euthopiar/`) for Watchlist, Favorites, Completed, Continue Watching, History, and custom Playlists.
- **Appearance**: Switch live between **Terracotta Hearth** (`#191918` + `#D97757`) and **System Theme** (`~/.config/euthopiar/theme/colors.toml` + Hyprland rounding) with Liquid Glass, Frosted Glass, or Warm Solid surfaces.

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

## GitHub Actions CI & Releases
- **`.github/workflows/linux-desktop-build.yml`**: Builds **Debug** and **Release** inside `archlinux:latest`, runs `ctest` offscreen, builds the Arch `.pkg.tar.zst` package via `makepkg`, and uploads artifacts.
- **`.github/workflows/linux-desktop-release.yml`**: Triggered by pushing a `desktop-v*` tag (or manual `workflow_dispatch`) to publish a GitHub Release with `euthopiar-linux-release-x86_64.tar.gz`, `euthopiar-linux-debug-x86_64.tar.gz`, `euthopiar-desktop-*.pkg.tar.zst`, `install.sh`, and `SHA256SUMS.txt`.

## First Launch
Open **Settings (`S`)** → click **Sync Official Plugins** to install Euthopiar's streaming providers, then pick any movie, series, or anime and press **Play**.
