#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# License compliance checks: every third-party package has a notice entry and a
# non-empty license text, and built bundles ship the licenses directory.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
LIC=packaging/licenses
status=0

for f in LGPL-3.0-only.txt QT-NOTICE.txt THIRD-PARTY-NOTICES.txt; do
    if [ ! -s "$LIC/$f" ]; then
        echo "missing $LIC/$f"
        status=1
    fi
done

for dir in "$LIC"/third-party/*/; do
    p=$(basename "$dir")
    if [ -z "$(ls -A "$dir")" ]; then
        echo "empty license directory: third-party/$p"
        status=1
    fi
    if ! grep -q -e "third-party/$p/" -e "- $p " "$LIC/THIRD-PARTY-NOTICES.txt"; then
        echo "no notice entry for third-party/$p"
        status=1
    fi
done

while read -r p; do
    if [ ! -d "$LIC/third-party/$p" ]; then
        echo "no license texts for listed package: $p"
        status=1
    fi
done < <(awk '/^Linux bundles$/{f=1;next} /^Windows bundle$/{f=0} f' \
    "$LIC/THIRD-PARTY-NOTICES.txt" | sed -n 's/^- \([^ ]*\) .*/\1/p')

check_bundle() {
    if [ -d "$1" ] && [ ! -s "$1/licenses/THIRD-PARTY-NOTICES.txt" ]; then
        echo "bundle missing licenses: $1"
        status=1
    fi
}

check_bundle dist/linux-x86_64
for d in dist/AppDir-*/usr/share/doc/64rpm; do
    if [ -d "$d" ] && [ ! -s "$d/licenses/THIRD-PARTY-NOTICES.txt" ]; then
        echo "bundle missing licenses: $d"
        status=1
    fi
done

if [ "$status" -eq 0 ]; then
    echo "licenses: ok"
fi
exit "$status"
