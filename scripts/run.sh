#!/usr/bin/env bash
set -euo pipefail

config=${1:-Release}
if [[ $# -gt 1 || ( $config != Release && $config != Debug ) ]]; then
    echo "Usage: $0 [Release|Debug]" >&2
    exit 2
fi

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cli="$root/build/macos/$config/samples/cognition_cli/cognition_cli"
if [[ ! -x "$cli" ]]; then
    echo "Missing cognition_cli. Run ./scripts/build-macos.sh $config first." >&2
    exit 1
fi
if ! command -v pi >/dev/null 2>&1; then
    echo 'Cannot find pi. Add the Pi CLI to PATH before starting cognition_cli.' >&2
    exit 1
fi
exec "$cli"
