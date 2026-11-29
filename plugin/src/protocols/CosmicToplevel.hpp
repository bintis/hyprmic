#pragma once

#include "../compat.hpp"
#include "ProtocolUtils.hpp"

#include <wayland-server-core.h>

extern "C" {
#include "cosmic-toplevel-info-unstable-v1-server-protocol.h"
#include "cosmic-toplevel-management-unstable-v1-server-protocol.h"
}

namespace Hyprmic {

class CCosmicToplevelProtocol;
class CCosmicToplevelInfoManager;

class CCosmicToplevelHandle {
  public:
    CCosmicToplevelHandle(CCosmicToplevelProtocol* owner,
                          CCosmicToplevelInfoManager* manager,
                          wl_client* client,
                          uint32_t version,
                          uint32_t id,
                          const PHLWINDOW& window);
    ~CCosmicToplevelHandle();

    bool good() const;
    void refresh(bool force = false);
    void destroyResource();
    PHLWINDOW window() const;
    wl_resource* resource() const;
    CCosmicToplevelProtocol* owner() const;

    static CCosmicToplevelHandle* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client* client, wl_resource* resource);
    static void resourceDestroyed(wl_resource* resource);

  private:
    CCosmicToplevelProtocol* m_owner = nullptr;
    CCosmicToplevelInfoManager* m_manager = nullptr;
    wl_resource* m_resource = nullptr;
    PHLWINDOWREF m_window;
    wl_resource* m_lastOutput = nullptr;
    wl_resource* m_lastWorkspace = nullptr;
    uint64_t m_lastStateFingerprint = UINT64_MAX;
    CBox m_lastGeometry{};
    bool m_haveGeometry = false;

    friend class CCosmicToplevelProtocol;
};

class CCosmicToplevelInfoManager {
  public:
    CCosmicToplevelInfoManager(CCosmicToplevelProtocol* owner,
                               wl_client* client,
                               uint32_t version,
                               uint32_t id);
    ~CCosmicToplevelInfoManager();

    bool good() const;
    void sendDone();
    void destroyResource();
    wl_resource* resource() const;
    CCosmicToplevelProtocol* owner() const;

    static CCosmicToplevelInfoManager* fromResource(wl_resource* resource);
    static void requestStop(wl_client* client, wl_resource* resource);
    static void requestGetCosmicToplevel(wl_client* client,
                                         wl_resource* resource,
                                         uint32_t id,
                                         wl_resource* foreignToplevel);
    static void resourceDestroyed(wl_resource* resource);

  private:
    CCosmicToplevelProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
};

class CCosmicToplevelManagerResource {
  public:
    CCosmicToplevelManagerResource(CCosmicToplevelProtocol* owner,
                                   wl_client* client,
                                   uint32_t version,
                                   uint32_t id);
    ~CCosmicToplevelManagerResource();

    bool good() const;
    void destroyResource();

    static CCosmicToplevelManagerResource* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client*, wl_resource*);
    static void requestClose(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestActivate(wl_client*, wl_resource*, wl_resource* toplevel,
                                wl_resource* seat);
    static void requestSetMaximized(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestUnsetMaximized(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestSetMinimized(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestUnsetMinimized(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestSetFullscreen(wl_client*, wl_resource*, wl_resource* toplevel,
                                     wl_resource* output);
    static void requestUnsetFullscreen(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestSetRectangle(wl_client*, wl_resource*, wl_resource* toplevel,
                                    wl_resource* surface, int32_t x, int32_t y,
                                    int32_t width, int32_t height);
    static void requestMoveToWorkspace(wl_client*, wl_resource*, wl_resource* toplevel,
                                       wl_resource* workspace, wl_resource* output);
    static void requestSetSticky(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestUnsetSticky(wl_client*, wl_resource*, wl_resource* toplevel);
    static void requestMoveToExtWorkspace(wl_client*, wl_resource*, wl_resource* toplevel,
                                          wl_resource* workspace, wl_resource* output);
    static void resourceDestroyed(wl_resource* resource);

  private:
    CCosmicToplevelProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
};

class CCosmicToplevelProtocol {
  public:
    CCosmicToplevelProtocol();
    ~CCosmicToplevelProtocol();

    bool good() const;
    void tick();
    void shutdown();

    void createHandle(CCosmicToplevelInfoManager* manager,
                      uint32_t id,
                      wl_resource* foreignToplevel);
    void remove(CCosmicToplevelHandle* handle);
    void remove(CCosmicToplevelInfoManager* manager);
    void remove(CCosmicToplevelManagerResource* manager);

    bool minimized(const PHLWINDOW& window) const;
    void setMinimized(const PHLWINDOW& window, bool minimized);
    void applyMinimized(const PHLWINDOW& window, bool minimized);
    void setIconRectangle(const PHLWINDOW& window, wl_resource* surface,
                          int32_t x, int32_t y, int32_t width, int32_t height);
    void windowClosed(const PHLWINDOW& window);
    void refreshWindow(const PHLWINDOW& window, bool force = true);
    void refreshAll();

    static void bindInfo(wl_client* client, void* data, uint32_t version, uint32_t id);
    static void bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);

  private:
    struct SDockRect {
        CBox globalBox;
        CBox savedFloatingBox;
        bool hasSavedFloatingBox = false;
    };

    wl_global* m_infoGlobal = nullptr;
    wl_global* m_managerGlobal = nullptr;
    std::unordered_set<CCosmicToplevelInfoManager*> m_infoManagers;
    std::unordered_set<CCosmicToplevelManagerResource*> m_managerResources;
    std::unordered_set<CCosmicToplevelHandle*> m_handles;
    std::unordered_set<std::uintptr_t> m_minimizedWindows;
    std::unordered_map<std::uintptr_t, SDockRect> m_dockRects;
    std::chrono::steady_clock::time_point m_lastRefresh{};
};

} // namespace Hyprmic
