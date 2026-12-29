#!/usr/bin/env bash
set -euo pipefail

# Installs a pre-built Euthopiar Desktop tarball into ~/.local (no sudo required).
SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"

if [[ ! -d "$SRC_DIR/usr" ]]; then
  echo "Error: expected $SRC_DIR/usr inside extracted release tarball." >&2
  exit 1
fi

mkdir -p "$PREFIX/bin" "$PREFIX/share/applications" "$PREFIX/share/icons/hicolor/scalable/apps"
install -m 755 "$SRC_DIR/usr/bin/euthopiar" "$PREFIX/bin/euthopiar"
install -m 644 "$SRC_DIR/usr/share/applications/euthopiar.desktop" "$PREFIX/share/applications/euthopiar.desktop"
install -m 644 "$SRC_DIR/usr/share/icons/hicolor/scalable/apps/euthopiar.svg" "$PREFIX/share/icons/hicolor/scalable/apps/euthopiar.svg"

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "$PREFIX/share/applications" >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -f "$PREFIX/share/icons/hicolor" >/dev/null 2>&1 || true
fi

echo "Installed Euthopiar to $PREFIX/bin/euthopiar"
echo "Make sure runtime packages are installed: sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-wayland vlc vlc-plugin-ffmpeg nodejs"
