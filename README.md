# Euthopiar Desktop

Native **C++17 + Qt 6 / QML** desktop port of [Euthopiar](https://github.com/TheARCreactorGUY/Euthopiar) for **Arch Linux** and **Windows**.

All desktop source code, tests, packaging, and documentation live in [`desktop/`](desktop/README.md).

## Downloads
Pre-built Linux (`.pkg.tar.zst` and `.tar.gz`) and portable Windows (`.zip`) builds are published on the [Releases](https://github.com/retrobyte01/Euthopiar-linux/releases) page.

## Repository Layout
- `desktop/` — Qt 6 / QML desktop application, `CMakeLists.txt`, `PKGBUILD`, `install.sh`, unit tests, and icons
- `.github/workflows/linux-desktop-build.yml` & `linux-desktop-release.yml` — Arch Linux CI and release builds
- `.github/workflows/windows-desktop-build.yml` & `windows-desktop-release.yml` — Windows MSVC CI and release builds

## Quick Start
See [`desktop/README.md`](desktop/README.md) for installation, runtime dependencies (`vlc`, `nodejs`, optional `yt-dlp`), keyboard shortcuts, and build instructions.

## Credits & Attribution
- Inspired by [TheARCreactorGUY/Euthopiar](https://github.com/TheARCreactorGUY/Euthopiar).
- Desktop template files Copyright (c) David Heinemeier Hansson (MIT).
- Built with [Qt 6](https://www.qt.io/) (LGPLv3/GPLv3, dynamically linked). Uses optional external tools [VLC](https://www.videolan.org/), [Node.js](https://nodejs.org/), and [yt-dlp](https://github.com/yt-dlp/yt-dlp) (not bundled).
- *This product uses the TMDB API but is not endorsed or certified by TMDB.*

See [`NOTICE.md`](NOTICE.md) for full third-party attribution and notices.

## License & Disclaimer
Licensed under the **MIT License** — see [`LICENSE`](LICENSE).

Euthopiar Desktop does **not** host, store, upload, or distribute any copyrighted media or third-party streaming provider scripts. Users are responsible for complying with applicable laws and terms of service in their jurisdiction. This independent project is not affiliated with or endorsed by any third-party brand or service provider.
