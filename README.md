# img-dzk

![img-dzk screenshot](docs/screenshot.png)

A fast, minimal, native Wayland/Hyprland image and video viewer built with C++20, Qt 6 Quick (custom Rune-inspired UI), `libmpv`, and native C++ image codecs — zero GNOME or KDE desktop bloat.

## Features

- **Wide native format support**
  - **Images:** PNG, JPEG, BMP, TIFF, TGA, ICO/ICNS, SVG/SVGZ, PPM/PGM/PBM/PNM, XBM/XPM, WebP, AVIF (`libavif`), HEIC/HEIF (`libheif`), JPEG XL (`libjxl`), and Camera RAW (`libraw_r`: DNG, CR2, CR3, NEF, ARW, RAF, ORF, RW2, PEF, SRW, RWL), with ICC color management via `lcms2`.
  - **Animations:** GIF, animated WebP (`libwebpdemux`), and APNG.
  - **Video:** Embedded OpenGL `libmpv` player (MP4, MKV, WebM, MOV, AVI, WMV, FLV, OGV, TS, M2TS, 3GP, MPG, MPEG, etc.) with hardware decoding, autoplay, looping, frame stepping, speed control, fullscreen button (`Esc` / `F11`), auto-hiding player bar & cursor, and GPU-scaled zoom/pan (`Ctrl+Scroll`, `+`/`-`, click-drag). Lazy-initialized on the first video so launching images stays instant.
- **Persistent zoom & pan:** Lock your zoom level and pan offset when switching files with `Ctrl+Left/Right` or the filmstrip (enabled by default, toggled with `Z`) — ideal for comics, manga, and pixel comparisons. Opening a file from the left sidebar resets to auto-fit.
- **Smart single-instance tabbing:** Opening another file from an already-open folder reuses that tab and jumps straight to the file; opening from a different folder opens a new tab inside the same window. Use `--new-window` to force a separate window.
- **Rich tabbed info sidebar (`I`):**
  - **Overview:** File metadata, resolution, megapixels, aspect ratio, color space, bit depth, timestamps, permissions, and live RGB + luminance histogram.
  - **EXIF:** Camera summary strip, GPS coordinates with click-to-copy, and searchable full EXIF table (`exiv2`).
  - **Tags:** IPTC, XMP, and binary PNG text chunks (`tEXt` / `iTXt` / `zTXt`).
  - **Streams:** Container, duration, bitrate, and video/audio/subtitle stream details (`libavformat`).
- **Global sorting:** Changing the sort order in the top bar (`Name`, `Date Modified`, `Date Created`, `File Size`, `File Type`, Asc/Desc) updates the left sidebar tree, bottom filmstrip, and `Ctrl+Left/Right` navigation together.
- **Sidebar file tree (`T`):** Defaults to your home folder, lists both folders and media files (with creation date & file size), expands folders in-place without hijacking the canvas, and includes an optional async/cancellable **Include subfolders** (recursive) toggle that keeps files grouped by folder.
- **Auto-hiding bottom filmstrip (`B`):** Async thumbnails cached in memory and on disk (including video frame previews), narrow `8px` edge hotzone with configurable hover dwell delay (`420 ms` default), pin button, and permanent toggle.
- **Non-destructive crop-to-copy & basic editing:** Crop spawns inside your zoomed viewport and saves a sibling copy (`<name>_crop.<ext>`, never overwriting the original), with zoom-invariant drag/resize handles, `Ctrl+Scroll` zoom, and arrow-key panning. Also includes rotate 90° CW/CCW, flip H/V, resize, undo/redo, discard, copy image/path, move to trash, and atomic saves via `QSaveFile`.
- **Live Omarchy theme & Hyprland rounding:** Follows `~/.local/state/omarchy/current/theme/colors.toml` (dark & light) and `decoration:rounding` via Hyprland's event socket with zero polling.
- **Dotfiles-friendly config:** Auto-reloading TOML configuration at `~/.config/img-dzk/config.toml` plus an in-app **Settings** modal (`Ctrl+,`) with interactive keybind recording.

## Installation

### Dependencies

- **Arch / Omarchy:**
  ```bash
  sudo pacman -S --needed base-devel cmake ninja pkgconf qt6-base qt6-declarative \
    qt6-svg qt6-imageformats qt6-wayland mpv exiv2 libheif libavif libjxl \
    libwebp libraw lcms2 ffmpeg
  ```
