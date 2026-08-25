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
| Workspace previews | Hyprmic + Hyprland image-copy-capture | Partial | Workspace sources use the workspace monitor; inactive workspaces are not rendered offscreen. |
| Screenshot UI | COSMIC + xdg portal | Native | Route Screenshot/ScreenCast to xdg-desktop-portal-hyprland. |
| OSD audio event source | PipeWire/COSMIC audio client | Native | `wpctl` changes should be observed by cosmic-osd. |
| Panel/dock overlap rectangles | Hyprmic overlap protocol | Implemented | Layer-to-layer overlaps, repeated updates, and leave events. |
| Toplevel state/output/geometry | Hyprmic toplevel-info | Partial | v2/v3 path; activated/fullscreen/minimized, one output, ext workspace. |
| Activate/close/fullscreen/maximize | Hyprmic toplevel manager | Implemented | Direct mapping to Hyprland window APIs. |
| Minimize/unminimize | Hyprmic toplevel manager | Partial | Mapped to Hyprland hidden state plus backend minimize hint. |
| Move window to ext workspace | Hyprmic toplevel manager | Implemented | Uses Hyprland's native ext-workspace object mapping. |
| Sticky window | — | Deferred | COSMIC sticky and Hyprland floating pin semantics differ. |
| Legacy COSMIC workspace protocol | — | Deferred | Current applets use ext-workspace-v1. |
| Toplevel overlap events | — | Deferred | Layer overlap is sufficient for the current OSD placement path. |
| COSMIC corner-radius hints | — | Deferred | Cosmetic; the settings adapter maps the active theme radius to Hyprland globally. |
| COSMIC output management/settings | Hyprland wlr output management + adapter | Partial | COSMIC Settings applies changes live through the native wlr protocol; the adapter persists mode/position/scale/transform/VRR. |
| COSMIC frosted transparency | Hyprland background-effect + adapter | Implemented | Clients request blur regions natively; the adapter enables and sizes compositor blur from the active COSMIC theme. |
| Panel privileged applet sockets | Hyprland compatibility patch | Implemented | COSMIC Panel security contexts retain foreign-toplevel/workspace globals; unrelated sandbox contexts remain filtered. |
| Full desktop Files mode | — | Deferred | Intentionally outside v0.2 scope. |

## Version expectations

The project targets current development-era protocol implementations. A distro
Hyprland package may lack ext-workspace or image-copy-capture even when the
latest source has it. Run `scripts/probe-runtime.sh` inside the target session
before debugging COSMIC applets.
