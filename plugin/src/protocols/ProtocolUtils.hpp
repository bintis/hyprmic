#pragma once

#include "../compat.hpp"

#include <wayland-server-core.h>

namespace Hyprmic::ProtocolUtils {

PHLWINDOW windowFromForeignToplevel(wl_resource* resource);
std::vector<wl_resource*> foreignToplevelResourcesFor(const PHLWINDOW& window, wl_client* client);
bool isLiveForeignToplevelResource(wl_resource* resource, wl_client* client);
void sendForeignToplevelDone(const PHLWINDOW& window, wl_client* client);
PHLWORKSPACE workspaceFromExtWorkspace(wl_resource* resource);
wl_resource* extWorkspaceResourceFor(const PHLWORKSPACE& workspace, wl_client* client);
void scheduleExtWorkspaceDone();
std::vector<wl_resource*> outputResourcesFor(const PHLMONITOR& monitor, wl_client* client);
SP<CLayerShellResource> layerShellResourceFromRaw(wl_resource* resource);
PHLLS layerViewForResource(const SP<CLayerShellResource>& resource);
std::optional<CBox> globalLayerBox(const PHLLS& layer);
std::optional<CBox> globalWindowBox(const PHLWINDOW& window);
std::optional<CBox> monitorRelativeWindowBox(const PHLWINDOW& window);
std::optional<CBox> intersect(const CBox& lhs, const CBox& rhs);
std::string layerIdentifier(const SP<CLayerShellResource>& layer);

} // namespace Hyprmic::ProtocolUtils
