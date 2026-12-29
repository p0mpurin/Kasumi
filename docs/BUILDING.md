# Building Kasumi

[Back to the README](../README.md)

Install devkitPro with the 3DS packages (plus CMake):

```sh
pacman -S --needed 3ds-dev 3ds-curl 3ds-jansson 3ds-mbedtls 3ds-libopus 3ds-cmake
```

From devkitPro MSYS in the repository root, build the WebRTC transport once,
then the app:

```sh
bash tools/build-transport.sh
make
make cia MAKEROM=/path/to/makerom BANNERTOOL=/path/to/bannertool
```

`make` produces `Kasumi.3dsx`; `make cia` needs
[makerom](https://github.com/3DSGuy/Project_CTR) and
[bannertool](https://github.com/Steveice10/bannertool). How the stream,
pacing and input work is described in [TECHNICAL.md](TECHNICAL.md).

For the PS Vita, install [VitaSDK](https://vitasdk.org/) with
`vdpm curl opus`, then from the same shell:

```sh
bash tools/build-transport-vita.sh
bash tools/build-aecm-vita.sh
bash tools/build-vita.sh
```

`tools/build-vita.sh` produces `Kasumi.vpk`. The shared code lives in
`source/`; each console's side of `include/platform.h` is in `source/3ds/`
and `source/vita/` (`source/wiiu/` for the Wii U).

The Wii U version is in development and hasn't been tried on a console yet.
It needs devkitPro's `wiiu-dev`, `wiiu-curl`, `ppc-libopus`, `ppc-freetype`
and `ppc-libpng`:

```sh
bash tools/build-transport-wiiu.sh
bash tools/build-aecm-wiiu.sh
bash tools/build-wiiu.sh
```

That makes `Kasumi.wuhb`, for a console with Aroma (in `sd:/wiiu/apps/`) or
the Cemu emulator. Kasumi keeps its files in `sd:/kasumi`. In Cemu, use
`--force-interpreter` to try Steam Link: with its recompiler on, Cemu ends
the search for a PC too early.

To publish a release, set the version in the Makefile, write
`docs/releases/v<version>.md`, and run `bash tools/make-release.sh` (with
`MAKEROM` and `BANNERTOOL` set); it builds the CIA, the .3dsx and
`SHA256SUMS` and prints the `gh release create` command.
