#!/usr/bin/env bash
set -euo pipefail

suite=all
case ${1:-} in
    all|cognition|contracts|sense|integration) suite=$1; shift ;;
esac
config=${1:-Release}
if [[ $# -gt 1 || ( $config != Release && $config != Debug ) ]]; then
    echo "Usage: $0 [all|cognition|contracts|sense|integration] [Release|Debug]" >&2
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
required=(contract_tests cognition_tests sense_tests integration_tests)
args=(--output-on-failure)
if [[ $suite != all ]]; then
    if [[ $suite == contracts ]]; then suite=contract; fi
    required=("${suite}_tests")
    args+=(-R "^${required[0]}$")
fi
tests=$(ctest -N)
for name in "${required[@]}"; do
    if [[ $(grep -Ec "Test +#[0-9]+: ${name}$" <<< "$tests" || true) != 1 ]]; then
        echo "Expected exactly one $name. Run ./scripts/build-macos.sh $config first." >&2
        exit 1
    fi
done

# CTest can return success even if a required test was skipped.
status=0
results=$(ctest "${args[@]}") || status=$?
printf '%s\n' "$results"
if (( status != 0 )); then exit "$status"; fi
for name in "${required[@]}"; do
    if ! grep -Eq "Test +#[0-9]+: ${name} +[.]+ +Passed[[:space:]]" <<< "$results"; then
        echo "Missing Passed result for $name." >&2
        exit 1
    fi
done
