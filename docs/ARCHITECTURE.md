# Architecture

## Full-session path

```text
display manager
  └── start-hyprmic
        └── cosmic-session Hyprland --config hyprmic-session.conf
              ├── Hyprland
              │     ├── native ext-workspace-v1
              │     ├── native ext-foreign-toplevel-list-v1
              │     ├── native image-copy-capture
              │     └── hyprmic.so
              │           ├── zcosmic_overlap_notify_v1
              │           ├── zcosmic_toplevel_info_v1
              │           ├── zcosmic_toplevel_manager_v1
              │           └── zcosmic_workspace_image_capture_source_manager_v1
              ├── cosmic-settings-daemon
              ├── cosmic-panel + applets
              ├── cosmic-notifications
              ├── cosmic-osd
              ├── cosmic-launcher
              └── other COSMIC session components
```

`cosmic-ext-alternative-startup` runs as a Hyprland `exec-once`. It supplies the
compositor-ready/session IPC and privileged-socket forwarding expected by
cosmic-session.

## Why a compositor plugin is required

A normal client or daemon cannot add a Wayland global to an already-running
compositor. COSMIC applets bind compositor globals during registry discovery, so
COSMIC-specific globals must be published from inside Hyprland. A Hyprland
plugin is the smallest viable integration point.

## Protocol ownership

Hyprmic does not proxy the Wayland connection. It creates extension objects that
refer to Hyprland's existing resources:

```text
ext_foreign_toplevel_handle_v1 resource
  └── Hyprland CWindow
        └── Hyprmic zcosmic_toplevel_handle_v1 extension

ext_workspace_handle_v1 resource
  └── Hyprland CWorkspace
        └── sent in zcosmic_toplevel_handle_v1.ext_workspace_enter

zwlr_layer_surface_v1 resource
  └── Hyprland CLayerSurface
        └── Hyprmic overlap notification subscription

ext_workspace_handle_v1 resource
  └── Hyprland CWorkspace / monitor
        └── native CImageCaptureSource fallback
```

This repo's own settings adapter (`CosmicInputSettings`) only covers
focus-follows-cursor/cursor-follows-focus; broader settings sync and
socketpair-supervised panel/notifications exist outside this repository. See
[Implementation layers](#implementation-layers).

## ABI boundary

The plugin accesses Hyprland internal resource maps. This is deliberate but
means the binary must be built against the exact running Hyprland headers and
recompiled after every Hyprland upgrade. `PLUGIN_API_VERSION` and the commit
hash check prevent a known-mismatched plugin from loading.

## Implementation layers

Hyprmic's COSMIC-on-Hyprland fusion is built from four kinds of pieces, only
three of which live in this repository:

1. **Hyprland plugin — `plugin/`.** Compiled into `hyprmic.so`, the only part
   that runs inside the compositor process. Implements the four COSMIC
   compositor globals listed above, plus a small `CosmicInputSettings`
   adapter that watches cosmic-config directly to make COSMIC Settings'
   "Focus follows cursor" / "Cursor follows focus" toggles take effect (see
   [compatibility matrix](COMPATIBILITY.md)).
2. **Compositor/decoration patches — `patches/`.** `hyprland-cosmic-compat.patch`
   and `hyprbars-direct-close.patch` change Hyprland's and hyprbars' own
   source trees directly, for behavior a plugin global cannot reach: DND
   lifecycle, output-management lifetime, truthful maximized state, floating
   edge layouts, and an in-process bar close action.
3. **Generic session integration — `scripts/`, `session/`, `systemd/user/`,
   `config/`.** Distro-agnostic shell scripts and systemd user units that
   start/stop either the recommended cosmic-session-managed session or the
   experimental overlay session. Deliberately minimal: this is the reference
   integration any distribution can use as-is, with no packaging system
   assumed.
4. **NixOS/home-manager packaging — not included in this repository.** A
   fuller integration exists in the author's personal NixOS flake
   configuration, which is not published as part of Hyprmic because it is
   host-specific (pinned local paths, PAM session setup, boot entries). It
   builds `hyprmic.so` as a Nix derivation against a pinned matching Hyprland
   build, and layers on top of this repo's session integration with two
   things not implemented here:
   - a richer supervisor that reproduces cosmic-session's private
     panel/notification socketpair contract for `cosmic-panel` and
     `cosmic-notifications` (this repo's `hyprmic-panel.service` and
     `hyprmic-notifications.service` start the same binaries but without that
     socketpair);
   - a broader COSMIC→Hyprland settings bridge covering theme, blur,
     rounding, gaps, xkb layout, autotile/floating-desktop toggling, titlebar
     buttons and monitor-layout persistence — a superset of the in-plugin
     `CosmicInputSettings` adapter, which only covers focus-follows-cursor and
     cursor-follows-focus.

   If you are not on that specific NixOS host, everything you need is in
   layers 1–3; there is no Nix requirement to run Hyprmic.
