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
    if (pWorkspace) {
        // Hyprland 0.57+ supports true offscreen per-workspace capture
        // (CAPTURE_MODE_EVERYTHING = 1 renders wallpaper + workspace windows
        // even for inactive workspaces, matching macOS Mission Control).
        auto PSOURCE = PROTO::imageCaptureSource->m_sources.emplace_back(
            makeShared<CImageCaptureSource>(makeShared<CExtImageCaptureSourceV1>(client, 1, id), pWorkspace, 1U));
        if (!PSOURCE->good()) {
            PROTO::imageCaptureSource->m_sources.pop_back();
            wl_resource_post_no_memory(manager);
            return;
        }
        PSOURCE->m_self = PSOURCE;
        LOG(Log::INFO, "[hyprmic] New offscreen workspace capture source for workspace: {}", pWorkspace->addressableName());
        return;
    }

    PHLMONITOR pMonitor = nullptr;
    const auto& monitors = State::monitorState()->monitors();
    if (!monitors.empty())
        pMonitor = monitors.front();

    if (!pMonitor) {
        LOG(Log::ERR, "[hyprmic] No monitor available for workspace capture source");
        wl_resource_post_no_memory(manager);
        return;
    }

    auto PSOURCE = PROTO::imageCaptureSource->m_sources.emplace_back(
        makeShared<CImageCaptureSource>(makeShared<CExtImageCaptureSourceV1>(client, 1, id), pMonitor));
    PSOURCE->m_self = PSOURCE;

    LOG(Log::INFO, "[hyprmic] Fallback workspace capture source aliased to monitor: {}", pMonitor->m_name);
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
