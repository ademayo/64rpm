# Packaging

## Engine bundle

The editor looks for a bundled engine in this order:

1. `RPM64_ROOT` environment variable.
2. `<app-dir>/engine`.
3. `<app-dir>/../share/64rpm/engine`.
4. The repository root found by walking up from the app.

The engine is a directory containing `runtime/`, `tools/pack.py`, and
`docker/Dockerfile`. The Linux and Windows bundle scripts create it.

## Linux

```sh
make app
packaging/linux/bundle.sh
```

Output: `dist/linux-x86_64/` with the editor, engine, run script, and docs. The
target machine needs a Qt 6 runtime, Docker, and optionally ffmpeg.

CI uploads this directory as the `64rpm-linux` artifact.

## AppImage

```sh
make app
packaging/linux/appimage.sh
```

Output: `dist/64rpm-1.0.1-<arch>.AppImage`. CI builds `x86_64` and `aarch64` on
matching GitHub runners. The script downloads pinned linuxdeploy and
appimagetool tools for the host architecture, bundles Qt with the Qt plugin,
and skips the non-SQLite SQL drivers that have optional host dependencies.
`NO_STRIP=1` avoids the distro strip incompatibility; `APPIMAGE_EXTRACT_AND_RUN=1`
removes the FUSE requirement while building.

## Windows

From an MSYS2/MinGW Qt shell:

```powershell
mkdir app\build; cd app\build
qmake ..\64rpm.pro
mingw32-make -j%NUMBER_OF_PROCESSORS%
cd ..\..
packaging\windows\bundle.ps1
```

The script runs `windeployqt` and copies the engine. Output:
`dist\windows-x86_64\`. Zip that folder for the portable bundle.

The Windows job also builds an Inno Setup installer:

```powershell
choco install innosetup -y
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" `
  "/DMyAppVersion=1.0.1" "packaging\windows\installer.iss"
```

Output: `dist\64rpm-1.0.1-windows-x86_64-setup.exe`. CI uploads the bundle and
installer as `64rpm-windows`.

## CI

`.github/workflows/build.yml`:

- Linux: Qt 6.8.3, build, directory bundle, upload.
- AppImage: x86_64 and aarch64 runners, build, linuxdeploy Qt bundle, upload.
- Windows: Qt 6.8.3 MinGW, build, windeployqt, Inno Setup installer, upload.
- ROM: build the pinned Docker image and the demo release, upload the `.z64`
  plus the `licenses/` directory as one artifact.

## Licensing

Qt 6 is licensed under LGPLv3. The app links Qt dynamically; all bundles ship
`packaging/licenses/` (AppImage and Linux bundle: `share/doc/64rpm/licenses/`,
Windows: `licenses/`). It contains the Qt notice, the LGPLv3 text, Qt's own
third-party notices (`qt/`), and the third-party notices with license texts for
every bundled library. The demo ROM artifact ships the same directory next to
the ROM.

Run `scripts/license-check.sh` after packaging; CI runs it for Linux and
AppImage builds. Do not static-link Qt or bundle plugins without their license
texts. The notices explain how users can replace the Qt libraries, which LGPLv3
requires.

## Requirements on target machines

- Docker for N64 builds. The first build creates the builder image from the
  bundled `docker/Dockerfile`.
- `ffmpeg` and `ffplay` for non-WAV imports and preview.
- `zip` and `unzip` for `.rpm64` project bundles.
- Ares for testing the ROM.
