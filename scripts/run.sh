#!/usr/bin/env bash
set -euo pipefail

app=cognition_cli
if [[ ${1:-} == crescent ]]; then
    app=crescent_cli
    shift
fi
config=${1:-Release}
if [[ $# -gt 1 || ( $config != Release && $config != Debug ) ]]; then
    echo "Usage: $0 [crescent] [Release|Debug]" >&2
    exit 2
fi

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cli="$root/build/macos/$config/samples/$app/$app"
if [[ ! -x "$cli" ]]; then
    echo "Missing $app. Run ./scripts/build-macos.sh $config first." >&2
    exit 1
fi
if [[ $app == cognition_cli ]] && ! command -v pi >/dev/null 2>&1; then
    echo 'Cannot find pi. Add the Pi CLI to PATH before starting cognition_cli.' >&2
    exit 1
fi
exec "$cli"
