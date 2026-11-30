#pragma once

#include "../compat.hpp"
#include "ProtocolUtils.hpp"

#include <wayland-server-core.h>

extern "C" {
#include "cosmic-corner-radius-unstable-v1-server-protocol.h"
}

namespace Hyprmic {

class CCosmicCornerRadiusProtocol;

class CCosmicCornerRadiusToplevel {
  public:
    CCosmicCornerRadiusToplevel(CCosmicCornerRadiusProtocol* owner,
                                wl_client* client,
                                uint32_t id,
                                const SP<CXDGSurfaceResource>& xdgSurface);
    ~CCosmicCornerRadiusToplevel();

    bool good() const;
    SP<CXDGSurfaceResource> xdgSurface() const;
    void destroyResource();

    static CCosmicCornerRadiusToplevel* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client* client, wl_resource* resource);
    static void requestSetRadius(wl_client* client, wl_resource* resource,
                                 uint32_t topLeft, uint32_t topRight,
                                 uint32_t bottomRight, uint32_t bottomLeft);
    static void requestUnsetRadius(wl_client* client, wl_resource* resource);
    static void resourceDestroyed(wl_resource* resource);

  private:
    void onCommit();
    // Makes the Hyprland rounding of the window equal to the radius that the
    // client draws (std::nullopt gives the rounding back to the config).
    void syncWindowRounding(const SP<Desktop::View::CWLSurface>& hlSurface, std::optional<uint32_t> radius);

    CCosmicCornerRadiusProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
    WP<CXDGSurfaceResource> m_xdgSurface;
    WP<CWLSurfaceResource> m_wlSurface;
    std::optional<uint32_t> m_pendingRadius;
    bool m_dirty = false;
    bool m_destroyedByClient = false;
    PHLWINDOWREF m_roundedWindow;
    std::optional<uint32_t> m_appliedRadius;

    struct {
        CHyprSignalListener commit;
        CHyprSignalListener destroy;
    } m_listeners;
};

class CCosmicCornerRadiusLayer {
  public:
    CCosmicCornerRadiusLayer(CCosmicCornerRadiusProtocol* owner,
                             wl_client* client,
                             uint32_t id,
                             const SP<CLayerShellResource>& layerSurface);
    ~CCosmicCornerRadiusLayer();

    bool good() const;
    SP<CLayerShellResource> layerSurface() const;
    void destroyResource();

    static CCosmicCornerRadiusLayer* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client* client, wl_resource* resource);
    static void requestSetRadius(wl_client* client, wl_resource* resource,
                                 uint32_t topLeft, uint32_t topRight,
                                 uint32_t bottomRight, uint32_t bottomLeft);
    static void requestUnsetRadius(wl_client* client, wl_resource* resource);
    static void requestSetPadding(wl_client* client, wl_resource* resource,
                                  int32_t top, int32_t right, int32_t bottom, int32_t left);
    static void requestUnsetPadding(wl_client* client, wl_resource* resource);
    static void resourceDestroyed(wl_resource* resource);

  private:
    struct SPadding {
        int32_t top = 0, right = 0, bottom = 0, left = 0;
    };

    void onCommit();

    CCosmicCornerRadiusProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
    WP<CLayerShellResource> m_layerSurface;
    WP<CWLSurfaceResource> m_wlSurface;
    std::optional<uint32_t> m_pendingRadius;
    std::optional<SPadding> m_pendingPadding;
    bool m_dirty = false;
    bool m_destroyedByClient = false;

    struct {
        CHyprSignalListener commit;
        CHyprSignalListener destroy;
    } m_listeners;
};

class CCosmicCornerRadiusProtocol {
  public:
    CCosmicCornerRadiusProtocol();
    ~CCosmicCornerRadiusProtocol();

    bool good() const;
    void shutdown();

    void remove(CCosmicCornerRadiusToplevel* toplevel);
    void remove(CCosmicCornerRadiusLayer* layer);

    static void bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
    static void requestDestroy(wl_client* client, wl_resource* manager);
    static void requestGetCornerRadius(wl_client* client, wl_resource* manager,
                                       uint32_t id, wl_resource* toplevel);
    static void requestGetCornerRadiusSurface(wl_client* client, wl_resource* manager,
                                              uint32_t id, wl_resource* xdgSurface);
    static void requestGetCornerRadiusLayer(wl_client* client, wl_resource* manager,
                                            uint32_t id, wl_resource* layer);
    static void managerDestroyed(wl_resource* manager);

  private:
    void createToplevelForSurface(wl_client* client, wl_resource* manager,
                                  uint32_t id, const SP<CXDGSurfaceResource>& xdgSurface);

    wl_global* m_global = nullptr;
    std::unordered_set<wl_resource*> m_managers;
    std::unordered_set<CCosmicCornerRadiusToplevel*> m_toplevels;
    std::unordered_set<CCosmicCornerRadiusLayer*> m_layers;
};

} // namespace Hyprmic
