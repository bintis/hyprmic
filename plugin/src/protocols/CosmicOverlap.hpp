#pragma once

#include "../compat.hpp"
#include "ProtocolUtils.hpp"

#include <wayland-server-core.h>

extern "C" {
#include "cosmic-overlap-notify-unstable-v1-server-protocol.h"
}

namespace Hyprmic {

class CCosmicOverlapProtocol;

class CCosmicOverlapNotification {
  public:
    CCosmicOverlapNotification(CCosmicOverlapProtocol* owner, wl_client* client, uint32_t version,
                               uint32_t id, wl_resource* targetLayerResource);
    ~CCosmicOverlapNotification();

    bool good() const;
    void refresh();
    void destroyResource();

    static CCosmicOverlapNotification* fromResource(wl_resource* resource);
    static void requestDestroy(wl_client* client, wl_resource* resource);
    static void resourceDestroyed(wl_resource* resource);

  private:
    struct SReportedLayer {
        std::string namespaceName;
        uint32_t exclusive = 0;
        uint32_t layer = 0;
        CBox relativeBox;
    };

    CCosmicOverlapProtocol* m_owner = nullptr;
    wl_resource* m_resource = nullptr;
    WP<CLayerShellResource> m_targetResource;
    PHLLSREF m_targetView;
    std::unordered_map<std::string, SReportedLayer> m_reportedLayers;
    std::unordered_map<wl_resource*, CBox> m_reportedToplevels;
};

class CCosmicOverlapProtocol {
  public:
    CCosmicOverlapProtocol();
    ~CCosmicOverlapProtocol();

    bool good() const;
    void tick();
    void refreshNow();
    void remove(CCosmicOverlapNotification* notification);
    void shutdown();

    static void bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
    static void notifyOnOverlap(wl_client* client, wl_resource* manager, uint32_t id,
                                wl_resource* layerSurface);
    static void managerDestroyed(wl_resource* manager);

  private:
    wl_global* m_global = nullptr;
    std::unordered_set<wl_resource*> m_managers;
    std::unordered_set<CCosmicOverlapNotification*> m_notifications;
    std::chrono::steady_clock::time_point m_lastRefresh{};
};

} // namespace Hyprmic
