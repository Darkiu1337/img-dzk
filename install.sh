#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
prefix="${PREFIX:-$HOME/.local}"
do_uninstall=0
set_default_images=0
set_default_videos=0

IMAGE_MIMES=(
  image/png image/jpeg image/webp image/gif image/apng image/avif
  image/heif image/heic image/jxl image/bmp image/tiff image/svg+xml
  image/x-tga image/x-icon image/vnd.microsoft.icon
  image/x-portable-pixmap image/x-portable-bitmap image/x-portable-graymap
  image/x-portable-anymap image/x-xbitmap image/x-xpixmap
  image/x-adobe-dng image/x-canon-cr2 image/x-canon-cr3 image/x-nikon-nef
  image/x-sony-arw image/x-fuji-raf image/x-olympus-orf image/x-panasonic-rw2
  image/x-pentax-pef
)

VIDEO_MIMES=(
  video/mp4 video/x-matroska video/webm video/quicktime video/x-msvideo
  video/x-flv video/x-ms-wmv video/ogg video/mp2t video/mpeg video/3gpp
)

usage() {
  cat <<'EOF'
Usage: ./install.sh [options]

Build and install img-dzk, refresh the desktop MIME database so it appears
in "Open With" menus, and optionally set it as the default viewer.

Options:
  --prefix <dir>        Install prefix (default: ~/.local)
  --set-default-images  Set img-dzk as default handler for image/RAW formats
  --set-default-videos  Set img-dzk as default handler for video formats
  --set-default         Set img-dzk as default handler for both images and videos
  --uninstall           Remove installed files from the selected prefix
  -h, --help            Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --prefix)
      [[ $# -ge 2 ]] || { echo "Error: --prefix requires a directory argument" >&2; exit 1; }
      prefix="$2"
      shift 2
      ;;
    --set-default-images)
      set_default_images=1
      shift
      ;;
    --set-default-videos)
      set_default_videos=1
      shift
      ;;
    --set-default)
      set_default_images=1
      set_default_videos=1
      shift
      ;;
    --uninstall)
      do_uninstall=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

refresh_caches() {
  local apps_dir="$prefix/share/applications"
  local icons_dir="$prefix/share/icons/hicolor"
  if command -v update-desktop-database >/dev/null 2>&1 && [[ -d "$apps_dir" ]]; then
    update-desktop-database "$apps_dir" || true
  fi
  if command -v gtk-update-icon-cache >/dev/null 2>&1 && [[ -d "$icons_dir" ]]; then
    gtk-update-icon-cache -f -t "$icons_dir" >/dev/null 2>&1 || true
  fi
}

check_dependencies() {
  local missing=() tool
  for tool in cmake ninja pkg-config; do
    command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
  done
  if command -v pkg-config >/dev/null 2>&1; then
    for pc in Qt6Core Qt6Quick Qt6Svg mpv exiv2 lcms2; do
      pkg-config --exists "$pc" 2>/dev/null || missing+=("$pc")
    done
  fi
  if [[ "${#missing[@]}" -gt 0 ]]; then
    {
      echo "Missing build dependencies:"
      printf '  - %s\n' "${missing[@]}"
      echo ""
      echo "On Arch/Omarchy install them with:"
      echo "  sudo pacman -S --needed base-devel cmake ninja pkgconf qt6-base qt6-declarative qt6-svg qt6-imageformats qt6-wayland mpv exiv2 libheif libavif libjxl libwebp libraw lcms2 ffmpeg"
    } >&2
    exit 1
  fi
}

if [[ "$do_uninstall" -eq 1 ]]; then
  echo "Uninstalling img-dzk from $prefix..."
  if [[ -f "$root/build/install_manifest.txt" ]]; then
    while IFS= read -r file; do
      if [[ -n "$file" && "$file" == "$prefix/"* ]]; then
        if [[ -L "$file" ]]; then
          echo "  preserving symlink $file"
        elif [[ -e "$file" ]]; then
          rm -f "$file"
          echo "  removed $file"
        fi
      fi
    done < "$root/build/install_manifest.txt"
  else
    rm -f "$prefix/bin/img-dzk" \
          "$prefix/share/applications/img-dzk.desktop" \
          "$prefix/share/licenses/img-dzk/LICENSE"
    if [[ -L "$prefix/share/icons/hicolor/scalable/apps/img-dzk.svg" ]]; then
      echo "  preserving symlink $prefix/share/icons/hicolor/scalable/apps/img-dzk.svg"
    else
      rm -f "$prefix/share/icons/hicolor/scalable/apps/img-dzk.svg"
    fi
  fi
  refresh_caches
  echo "Done."
  exit 0
fi

check_dependencies

echo "Building img-dzk..."
"$root/bin/build"

echo "Installing img-dzk to $prefix..."
installed_icon="$prefix/share/icons/hicolor/scalable/apps/img-dzk.svg"
saved_icon_symlink=""
if [[ -L "$installed_icon" ]]; then
  saved_icon_symlink="$(readlink "$installed_icon")"
  rm -f -- "$installed_icon"
fi
cmake --install "$root/build" --prefix "$prefix"
if [[ -n "$saved_icon_symlink" ]]; then
  ln -sfn -- "$saved_icon_symlink" "$installed_icon"
  echo "Preserved symlinked icon $installed_icon -> $saved_icon_symlink"
fi

if [[ "$prefix" == "$HOME/.local" ]] && command -v omarchy-theme-set-icons >/dev/null 2>&1 && [[ -f "$root/share/omarchy/img-dzk.svg.tpl" ]]; then
  echo "Installing Omarchy Papercraft icon template..."
  mkdir -p "$HOME/.config/omarchy/icons/papercraft"
  cp "$root/share/omarchy/img-dzk.svg.tpl" "$HOME/.config/omarchy/icons/papercraft/img-dzk.svg.tpl"
  if command -v omarchy-icons-current >/dev/null 2>&1 && [[ "$(omarchy-icons-current --id 2>/dev/null || true)" == "papercraft" ]]; then
    rm -f "$prefix/share/icons/hicolor/scalable/apps/img-dzk.svg"
    omarchy-theme-set-icons
  fi
fi

echo "Refreshing desktop MIME & icon caches..."
refresh_caches

if [[ "$set_default_images" -eq 1 || "$set_default_videos" -eq 1 ]]; then
  if ! command -v xdg-mime >/dev/null 2>&1; then
    echo "Warning: xdg-mime not found; skipping default MIME association." >&2
  else
    if [[ "$set_default_images" -eq 1 ]]; then
      echo "Setting img-dzk as default image viewer..."
      for mime in "${IMAGE_MIMES[@]}"; do
        xdg-mime default img-dzk.desktop "$mime"
      done
    fi
    if [[ "$set_default_videos" -eq 1 ]]; then
      echo "Setting img-dzk as default video viewer..."
      for mime in "${VIDEO_MIMES[@]}"; do
        xdg-mime default img-dzk.desktop "$mime"
      done
    fi
  fi
fi

echo "Done! img-dzk is installed at $prefix/bin/img-dzk and registered for \"Open With\"."
