#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

command -v wayland-scanner >/dev/null 2>&1 || {
    echo 'wayland-scanner is required' >&2
    exit 2
}

for xml in "$root"/plugin/protocols/*.xml; do
    stem="$(basename "$xml" .xml)"
    wayland-scanner private-code "$xml" "$out/$stem.c"
    wayland-scanner server-header "$xml" "$out/$stem.h"
done

echo "Generated all vendored protocol bindings successfully."
