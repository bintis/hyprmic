# Changelog

## 0.2.0 — research-driven protocol prototype

- Replaced the duplicated workspace/event daemon architecture with Hyprland's
  native `ext-workspace-v1` and `ext-foreign-toplevel-list-v1` implementations.
- Added compositor-side `zcosmic_overlap_notify_v1` layer overlap reporting.
- Added a v2/v3 subset of `zcosmic_toplevel_info_v1`.
- Added a v4 subset of `zcosmic_toplevel_manager_v1`.
- Added a full COSMIC session launcher using cosmic-session and
  cosmic-ext-alternative-startup.
- Added runtime protocol probing, install/uninstall scripts, source pins, and a
  compatibility/research report.
- Removed the custom OSD D-Bus bridge from the primary path; cosmic-osd already
  observes audio/settings state directly.

## 0.1.0

- Initial event-forwarding plugin, daemon, control utility and shell component
  launch experiments.
