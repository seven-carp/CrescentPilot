#!/usr/bin/env bash
# Build the desktop CLI and run all tests. Usage: ./scripts/build-macos.sh [Release|Debug]
set -euo pipefail

config=${1:-Release}
if [[ $# -gt 1 || ( $config != Release && $config != Debug ) ]]; then
    echo "Usage: $0 [Release|Debug]" >&2
    exit 2
fi

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build="$root/build/macos/$config"
cli="$build/samples/cognition_cli/cognition_cli"

echo "==> Configure ($config)"
cmake -S "$root" -B "$build" -G 'Unix Makefiles' \
    -DCMAKE_BUILD_TYPE="$config" \
    -DCRESCENT_BUILD_PI=ON -DCRESCENT_BUILD_SAMPLES=ON -DBUILD_TESTING=ON

echo '==> Build libraries, CLI and tests'
cmake --build "$build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
if [[ ! -x "$cli" ]]; then
    echo "Missing executable: $cli" >&2
    exit 1
fi

echo '==> Run tests'
"$root/scripts/test.sh" all "$config"

printf '\nRun the CLI: %q %s\n' "$root/scripts/run.sh" "$config"
if ! command -v pi >/dev/null 2>&1; then
    echo 'Note: the CLI needs pi on PATH at runtime.' >&2
fi
