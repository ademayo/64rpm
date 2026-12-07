#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Static checks for the editor and host-side tooling. Missing tools are skipped.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

status=0
have() { command -v "$1" >/dev/null 2>&1; }

CXX_FILES=$(find app/src runtime/src examples/test-release/extras -type f \
    \( -name '*.cpp' -o -name '*.h' -o -name '*.c' \) ! -path '*/generated/*' | sort)

if have clang-format; then
    # shellcheck disable=SC2086
    if clang-format --dry-run --Werror $CXX_FILES 2>/tmp/rpm64-clang-format.log; then
        echo "clang-format: ok"
    else
        echo "clang-format: needs formatting (run 'make format')"
        head -20 /tmp/rpm64-clang-format.log
        status=1
    fi
else
    echo "clang-format: skipped (not installed)"
fi

if have clang-tidy && have pkg-config; then
    # shellcheck disable=SC2046
    TIDY_FLAGS=$(pkg-config --cflags Qt6Core Qt6Gui Qt6Quick Qt6QuickControls2 Qt6Sql)
    for file in app/src/*.cpp; do
        # shellcheck disable=SC2086
        if ! clang-tidy "$file" --quiet --header-filter="^$ROOT/app/src/" \
            -- -std=c++20 -fPIC $TIDY_FLAGS -Iapp/src; then
            status=1
        fi
    done
    echo "clang-tidy: done"
else
    echo "clang-tidy: skipped (clang-tidy/pkg-config not installed)"
fi

QMLLINT=$(command -v qmllint || true)
if [ -z "$QMLLINT" ] && [ -x /usr/lib/qt6/bin/qmllint ]; then
    QMLLINT=/usr/lib/qt6/bin/qmllint
fi
if [ -n "$QMLLINT" ]; then
    if (cd app/qml && "$QMLLINT" -I . Main.qml ReleasePage.qml TracksPage.qml NotesPage.qml ExtrasPage.qml BuildPage.qml components/*.qml); then
        echo "qmllint: ok"
    else
        status=1
    fi
else
    echo "qmllint: skipped (not installed)"
fi

if have shellcheck; then
    if shellcheck packaging/linux/*.sh scripts/*.sh; then
        echo "shellcheck: ok"
    else
        status=1
    fi
else
    echo "shellcheck: skipped (not installed)"
fi

if have python3; then
    if python3 -c 'import sys; [compile(open(p).read(), p, "exec") for p in sys.argv[1:]]' \
        tools/pack.py examples/test-release/generate.py; then
        echo "python syntax: ok"
    else
        status=1
    fi
else
    echo "python syntax: skipped (not installed)"
fi

if ! ./scripts/license-check.sh; then
    status=1
fi

exit $status
