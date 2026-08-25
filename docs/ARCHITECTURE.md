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

The direct-session integration reproduces cosmic-session's private
panel/notification socketpair and runs a settings adapter. The adapter applies
COSMIC blur/radius/gap choices through Hyprland's Lua IPC and persists monitor
layouts applied through native `zwlr_output_manager_v1`.

## ABI boundary

The plugin accesses Hyprland internal resource maps. This is deliberate but
means the binary must be built against the exact running Hyprland headers and
recompiled after every Hyprland upgrade. `PLUGIN_API_VERSION` and the commit
hash check prevent a known-mismatched plugin from loading.
