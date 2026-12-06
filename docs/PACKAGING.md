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

AppImage packaging was attempted with linuxdeploy. Its bundled `strip` rejected
current distro libraries, so AppImage is deferred. Use the directory bundle, or
add a linuxdeploy step with a matching toolchain.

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
`dist\windows-x86_64\`. Zip that folder.

CI builds the same bundle on `windows-2022` and uploads `64rpm-windows`.

## CI

`.github/workflows/build.yml`:

- Linux: Qt 6.8.3, build, bundle, upload.
- Windows: Qt 6.8.3 MinGW, build, windeployqt, upload.
- ROM: build the pinned Docker image and the demo release, upload the `.z64`.

## Requirements on target machines

- Docker for N64 builds. The first build creates the builder image from the
  bundled `docker/Dockerfile`.
- `ffmpeg` and `ffplay` for non-WAV imports and preview.
- `zip` and `unzip` for `.rpm64` project bundles.
- Ares for testing the ROM.
