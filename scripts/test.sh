#!/usr/bin/env bash
set -euo pipefail

suite=all
case ${1:-} in
    all|cognition|contracts|sense) suite=$1; shift ;;
esac
config=${1:-Release}
if [[ $# -gt 1 || ( $config != Release && $config != Debug ) ]]; then
    echo "Usage: $0 [all|cognition|contracts|sense] [Release|Debug]" >&2
    exit 2
fi

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build="$root/build/macos/$config"
if [[ ! -f "$build/CTestTestfile.cmake" || ! -x "$build/tests/crescent_tests" ]]; then
    echo "Missing crescent_tests or CTest configuration. Run ./scripts/build-macos.sh $config first." >&2
    exit 1
fi
cd "$build"

# Check registration even on CTest versions without --no-tests=error.
required=(contract_tests cognition_tests sense_tests)
case $suite in
    sense) required=(sense_tests) ;;
    cognition) required=(cognition_tests) ;;
    contracts) required=(contract_tests) ;;
esac
tests=$(ctest -N)
for name in "${required[@]}"; do
    if ! grep -Eq "Test +#[0-9]+: ${name}$" <<< "$tests"; then
        echo "CTest did not register $name. Run ./scripts/build-macos.sh $config first." >&2
        exit 1
    fi
done

if [[ $suite == all ]]; then
    exec ctest --output-on-failure
fi
exec ctest --output-on-failure -R "^${required[0]}$"
