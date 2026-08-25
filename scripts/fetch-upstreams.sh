#!/usr/bin/env bash
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
destination="${1:-$root/upstream-sources}"
mkdir -p "$destination"

while IFS=$'\t' read -r name url branch commit; do
    [[ -z "$name" || "$name" == \#* ]] && continue
    target="$destination/$name"
    if [[ ! -d "$target/.git" ]]; then
        git clone --filter=blob:none --no-checkout "$url" "$target"
    fi
    git -C "$target" fetch --depth=1 origin "$commit"
    git -C "$target" checkout --detach "$commit"
    printf '%-32s %s\n' "$name" "$(git -C "$target" rev-parse HEAD)"
done < "$root/upstreams.lock"
