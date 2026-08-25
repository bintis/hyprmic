# Hyprmic related-project research

Research date: 2026-08-25

## Executive conclusion

A complete user-space bridge is not the right architecture. Current COSMIC and
Hyprland already share several standard Wayland protocols. Hyprmic should reuse
those native implementations and add only the COSMIC-specific compositor
extensions that shell clients still require.

The revised boundary is:

```text
COSMIC shell clients
├── ext-workspace-v1 ------------------------> Hyprland native
├── ext-foreign-toplevel-list-v1 ------------> Hyprland native
├── ext-image-copy-capture-v1 ---------------> Hyprland native
├── zcosmic-overlap-notify-v1 ---------------> Hyprmic plugin
├── zcosmic-toplevel-info-v1 ----------------> Hyprmic plugin
└── zcosmic-toplevel-manager-v1 -------------> Hyprmic plugin
```

## Projects reviewed

### cosmic-ext-extra-sessions

Repository: <https://github.com/Drakulix/cosmic-ext-extra-sessions>

This is the closest existing project. It packages COSMIC sessions using Sway,
Niri, and Miracle-WM instead of cosmic-comp. It demonstrates that the shell can
run on another compositor when the session-startup handshake is supplied. The
repository explicitly declines Hyprland support, so Hyprmic is not duplicating
an existing supported Hyprland implementation.

Reusable decisions:

- Let `cosmic-session` remain the process/session manager.
- Start the alternative compositor through `cosmic-session <compositor>`.
- Signal compositor readiness through `cosmic-ext-alternative-startup`.
- Treat compositor-specific settings synchronization as a separate adapter.

### cosmic-ext-alternative-startup

Repository: <https://github.com/Drakulix/cosmic-ext-alternative-startup>

This implements the compositor IPC expected by cosmic-session and forwards
requests for privileged Wayland connections to the normal compositor socket.
Hyprmic therefore does not need to recreate this handshake in its plugin or
background daemon.

Hyprmic integration:

```text
cosmic-session Hyprland --config hyprmic-session.conf
       │
       └── Hyprland exec-once: cosmic-ext-alternative-startup
```

### cosmic-session

Repository: <https://github.com/pop-os/cosmic-session>

Current cosmic-session accepts the compositor executable as its first argument,
waits for compositor-provided environment/socket readiness, starts
cosmic-settings-daemon, then starts panel, notifications, launcher, workspaces,
OSD, background and other shell components.

Consequence: full-session mode is more correct than manually launching each
component because cosmic-session also establishes the paired notification
sockets and startup ordering.

### cosmic-applet-workspaces

Repository path:
<https://github.com/pop-os/cosmic-applets/tree/master/cosmic-applet-workspaces>

The current applet uses `ext-workspace-v1`, not a required COSMIC-only workspace
protocol. Current Hyprland implements `ext-workspace-v1`, including workspace
activation and output groups. The old v0.1 event/JSON workspace bridge was
therefore redundant and has been removed from the core architecture.

### cosmic-app-list

Repository path:
<https://github.com/pop-os/cosmic-applets/tree/master/cosmic-app-list>

The app list combines:

- `ext-foreign-toplevel-list-v1` for identifier, title and app ID;
- `ext-workspace-v1` for active-workspace filtering;
- `zcosmic-toplevel-info-v1` for state, output, geometry and workspace links;
- `zcosmic-toplevel-manager-v1` for activate/minimize/close/fullscreen actions;
- image-copy-capture protocols for previews.

Hyprland already supplies the first, second and preview-related standard
protocols. The v0.2 plugin implements the two COSMIC toplevel extensions as a
focused compatibility subset.

### cosmic-osd

Repository: <https://github.com/pop-os/cosmic-osd>

The OSD surface is a layer-shell client. Volume events are obtained from the
COSMIC audio client/PipeWire state; brightness and related events are obtained
from settings-daemon and UPower subscriptions. It does not need Hyprland to
emit an ad-hoc OSD command.

Its compositor-specific dependency is principally overlap notification, used to
move the OSD away from panels/docks. Hyprmic v0.2 implements layer-surface
`zcosmic_overlap_notify_v1` events. Toplevel overlap events are deferred because
the current OSD path filters for panel/dock/exclusive layer surfaces.

### Hyprland protocol implementations

Repository: <https://github.com/hyprwm/Hyprland>

Current Hyprland includes native implementations of:

- `ext-workspace-v1`;
- `ext-foreign-toplevel-list-v1`;
- output and foreign-toplevel image capture;
- layer-shell;
- standard screenshot/screencast portal integration through
  xdg-desktop-portal-hyprland.

Hyprmic uses the existing Hyprland resource maps to associate COSMIC extension
objects with the exact native ext-foreign-toplevel, ext-workspace, wl_output and
layer-shell objects already visible to the same client.

## Searches that did not find a maintained equivalent

Repository/code searches for combinations of Hyprland with
`zcosmic_toplevel_info_v1`, `zcosmic_toplevel_manager_v1`, and
`zcosmic_overlap_notify_v1` did not identify a maintained plugin implementing
this compatibility layer as of the research date. This is not proof that no
private or experimental implementation exists.

## Design changes from v0.1

Removed from the core path:

- duplicated workspace JSON state bridge;
- custom OSD D-Bus signal as the primary volume path;
- plugin-to-daemon forwarding for data already represented by standard Wayland
  protocols.

Added:

- compositor-side COSMIC Wayland globals;
- cosmic-session/alternative-startup integration;
- runtime protocol probing;
- a strict compatibility matrix and explicit subset documentation.

## Known research gaps

- Exact behavior on packaged Hyprland releases older than current main.
- Runtime behavior of every COSMIC applet when the COSMIC protocol extensions
  are present but corner-radius/blur hints are absent.
- Correct long-term minimize semantics: Hyprland does not model minimization in
  exactly the same way as cosmic-comp.
- Full `toplevel_enter` overlap reporting and legacy protocol v1 clients.
- Multi-output hot-unplug while COSMIC extension objects retain old wl_output or
  ext-workspace resources.
