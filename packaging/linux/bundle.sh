#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-"$ROOT/dist/linux-x86_64"}
ENGINE="$OUT/share/64rpm/engine"

if [ ! -x "$ROOT/app/build/rpm64-editor" ]; then
    echo "build the editor first: make app" >&2
    exit 1
fi

rm -rf "$OUT"
mkdir -p "$OUT/bin" \
         "$ENGINE/runtime/src" "$ENGINE/runtime/include" "$ENGINE/runtime/assets" \
         "$ENGINE/tools" "$ENGINE/docker" "$ENGINE/docs"

cp "$ROOT/app/build/rpm64-editor" "$OUT/bin/"
cp "$ROOT/runtime/Makefile" "$ENGINE/runtime/"
cp "$ROOT/runtime/src/main.c" "$ROOT/runtime/src/release.h" "$ENGINE/runtime/src/"
cp "$ROOT/runtime/include/rpm64.h" "$ENGINE/runtime/include/"
cp "$ROOT/runtime/assets/font.ttf" "$ROOT/runtime/assets/LICENSE-FiraSans.txt" "$ENGINE/runtime/assets/"
cp "$ROOT/tools/pack.py" "$ENGINE/tools/"
cp "$ROOT/docker/Dockerfile" "$ENGINE/docker/"
cp "$ROOT/docs/PLUGIN_ABI.md" "$ROOT/docs/USER_GUIDE.md" "$ROOT/docs/PACKAGING.md" \
   "$ROOT/docs/BUILDING.md" "$ROOT/docs/PLAN.md" "$ROOT/docs/RELEASE_NOTES.md" "$ENGINE/docs/"
cp "$ROOT/LICENSE" "$OUT/"
cp -r "$ROOT/packaging/licenses" "$OUT/"

cat > "$OUT/run.sh" <<'EOF'
#!/bin/sh
here=$(cd "$(dirname "$0")" && pwd)
exec "$here/bin/rpm64-editor" "$@"
EOF
chmod +x "$OUT/run.sh" "$OUT/bin/rpm64-editor"

cat > "$OUT/README.txt" <<'EOF'
64RPM 1.0.0 portable Linux bundle

Requirements:
  - Qt 6 runtime (Quick, Quick Controls 2, SQL with the SQLite driver)
  - zip and unzip (project bundles)
  - Docker (for libdragon builds)
  - ffmpeg/ffplay for non-WAV imports and preview

Run:
  ./run.sh
  ./run.sh --build /path/to/release
  ./run.sh --version

First run: on the Build page, set the Docker image name (default rpm64-builder)
and press "Build image" once. Then build releases.

Docs:
  share/64rpm/engine/docs/
EOF

echo "wrote $OUT"
