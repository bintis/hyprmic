#!/usr/bin/env bash
set -uo pipefail

printf '%-46s %s\n' 'CHECK' 'RESULT'
printf '%-46s %s\n' '-----' '------'

check_command() {
    local command_name="$1"
    if command -v "$command_name" >/dev/null 2>&1; then
        printf '%-46s %s\n' "command:$command_name" "$(command -v "$command_name")"
    else
        printf '%-46s %s\n' "command:$command_name" 'MISSING'
    fi
}

for cmd in Hyprland hyprctl cosmic-session cosmic-ext-alternative-startup \
           cosmic-panel cosmic-osd cosmic-notifications cosmic-settings-daemon \
           cosmic-screenshot wayland-info; do
    check_command "$cmd"
done

printf '%-46s %s\n' 'env:WAYLAND_DISPLAY' "${WAYLAND_DISPLAY:-UNSET}"
printf '%-46s %s\n' 'env:XDG_CURRENT_DESKTOP' "${XDG_CURRENT_DESKTOP:-UNSET}"
printf '%-46s %s\n' 'env:HYPRLAND_INSTANCE_SIGNATURE' "${HYPRLAND_INSTANCE_SIGNATURE:-UNSET}"

if command -v hyprctl >/dev/null 2>&1; then
    if hyprctl plugin list 2>/dev/null | grep -qi hyprmic; then
        printf '%-46s %s\n' 'plugin:hyprmic' 'LOADED'
    else
        printf '%-46s %s\n' 'plugin:hyprmic' 'NOT LOADED'
    fi
fi

if command -v wayland-info >/dev/null 2>&1 && [[ -n "${WAYLAND_DISPLAY:-}" ]]; then
    globals="$(wayland-info 2>/dev/null || true)"
    for interface in \
        ext_workspace_manager_v1 \
        ext_foreign_toplevel_list_v1 \
        ext_image_copy_capture_manager_v1 \
        ext_background_effect_manager_v1 \
        wp_color_manager_v1 \
        zcosmic_overlap_notify_v1 \
        zcosmic_toplevel_info_v1 \
        zcosmic_toplevel_manager_v1 \
        zcosmic_workspace_manager_v2 \
        zcosmic_workspace_image_capture_source_manager_v1 \
        cosmic_corner_radius_manager_v1; do
        if grep -q "interface: '$interface'" <<<"$globals" || grep -q "$interface" <<<"$globals"; then
            printf '%-46s %s\n' "wayland:$interface" 'PRESENT'
        else
            printf '%-46s %s\n' "wayland:$interface" 'MISSING'
        fi
    done
fi
