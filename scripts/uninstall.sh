#!/usr/bin/env bash
set -euo pipefail

data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
config_home="${XDG_CONFIG_HOME:-$HOME/.config}"
lib_home="${HYPRMIC_LIB_HOME:-$HOME/.local/lib/hyprland}"
bin_home="${HYPRMIC_BIN_HOME:-$HOME/.local/bin}"

rm -f "$lib_home/hyprmic.so"
rm -f "$bin_home/start-hyprmic"
rm -f "$data_home/wayland-sessions/hyprmic.desktop"
rm -rf "$config_home/hypr/hyprmic"
rm -f "$config_home/systemd/user"/hyprmic-{overlay.target,settings-daemon.service,notifications.service,panel.service,osd.service}

if command -v systemctl >/dev/null 2>&1; then
    systemctl --user daemon-reload || true
fi

echo 'Hyprmic files removed. Existing portal configuration was left untouched.'
