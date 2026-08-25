#include "CosmicWorkspaceCapture.hpp"

namespace Hyprmic {
namespace {

const struct zcosmic_workspace_image_capture_source_manager_v1_interface MANAGER_IMPL{
    .create_source = CCosmicWorkspaceCaptureSourceProtocol::requestCreateSource,
    .destroy       = CCosmicWorkspaceCaptureSourceProtocol::requestDestroy,
};

} // namespace

CCosmicWorkspaceCaptureSourceProtocol::CCosmicWorkspaceCaptureSourceProtocol() {
    if (!g_pCompositor || !g_pCompositor->m_wlDisplay)
        return;

    m_global = wl_global_create(g_pCompositor->m_wlDisplay,
                                &zcosmic_workspace_image_capture_source_manager_v1_interface,
                                1,
                                this,
                                CCosmicWorkspaceCaptureSourceProtocol::bindManager);
}

CCosmicWorkspaceCaptureSourceProtocol::~CCosmicWorkspaceCaptureSourceProtocol() {
    shutdown();
}

bool CCosmicWorkspaceCaptureSourceProtocol::good() const {
    return m_global != nullptr;
}

void CCosmicWorkspaceCaptureSourceProtocol::bindManager(wl_client* client, void* data,
                                                         uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicWorkspaceCaptureSourceProtocol*>(data);
    if (!self)
        return;

    auto* resource = wl_resource_create(
        client, &zcosmic_workspace_image_capture_source_manager_v1_interface,
        std::min<uint32_t>(version, 1), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }

    self->m_managers.insert(resource);
    wl_resource_set_implementation(resource, &MANAGER_IMPL, self,
                                   CCosmicWorkspaceCaptureSourceProtocol::managerDestroyed);
}

void CCosmicWorkspaceCaptureSourceProtocol::requestCreateSource(wl_client* client,
                                                                 wl_resource* manager,
                                                                 uint32_t id,
                                                                 wl_resource* workspace) {
    if (!PROTO::imageCaptureSource)
        return;

    const auto pWorkspace = ProtocolUtils::workspaceFromExtWorkspace(workspace);

    PHLMONITOR pMonitor = pWorkspace ? pWorkspace->m_monitor.lock() : nullptr;
    if (!pMonitor) {
        // A workspace that ext-workspace still reports should always carry a
        // bound monitor; this only triggers for a transient/orphaned handle.
        // Fall back to any live monitor instead of failing the request: a
        // wrong-monitor preview is harmless, but a protocol error here is not
        // handled by cosmic-workspaces and crashes the process (it unwraps
        // the local source-creation result before ever sending a request).
        const auto& monitors = State::monitorState()->monitors();
        if (!monitors.empty())
            pMonitor = monitors.front();
    }

    if (!pMonitor) {
        LOGM(Log::ERR, "[hyprmic] No monitor available for workspace capture source");
        wl_resource_post_no_memory(manager);
        return;
    }

    auto PSOURCE = PROTO::imageCaptureSource->m_sources.emplace_back(
        makeShared<CImageCaptureSource>(makeShared<CExtImageCaptureSourceV1>(client, 1, id), pMonitor));
    PSOURCE->m_self = PSOURCE;

    LOGM(Log::INFO, "[hyprmic] New workspace capture source aliased to monitor: {}", pMonitor->m_name);
}

void CCosmicWorkspaceCaptureSourceProtocol::requestDestroy(wl_client*, wl_resource* manager) {
    if (manager)
        wl_resource_destroy(manager);
}

void CCosmicWorkspaceCaptureSourceProtocol::managerDestroyed(wl_resource* manager) {
    if (!manager)
        return;
    // The manager itself owns no state beyond the wl_global registration; the
    // source objects it created keep running independently, matching the
    // protocol's own "objects created by the manager remain valid" contract.
    auto* self = static_cast<CCosmicWorkspaceCaptureSourceProtocol*>(wl_resource_get_user_data(manager));
    if (self)
        self->m_managers.erase(manager);
}

void CCosmicWorkspaceCaptureSourceProtocol::shutdown() {
    const auto managers = m_managers;
    for (auto* manager : managers) {
        if (manager)
            wl_resource_destroy(manager);
    }
    m_managers.clear();

    if (m_global) {
        wl_global_destroy(m_global);
        m_global = nullptr;
    }
}

} // namespace Hyprmic