- **Fedora:**
  ```bash
  sudo dnf install gcc-c++ cmake ninja-build pkgconf-pkg-config qt6-qtbase-devel \
    qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qtimageformats qt6-qtwayland-devel \
    mpv-libs-devel exiv2-devel libheif-devel libavif-devel libjxl-devel \
    libwebp-devel LibRaw-devel lcms2-devel ffmpeg-free-devel
  ```
- **Debian / Ubuntu:**
  ```bash
  sudo apt install build-essential cmake ninja-build pkg-config qt6-base-dev \
    qt6-declarative-dev qt6-svg-dev qt6-image-formats-plugins qt6-wayland-dev \
    libmpv-dev libexiv2-dev libheif-dev libavif-dev libjxl-dev libwebp-dev \
    libraw-dev liblcms2-dev libavformat-dev libavcodec-dev libavutil-dev libswscale-dev
  ```

### Option 1: Install script (recommended for any Linux distro)

Builds, installs to `~/.local`, and refreshes the desktop MIME database so **img-dzk** immediately appears in file browser **Open With** menus:

```bash
git clone https://github.com/Darkiu1337/img-dzk.git
cd img-dzk
./install.sh
```

Options:
- `./install.sh --set-default-images` — set `img-dzk` as default handler for image & RAW formats
- `./install.sh --set-default-videos` — set `img-dzk` as default handler for video formats
- `./install.sh --set-default` — set `img-dzk` as default for both images and videos
- `./install.sh --prefix /usr/local` — install to a custom prefix
- `./install.sh --uninstall` — remove installed files cleanly

### Option 2: Arch / Omarchy Package (`PKGBUILD`)

```bash
cd packaging/arch
makepkg -si
```

`pacman` installs the `.desktop` file, icon, binary, and refreshes the desktop MIME database automatically.

### Build & Test (Development)

```bash
./bin/build
./bin/test -V
```

Run with `--new-window` to bypass single-instance reuse:

```bash
img-dzk --new-window path/to/image.png
```

## Configuration

Edit `~/.config/img-dzk/config.toml` directly (reloads live) or use the in-app Settings dialog (`Ctrl+,`). Sections: `[viewer]`, `[video]`, `[interface]`, and `[keybinds]`.

Default folder scanning is **single-folder only** with natural sorting (`page2.png < page10.png`). Toggle **Include subfolders** from the bottom of the left sidebar or in Settings.

## Default Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Ctrl+Right` / `Ctrl+Left` | Next / previous file |
| `Ctrl+Home` / `Ctrl+End` | First / last file |
| `Arrows` | Pan image (including while cropping) · Seek ±5s (`Left`/`Right`) & volume ±5% (`Up`/`Down`) on video |
| `Shift+Arrows` | Fast pan (images & videos) |
| `Wheel` / `Ctrl+Scroll` / `+` / `=` / `-` | Zoom toward cursor (videos zoom with `Ctrl+Scroll` or `+`/`-`; plain scroll adjusts volume) |
| `0` / `F` | Fit to window (reset video zoom to 100%) |
| `1` | Actual size (100%) |
| `W` | Fit to width (comics) |
| `Z` | Toggle zoom & pan lock (persistence) |
| `C` | Crop image to a sibling copy (`Enter` apply, `Esc` cancel) |
| `R` / `Shift+R` | Rotate 90° CW / CCW |
| `H` / `V` | Flip horizontal / vertical |
| `Shift+S` | Resize dialog |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as (atomic) |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo edit |
| `Ctrl+C` / `Ctrl+Shift+C` | Copy image / copy file path |
| `Delete` | Move file to trash |
| `I` | Toggle info sidebar |
| `T` | Toggle files & folder tree sidebar |
| `B` | Toggle bottom filmstrip |
| `F11` / `Esc` | Toggle / exit fullscreen |
| `Ctrl+O` / `Ctrl+Shift+O` | Open file / open folder (Wayland portal) |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Next / previous folder tab |
| `Ctrl+W` | Close active tab |
| `Space` / still click | Play / pause (video & animated images; click-drag pans instead) |
| `M` | Mute / unmute video |
| `L` | Toggle video loop |
| `,` / `.` | Previous / next video frame |
| `[` / `]` | Decrease / increase playback speed |
| `Ctrl+,` | Open settings |
| `?` | Show shortcuts overlay |
| `Q` / `Ctrl+Q` | Quit |

## License

MIT — see [LICENSE](LICENSE).
