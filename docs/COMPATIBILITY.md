# Compatibility matrix

Status values:

- **Native**: supplied by Hyprland or a standard desktop service.
- **Implemented**: supplied by the Hyprmic plugin.
- **Partial**: useful subset implemented, with documented semantic gaps.
- **Deferred**: not implemented in v0.2.

| Capability | Provider | Status | Notes |
|---|---|---:|---|
| Layer-shell panel/OSD surfaces | Hyprland | Native | COSMIC clients create ordinary layer surfaces. |
| Workspace enumeration/activation | Hyprland `ext-workspace-v1` | Native | No Hyprmic workspace daemon is required. |
| Window title/app ID/list | Hyprland `ext-foreign-toplevel-list-v1` | Native | Used as the base object by COSMIC app-list. |
| Window previews | Hyprland image-copy-capture | Native | Requires a sufficiently recent Hyprland build. |
| Workspace previews | Hyprmic + Hyprland image-copy-capture | Partial | Workspace sources use the workspace monitor and advertise COSMIC's required ABGR8888 capture format; inactive workspaces are not rendered offscreen. |
| Screenshot UI | COSMIC + xdg portal + Hyprland patch | Implemented | Route Screenshot/ScreenCast to xdg-desktop-portal-hyprland; pointer focus is re-evaluated when a transient region selector closes so the desktop icon layer remains interactive. |
| OSD audio event source | PipeWire/COSMIC audio client | Native | `wpctl` changes should be observed by cosmic-osd. |
| Panel/dock overlap rectangles | Hyprmic overlap protocol | Implemented | Layer-to-layer overlaps, repeated updates, and leave events. |
| Toplevel state/output/geometry | Hyprmic toplevel-info | Partial | v2/v3 path; activated/fullscreen/minimized, one output, ext workspace; `done` is emitted only for real state batches. |
| Activate/close/fullscreen/maximize | Hyprmic toplevel manager | Implemented | Direct mapping to Hyprland window APIs. |
| Minimize/unminimize | Hyprmic toplevel manager | Partial | Mapped to Hyprland hidden state plus backend minimize hint. |
| Move window to ext workspace | Hyprmic toplevel manager | Implemented | Uses Hyprland's native ext-workspace object mapping. |
| Sticky window | — | Deferred | COSMIC sticky and Hyprland floating pin semantics differ. |
| Legacy COSMIC workspace protocol | — | Deferred | Current applets use ext-workspace-v1. |
| Toplevel overlap events | — | Deferred | Layer overlap is sufficient for the current OSD placement path. |
| COSMIC corner-radius hints | — | Deferred | Cosmetic; the settings adapter maps the active theme radius to Hyprland globally. |
| COSMIC output management/settings | Hyprland wlr output management + adapter | Partial | COSMIC Settings applies changes live through the native wlr protocol; partial configurations preserve omitted live fields, pointer focus is recomputed after layout changes, and the adapter persists mode/position/scale/transform/VRR. |
| COSMIC "Focus follows cursor" / "Cursor follows focus" | Hyprmic input-settings adapter | Partial | COSMIC Settings' Input page writes straight to cosmic-config, which only cosmic-comp itself watches; the adapter watches the same value files and applies focus-follows-cursor onto `input:follow_mouse` live, and reproduces cursor-follows-focus by warping the pointer to the newly active window. The COSMIC delay-in-ms field has no native Hyprland equivalent and is not applied. |
| COSMIC frosted transparency | Hyprland background-effect + adapter | Implemented | Clients request blur regions natively; the adapter enables and sizes compositor blur from the active COSMIC theme, while the Hyprland patch keeps XDG maximized state truthful so ordinary tiled windows do not fall back to COSMIC's opaque maximized style. |
| Floating window title bars | Client CSD + Hyprland/hyprbars patches | Implemented | Unmaximized applications receive truthful XDG state and may draw their own controls; hyprbars supplies missing decorations and handles `hyprmic:close` in-process instead of spawning `hyprctl`. |
| Floating edge layouts | Hyprland compatibility patch | Implemented | Top, side and corner drops produce full, half and quarter layouts using configured snap gaps; up to three companion windows fill the remaining slots; a translucent Aero-Snap-style preview of the drop target is drawn under the dragged window while hovering a snap zone. |
| Panel privileged applet sockets | Hyprland compatibility patch | Implemented | COSMIC Panel security contexts retain foreign-toplevel/workspace globals; unrelated sandbox contexts remain filtered. |
| Full desktop Files mode | — | Deferred | Intentionally outside v0.2 scope. |

Rows attributed to "Hyprmic" above cover only what ships in this repository's
plugin and patches. A separate, unpublished NixOS integration extends the
input-settings and output-management rows further (full theme/blur/monitor
sync, socket-supervised panel/notifications); see
[Implementation layers](ARCHITECTURE.md#implementation-layers) for the exact
boundary.

## Version expectations

The project targets current development-era protocol implementations. A distro
Hyprland package may lack ext-workspace or image-copy-capture even when the
latest source has it. Run `scripts/probe-runtime.sh` inside the target session
before debugging COSMIC applets.
