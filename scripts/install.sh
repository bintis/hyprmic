#!/usr/bin/env bash
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
config_home="${XDG_CONFIG_HOME:-$HOME/.config}"
lib_home="${HYPRMIC_LIB_HOME:-$HOME/.local/lib/hyprland}"
bin_home="${HYPRMIC_BIN_HOME:-$HOME/.local/bin}"

"$root/scripts/build.sh"

install -Dm755 "$root/build/plugin/hyprmic.so" "$lib_home/hyprmic.so"
install -Dm755 "$root/session/start-hyprmic" "$bin_home/start-hyprmic"

session_dir="$data_home/wayland-sessions"
mkdir -p "$session_dir"
sed "s|@START_HYPRMIC@|$bin_home/start-hyprmic|g" \
    "$root/session/hyprmic.desktop.in" > "$session_dir/hyprmic.desktop"
chmod 0644 "$session_dir/hyprmic.desktop"

hyprmic_config="$config_home/hypr/hyprmic"
mkdir -p "$hyprmic_config"
install -m644 "$root/config/hyprmic-session.conf" "$hyprmic_config/hyprmic-session.conf"
install -m644 "$root/config/hyprmic-overlay.conf" "$hyprmic_config/hyprmic-overlay.conf"
install -m644 "$root/config/example-keybinds.conf" "$hyprmic_config/example-keybinds.conf"

portal_dir="$config_home/xdg-desktop-portal"
mkdir -p "$portal_dir"
if [[ ! -e "$portal_dir/hyprland-portals.conf" ]]; then
    install -m644 "$root/config/hyprland-portals.conf" "$portal_dir/hyprland-portals.conf"
else
    printf 'Keeping existing portal config: %s\n' "$portal_dir/hyprland-portals.conf"
    printf 'Compare it with: %s\n' "$root/config/hyprland-portals.conf"
fi

unit_dir="$config_home/systemd/user"
mkdir -p "$unit_dir"
install -m644 "$root"/systemd/user/* "$unit_dir/"
if command -v systemctl >/dev/null 2>&1; then
    systemctl --user daemon-reload || true
fi

cat <<MSG
Hyprmic installed.

Full session:
  Log out, then select “Hyprmic” in the display manager.

Existing Hyprland session (experimental overlay):
  source = $hyprmic_config/hyprmic-overlay.conf

Optional key bindings:
  source = $hyprmic_config/example-keybinds.conf

Important: rebuild/reinstall Hyprmic after every Hyprland upgrade.
MSG
