# img-dzk

A fast, minimal, native Wayland/Hyprland image and video viewer built with C++20, Qt 6 Quick (custom Rune-inspired UI), `libmpv`, and native C++ image codecs — zero GNOME or KDE desktop bloat.

## Features

- **Wide native format support**
  - **Images:** PNG, JPEG, BMP, TIFF, TGA, ICO/ICNS, SVG/SVGZ, PPM/PGM/PBM/PNM, XBM/XPM, WebP, AVIF (`libavif`), HEIC/HEIF (`libheif`), JPEG XL (`libjxl`), and Camera RAW (`libraw_r`: DNG, CR2, CR3, NEF, ARW, RAF, ORF, RW2, PEF, SRW, RWL), with ICC color management via `lcms2`.
  - **Animations:** GIF, animated WebP (`libwebpdemux`), and APNG.
  - **Video:** Embedded `libmpv` OpenGL player (MP4, MKV, WebM, MOV, AVI, WMV, FLV, OGV, TS, M2TS, 3GP, MPG, MPEG, etc.) with hardware decoding, autoplay, looping, frame stepping, speed control, and multi-track support. Lazy-initialized on the first video so launching images stays instant.
- **Persistent zoom & pan:** Lock your zoom level and pan offset when switching files (enabled by default, toggled with `Z`) — ideal for comics, manga, and pixel comparisons.
- **Smart single-instance tabbing:** Opening another file from an already-open folder reuses that tab and jumps straight to the file; opening from a different folder opens a new tab inside the same window. Use `--new-window` to force a separate window.
- **Rich tabbed info sidebar (`I`):**
  - **Overview:** File metadata, resolution, megapixels, aspect ratio, color space, bit depth, timestamps, permissions, and live RGB + luminance histogram.
  - **EXIF:** Camera summary strip, GPS coordinates with click-to-copy, and searchable full EXIF table.
  - **Tags:** IPTC, XMP, and binary PNG text chunks (`tEXt` / `iTXt` / `zTXt`).
  - **Streams:** Container, duration, bitrate, and video/audio/subtitle stream details via `libavformat`.
- **Collapsible folder tree (`T`):** Lazy-loading directory tree with quick-jump buttons (`Home`, `Pictures`, `Downloads`, `Videos`, `/`), middle-click/Ctrl-click to open folders in a new tab, and an optional **Include subfolders** (recursive) toggle.
- **Auto-hiding bottom filmstrip (`B`):** Async thumbnails (cached in memory + on disk, including video frame previews), idle auto-hide, bottom-edge hover reveal, pin button, and permanent toggle.
- **Basic non-destructive editing:** Crop (with Free, 1:1, 4:3, 16:9, 3:2 presets), rotate 90° CW/CCW, flip H/V, resize, undo/redo, discard, copy to clipboard, move to trash, and atomic saves via `QSaveFile`.
- **Live Omarchy theme & Hyprland rounding:** Follows `~/.local/state/omarchy/current/theme/colors.toml` (dark & light) and `decoration:rounding` via Hyprland's event socket with zero polling.
- **Dotfiles-friendly config:** Auto-reloading TOML configuration at `~/.config/img-dzk/config.toml` plus an in-app Settings dialog (`Ctrl+,`) with interactive keybind recording.

## Build, Test & Install

```bash
./bin/build
./bin/test -V
cmake --install build --prefix ~/.local
```

This installs `~/.local/bin/img-dzk`, `~/.local/share/applications/img-dzk.desktop`, and `~/.local/share/icons/hicolor/scalable/apps/img-dzk.svg`.

Run with `--new-window` to bypass single-instance reuse:

```bash
img-dzk --new-window path/to/image.png
```

## Configuration

Edit `~/.config/img-dzk/config.toml` directly (reloads live) or use the in-app Settings dialog (`Ctrl+,`). Sections: `[viewer]`, `[video]`, `[interface]`, and `[keybinds]`.

Default folder scanning is **single-folder only** with natural sorting (`page2.png < page10.png`). Toggle **Include subfolders** from the bottom of the folder tree sidebar or in Settings.

## Default Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Ctrl+Right` / `Ctrl+Left` | Next / previous file |
| `Ctrl+Home` / `Ctrl+End` | First / last file |
| `Arrows` | Pan image · Seek ±5s (`Left`/`Right`) & volume ±5% (`Up`/`Down`) on video |
| `Shift+Arrows` | Fast pan (images) |
| `Wheel` / `+` / `=` / `-` | Zoom toward cursor |
| `0` / `F` | Fit to window |
| `1` | Actual size (100%) |
| `W` | Fit to width (comics) |
| `Z` | Toggle zoom & pan lock (persistence) |
| `C` | Crop image (`Enter` apply, `Esc` cancel) |
| `R` / `Shift+R` | Rotate 90° CW / CCW |
| `H` / `V` | Flip horizontal / vertical |
| `Shift+S` | Resize dialog |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as (atomic) |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo edit |
| `Ctrl+C` / `Ctrl+Shift+C` | Copy image / copy file path |
| `Delete` | Move file to trash |
| `I` | Toggle info sidebar |
| `T` | Toggle folder tree sidebar |
| `B` | Toggle bottom filmstrip |
| `F11` | Toggle fullscreen |
| `Ctrl+O` / `Ctrl+Shift+O` | Open file / open folder (Wayland portal) |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Next / previous folder tab |
| `Ctrl+W` | Close active tab |
| `Space` | Play / pause (video & animated images) |
| `M` | Mute / unmute video |
| `L` | Toggle video loop |
| `,` / `.` | Previous / next video frame |
| `[` / `]` | Decrease / increase playback speed |
| `Ctrl+,` | Open settings |
| `?` | Show shortcuts overlay |
| `Q` / `Ctrl+Q` | Quit |

## License

MIT — see [LICENSE](LICENSE).
