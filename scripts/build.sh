#!/usr/bin/env bash
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${BUILD_DIR:-$root/build}"

missing=()
command -v cmake >/dev/null 2>&1 || missing+=(cmake)
command -v wayland-scanner >/dev/null 2>&1 || missing+=(wayland-scanner)
command -v pkg-config >/dev/null 2>&1 || missing+=(pkg-config)
if command -v pkg-config >/dev/null 2>&1 && ! pkg-config --exists hyprland; then
    missing+=(hyprland.pc)
fi
if command -v pkg-config >/dev/null 2>&1 && ! pkg-config --exists wayland-server; then
    missing+=(wayland-server.pc)
fi

if ((${#missing[@]})); then
    printf 'hyprmic: missing build requirements: %s\n' "${missing[*]}" >&2
    exit 2
fi

cmake -S "$root" -B "$build_dir" -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Release}"
cmake --build "$build_dir" -j"${JOBS:-$(nproc)}"
printf 'Built: %s\n' "$build_dir/plugin/hyprmic.so"
