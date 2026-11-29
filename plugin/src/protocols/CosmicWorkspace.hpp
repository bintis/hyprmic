#pragma once

#include "../compat.hpp"
#include "ProtocolUtils.hpp"

#include <wayland-server-core.h>

extern "C" {
#include "cosmic-workspace-unstable-v2-server-protocol.h"
}

namespace Hyprmic {

class CCosmicWorkspaceProtocol;

class CCosmicWorkspaceHandleV2 {
  public:
    CCosmicWorkspaceHandleV2(CCosmicWorkspaceProtocol* owner,
                             wl_client* client,
                             uint32_t version,
                             uint32_t id,
                             wl_resource* extWorkspaceResource,
                             const PHLWORKSPACE& workspace);
    ~CCosmicWorkspaceHandleV2();

    bool good() const;
    void refresh(bool force = false);
    void destroyResource();
    PHLWORKSPACE workspace() const;
    wl_resource* extWorkspaceResource() const;

    static CCosmicWorkspaceHandleV2* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client* client, wl_resource* resource);
    static void requestRename(wl_client* client, wl_resource* resource, const char* name);
    static void requestSetTilingState(wl_client* client, wl_resource* resource, uint32_t state);
    static void requestMoveBefore(wl_client* client, wl_resource* resource,
                                  wl_resource* otherWorkspace, uint32_t axis);
    static void requestMoveAfter(wl_client* client, wl_resource* resource,
                                 wl_resource* otherWorkspace, uint32_t axis);
    static void requestPin(wl_client* client, wl_resource* resource);
    static void requestUnpin(wl_client* client, wl_resource* resource);
    static void resourceDestroyed(wl_resource* resource);

  private:
    CCosmicWorkspaceProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
    wl_resource* m_extWorkspaceResource = nullptr;
    PHLWORKSPACEREF m_workspace;
    uint32_t m_lastTilingState = UINT32_MAX;
    uint32_t m_lastState = UINT32_MAX;

    struct {
        CHyprSignalListener destroyed;
    } m_listeners;
};

class CCosmicWorkspaceProtocol {
  public:
    CCosmicWorkspaceProtocol();
    ~CCosmicWorkspaceProtocol();

    bool good() const;
    void tick();
    void shutdown();

    void remove(CCosmicWorkspaceHandleV2* handle);
    bool workspaceTilingEnabled(const PHLWORKSPACE& workspace) const;
    void setWorkspaceTiling(const PHLWORKSPACE& workspace, bool tilingEnabled, bool transformExisting);
    void setDefaultAutotile(bool autotile);
    void setWorkspacePinned(const PHLWORKSPACE& workspace, bool pinned);
    void reorderWorkspace(const PHLWORKSPACE& workspace, const PHLWORKSPACE& anchor, bool before);
    void applyWindowWorkspaceMode(const PHLWINDOW& window);
    void refreshAll(bool force = false);

    static void bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
    static void requestGetCosmicWorkspace(wl_client* client, wl_resource* manager,
                                          uint32_t id, wl_resource* extWorkspace);
    static void requestManagerDestroy(wl_client* client, wl_resource* manager);
    static void managerDestroyed(wl_resource* manager);

  private:
    bool readCosmicAutotileDefault() const;

    wl_global* m_global = nullptr;
    std::unordered_set<wl_resource*> m_managers;
    std::unordered_set<CCosmicWorkspaceHandleV2*> m_handles;
    std::unordered_map<std::string, bool> m_workspaceTilingOverrides;
    bool m_defaultAutotile = true;
    std::chrono::steady_clock::time_point m_lastRefresh{};
};

} // namespace Hyprmic
