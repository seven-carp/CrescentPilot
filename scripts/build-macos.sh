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
pi_build=${CRESCENT_BUILD_PI:-ON}
if [[ $pi_build != ON && $pi_build != OFF ]]; then
    echo 'CRESCENT_BUILD_PI must be ON or OFF.' >&2
    exit 2
fi
apps=(crescent_cli)
if [[ $pi_build == ON ]]; then apps+=(cognition_cli); fi

echo "==> Configure ($config)"
cmake -S "$root" -B "$build" -G 'Unix Makefiles' \
    -DCMAKE_BUILD_TYPE="$config" \
    -DCRESCENT_BUILD_PI="$pi_build" -DCRESCENT_BUILD_SAMPLES=ON -DBUILD_TESTING=ON

echo '==> Build libraries, CLI and tests'
cmake --build "$build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
for app in "${apps[@]}"; do
    if [[ ! -x "$build/samples/$app/$app" ]]; then
        echo "Missing executable: $build/samples/$app/$app" >&2
        exit 1
    fi
done

echo '==> Run tests'
"$root/scripts/test.sh" all "$config"

printf '\nRun CrescentPilot: %q crescent %s\n' "$root/scripts/run.sh" "$config"
if [[ $pi_build == ON ]]; then
    printf 'Run Pi chat: %q %s\n' "$root/scripts/run.sh" "$config"
    if ! command -v pi >/dev/null 2>&1; then
        echo 'Note: only cognition_cli needs pi on PATH at runtime.' >&2
    fi
fi
