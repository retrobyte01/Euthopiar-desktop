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
