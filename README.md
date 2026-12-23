# Nemo 3D Preview

[Releases](https://github.com/GeoLMg/nemo-3d-preview/releases) · [Инструкция на русском](README.ru.md) · [GPL-3.0-only](LICENSE)

![A gear rendered by Nemo 3D Preview](example.png)

See STL, OBJ and 3MF models as thumbnails in Nemo on Linux. The XDG
thumbnailer runs on demand, works offline and needs no GPU, display server
or background service. It works in both Wayland and X11 sessions.
This project provides thumbnails only. It leaves the spacebar viewer unchanged.

## Install

Download the package for your system and SHA256SUMS from the same
[release](https://github.com/GeoLMg/nemo-3d-preview/releases/latest).
In the download directory, run `sha256sum --ignore-missing -c SHA256SUMS`.
Check that the package you intend to install is listed as OK.

**Arch Linux (x86_64)**

```sh
sudo pacman -U ./nemo-3d-preview-*.pkg.tar.zst
```

**Debian 13 (amd64)**

```sh
sudo apt install ./nemo-3d-preview_*_amd64.deb
```

Keep only the desired package version in that directory. Open a local folder
in Nemo's icon view. If Nemo was running during installation, finish any file
operations before quitting with `nemo -q`, then reopen it.

## Missing thumbnails

1. Enable thumbnails for local files in Nemo preferences. Check the file size
   limit. To allow files up to 100 MiB for **all** Nemo thumbnailers, run
   `gsettings set org.nemo.preferences thumbnail-limit 104857600`.
2. Run `gio info -a standard::content-type ./part.3mf`. Expected MIME types
   are `model/3mf`, `model/stl` and `model/obj`.
3. Test the renderer with `nemo-3d-thumbnailer 256 ./part.3mf ./preview.png`.
   Nemo manages the XDG cache, including failed attempts. If the PNG looks
   correct after an upgrade, try a copy of the model with a new filename.

## Formats and limits

- Binary and ASCII STL. OBJ supports negative indices and uses fan
  triangulation, which can misrepresent concave faces.
- 3MF uses a package-local PNG cover when available (up to 16 MiB and
  4096 × 4096). This may show the first plate. Otherwise the renderer reads
  meshes, components, transforms and references to other model parts in the ZIP.
- Meshes use flat shading, depth testing and antialiasing on a transparent
  background. External textures and slicer settings are ignored.
- Limits per process include 256 MiB input, 128 MiB of expanded model parts,
  1.5 million triangles, 768 MiB address space, 12 CPU seconds and 20 seconds
  elapsed. Highly complex models may fail earlier. Output sizes range from
  1 to 1024 pixels.

## Build and test

On Arch install base-devel and run `makepkg -si` as a regular user.
On Debian 13 run the following from the source directory.

```sh
sudo apt install build-essential debhelper pkg-config libglm-dev libarchive-dev libxml2-dev libpng-dev python3
dpkg-buildpackage -us -uc -b
sudo apt install ../nemo-3d-preview_*_amd64.deb
```

The renderer uses C++17, GLM, libarchive, libxml2 and libpng. Both packages
use shared-mime-info. Run `make check` for offline tests. With the package,
Cinnamon Desktop introspection bindings and PyGObject installed, run
`XDG_CACHE_HOME="$(mktemp -d)" python3 test_nemo.py` to test MIME detection,
thumbnail generation and cache invalidation.

## Releases

GitHub Actions builds and tests both packages on pull requests and pushes to
main. To publish a release, update PKGBUILD and debian/changelog, refresh
the PKGBUILD checksums if sources changed, commit and push. Push a tag
matching `vMAJOR.MINOR.PATCH`. The workflow takes the package version from
the tag and publishes both installers and SHA256SUMS after both jobs pass.

## Uninstall

Run `sudo pacman -R nemo-3d-preview` on Arch or
`sudo apt purge nemo-3d-preview` on Debian. Nemo retains its shared cache.

Licensed under the [GNU General Public License, version 3 only](LICENSE).
