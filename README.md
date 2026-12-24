<div align="center">

<img src="share/img-dzk.svg" alt="img-dzk" width="72" />

# img-dzk

**Fast, minimal native image and video viewer for Linux — C++20, Qt 6 Quick, and `libmpv`.**

[![CI](https://img.shields.io/github/actions/workflow/status/Darkiu1337/img-dzk/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/Darkiu1337/img-dzk/actions)
[![Stack](https://img.shields.io/badge/stack-C%2B%2B20%20%C2%B7%20Qt%206%20%C2%B7%20libmpv-c8323c?style=flat-square)](#install)
[![License: MIT](https://img.shields.io/badge/license-MIT-6e7681?style=flat-square)](LICENSE)

[Features](#features) · [Screenshots](#screenshots) · [Install](#install) · [Shortcuts](#shortcuts)

</div>

<p align="center">
  <img src="docs/screenshot.png" alt="img-dzk main viewer" width="100%" />
</p>

## Features

| Area | Highlights |
|---|---|
| **Formats** | PNG, JPEG, BMP, TIFF, TGA, ICO, SVG, PNM, XBM/XPM, WebP, AVIF, HEIC/HEIF, JXL, and Camera RAW (`libraw_r`) with `lcms2` ICC color management. |
| **Video & Animations** | GIF, animated WebP, APNG, and embedded `libmpv` video playback (lazy-loaded) with hardware decode, loop, speed control, frame step, auto-hiding controls, and zoom/pan. |
| **Navigation & Tabs** | Single-instance reuse (new tab per folder), persistent zoom/pan lock (`Z`) for comics and comparisons, global sorting, and an optional recursive folder tree (`T`). |
| **Info & Filmstrip** | Tabbed sidebar (`I`) with Overview + RGB histogram, searchable EXIF (`exiv2`), IPTC/XMP/PNG chunks, and media streams (`libavformat`), plus an auto-hiding thumbnail strip (`B`). |
| **Editing** | Non-destructive crop-to-copy (`C`), rotate, flip, resize, undo/redo, copy image/path, move to trash, and atomic saves. |
| **Configuration** | Live dark/light palette support with customizable keybinds and behavior in Settings (`Ctrl+,`) or `~/.config/img-dzk/config.toml`. |

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/screenshots/sidebar.png" alt="File tree and info sidebar" /><br />
      <sub><b>Sidebar & Inspector</b> — thumbnails, file tree & RGB histogram</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/screenshots/settings.png" alt="Settings dialog" /><br />
      <sub><b>Settings</b> — viewer defaults, performance & keybinds</sub>
    </td>
  </tr>
</table>

## Install

```sh
git clone https://github.com/Darkiu1337/img-dzk.git
cd img-dzk
./install.sh
```

Or build the Arch package:

```sh
cd packaging/arch && makepkg -si
```

<details>
<summary><b>Dependencies & installer options</b></summary>

- **Arch Linux:** `sudo pacman -S --needed base-devel cmake ninja pkgconf qt6-base qt6-declarative qt6-svg qt6-imageformats qt6-wayland mpv exiv2 libheif libavif libjxl libwebp libraw lcms2 ffmpeg`
- **Fedora:** `sudo dnf install gcc-c++ cmake ninja-build pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qtimageformats qt6-qtwayland-devel mpv-libs-devel exiv2-devel libheif-devel libavif-devel libjxl-devel libwebp-devel LibRaw-devel lcms2-devel ffmpeg-free-devel`
- **Debian / Ubuntu:** `sudo apt install build-essential cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev qt6-svg-dev qt6-image-formats-plugins qt6-wayland-dev libmpv-dev libexiv2-dev libheif-dev libavif-dev libjxl-dev libwebp-dev libraw-dev liblcms2-dev libavformat-dev libavcodec-dev libavutil-dev libswscale-dev`

| Flag | Effect |
|---|---|
| `--set-default-images` / `--set-default-videos` / `--set-default` | Set as default handler via `xdg-mime` |
| `--prefix <dir>` | Install to a custom prefix (default: `~/.local`, or `$PREFIX`) |
| `--uninstall` | Remove installed files |

Development: `./bin/build && ./bin/test -V`. Use `img-dzk --new-window <file>` to open a separate window.

</details>

## Shortcuts

<details>
<summary><b>Default keybindings</b></summary>

| Key | Action | Key | Action |
|---|---|---|---|
| `Ctrl+Left` / `Ctrl+Right` | Previous / next file | `I` / `T` / `B` | Info / file tree / filmstrip |
| `Arrows` | Pan image · seek/volume on video | `Z` | Toggle zoom/pan lock |
| `Wheel` / `Ctrl+Scroll` / `+` `-` | Zoom to cursor | `0` / `1` / `W` | Fit / 100% / fit width |
| `C` / `R` / `H` / `V` | Crop copy / rotate / flip H / V | `Ctrl+S` / `Ctrl+Z` | Save / undo |
| `Space` / `M` / `L` | Play-pause / mute / loop | `,` / `.` · `[` / `]` | Frame step · speed |
| `F11` / `Esc` | Fullscreen / exit | `Ctrl+,` / `?` / `Q` | Settings / help / quit |

</details>

## License

MIT — see [LICENSE](LICENSE).
