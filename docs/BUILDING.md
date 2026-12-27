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
and `source/vita/`.

To publish a release, set the version in the Makefile, write
`docs/releases/v<version>.md`, and run `bash tools/make-release.sh` (with
`MAKEROM` and `BANNERTOOL` set); it builds the CIA, the .3dsx and
`SHA256SUMS` and prints the `gh release create` command.
