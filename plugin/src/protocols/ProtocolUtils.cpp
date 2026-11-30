#include "ProtocolUtils.hpp"

#include <cmath>

namespace Hyprmic::ProtocolUtils {

PHLWINDOW windowFromForeignToplevel(wl_resource* resource) {
    if (!resource || !PROTO::foreignToplevel)
        return nullptr;
    return PROTO::foreignToplevel->windowFromHandleResource(resource);
}

std::vector<wl_resource*> foreignToplevelResourcesFor(const PHLWINDOW& window, wl_client* client) {
    std::vector<wl_resource*> resources;
    if (!window || !client || !PROTO::foreignToplevel)
        return resources;

    for (const auto& candidate : PROTO::foreignToplevel->m_handles) {
        if (!candidate || candidate->m_closed || !candidate->m_resource || !candidate->m_resource->resource())
            continue;
        if (candidate->m_resource->client() != client)
            continue;
        if (candidate->window() == window)
            resources.push_back(candidate->m_resource->resource());
    }

    return resources;
}

// ext_foreign_toplevel_handle_v1.done commits the pending state of a toplevel.
// cosmic-client-toolkit also commits the COSMIC extension state (state,
// output, workspace, geometry) only on this event: it reports a new toplevel
// at the first ext done that comes after the first COSMIC state event.
void sendForeignToplevelDone(const PHLWINDOW& window, wl_client* client) {
    if (!window || !client || !PROTO::foreignToplevel)
        return;

    for (const auto& candidate : PROTO::foreignToplevel->m_handles) {
        if (!candidate || candidate->m_closed || !candidate->m_resource || !candidate->m_resource->resource())
            continue;
        if (candidate->m_resource->client() != client || candidate->window() != window)
            continue;
        candidate->m_resource->sendDone();
    }
}

bool isLiveForeignToplevelResource(wl_resource* resource, wl_client* client) {
    if (!resource || !client || !PROTO::foreignToplevel)
        return false;

    for (const auto& candidate : PROTO::foreignToplevel->m_handles) {
        if (!candidate || candidate->m_closed || !candidate->m_resource)
            continue;
        if (candidate->m_resource->client() == client && candidate->m_resource->resource() == resource)
            return true;
    }

    return false;
}

PHLWORKSPACE workspaceFromExtWorkspace(wl_resource* resource) {
    if (!resource || !PROTO::extWorkspace)
        return nullptr;

    return PROTO::extWorkspace->workspaceFromHandle(resource);
}

wl_resource* extWorkspaceResourceFor(const PHLWORKSPACE& workspace, wl_client* client) {
    if (!workspace || !client || !PROTO::extWorkspace)
        return nullptr;

    for (const auto& candidate : PROTO::extWorkspace->m_workspaces) {
        if (!candidate || !candidate->m_resource)
            continue;
        if (candidate->m_resource->client() != client)
            continue;
        if (candidate->workspace() == workspace)
            return candidate->resource();
    }

    return nullptr;
}

void scheduleExtWorkspaceDone() {
    if (!PROTO::extWorkspace)
        return;

    for (const auto& manager : PROTO::extWorkspace->m_managers) {
        if (manager && manager->good())
            manager->scheduleDone();
    }
}

std::vector<wl_resource*> outputResourcesFor(const PHLMONITOR& monitor, wl_client* client) {
    std::vector<wl_resource*> resources;
    if (!monitor || !client)
        return resources;

    const auto output = PROTO::outputs.find(monitor->m_name);
    if (output == PROTO::outputs.end() || !output->second)
        return resources;

    for (const auto& candidate : output->second->outputResourcesFrom(client)) {
        if (candidate && candidate->getResource() && candidate->getResource()->resource())
            resources.push_back(candidate->getResource()->resource());
    }

    return resources;
}

SP<CLayerShellResource> layerShellResourceFromRaw(wl_resource* resource) {
    if (!resource || !PROTO::layerShell)
        return nullptr;

    for (const auto& candidate : PROTO::layerShell->m_layers) {
        if (!candidate || !candidate->m_resource)
            continue;
        if (candidate->m_resource->resource() == resource)
            return candidate;
    }

    return nullptr;
}

PHLLS layerViewForResource(const SP<CLayerShellResource>& resource) {
    if (!resource || !Desktop::layerState())
        return nullptr;

    for (const auto& layer : Desktop::layerState()->layers()) {
        if (!Desktop::View::valid(layer))
            continue;
        if (layer->m_layerSurface.lock() == resource)
            return layer;
    }

    return nullptr;
}

std::optional<CBox> globalLayerBox(const PHLLS& layer) {
    if (!Desktop::View::validMapped(layer))
        return std::nullopt;

    const auto monitor = layer->m_monitor.lock();
    if (!monitor)
        return std::nullopt;

    auto box = layer->m_geometry;
    box.x += monitor->m_position.x;
    box.y += monitor->m_position.y;
    return box;
}

std::optional<CBox> globalWindowBox(const PHLWINDOW& window) {
    if (!Desktop::View::validMapped(window) || window->isHidden())
        return std::nullopt;

    const auto box = window->logicalBox();
    if (!box || box->width <= 0 || box->height <= 0)
        return std::nullopt;

    return *box;
}

std::optional<CBox> monitorRelativeWindowBox(const PHLWINDOW& window) {
    if (!Desktop::View::validMapped(window))
        return std::nullopt;

    const auto box = window->logicalBox();
    const auto monitor = window->m_monitor.lock();
    if (!box || !monitor)
        return std::nullopt;

    auto relative = *box;
    relative.x -= monitor->m_position.x;
    relative.y -= monitor->m_position.y;
    return relative;
}

std::optional<CBox> intersect(const CBox& lhs, const CBox& rhs) {
    const double left = std::max(lhs.x, rhs.x);
    const double top = std::max(lhs.y, rhs.y);
    const double right = std::min(lhs.x + lhs.width, rhs.x + rhs.width);
    const double bottom = std::min(lhs.y + lhs.height, rhs.y + rhs.height);

    if (right <= left || bottom <= top)
        return std::nullopt;

    return CBox{left, top, right - left, bottom - top};
}

std::string layerIdentifier(const SP<CLayerShellResource>& layer) {
    if (!layer || !layer->m_resource || !layer->m_resource->resource())
        return "hyprmic-layer-invalid";

    const auto resource = layer->m_resource->resource();
    return std::format("hyprmic-layer-{:x}-{}",
                       reinterpret_cast<std::uintptr_t>(wl_resource_get_client(resource)),
                       wl_resource_get_id(resource));
}

} // namespace Hyprmic::ProtocolUtils
