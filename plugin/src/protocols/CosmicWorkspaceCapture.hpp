#pragma once

#include "../compat.hpp"
#include "ProtocolUtils.hpp"

#include <wayland-server-core.h>

extern "C" {
#include "cosmic-image-capture-source-unstable-v1-server-protocol.h"
}

namespace Hyprmic {

// Bridges zcosmic_workspace_image_capture_source_manager_v1 onto Hyprland's
// own native ext-image-capture-source-v1 output path. cosmic-workspaces asks
// for a capture source scoped to an ext_workspace_handle_v1; Hyprland only
// natively understands wl_output and foreign-toplevel sources. Rather than
// implementing a second, independent capture/render pipeline, this resolves
// the workspace's monitor and registers a real CImageCaptureSource with
// Hyprland's own PROTO::imageCaptureSource, exactly as its native
// ext_output_image_capture_source_manager_v1 handler does. The resulting
// source is then indistinguishable, from Hyprland's own
// ext_image_copy_capture_manager_v1 implementation, from one created through
// the native output path.
//
// This always resolves to a monitor so create_source never fails: cosmic-
// workspaces treats a failed source creation as a local binding error and
// unwraps it, crashing the whole process. A workspace that is not the active
// one on any monitor still gets a source (falling back to the first known
// monitor), so its capture just shows whatever that monitor currently
// displays rather than a true preview of that specific workspace.
class CCosmicWorkspaceCaptureSourceProtocol {
  public:
    CCosmicWorkspaceCaptureSourceProtocol();
    ~CCosmicWorkspaceCaptureSourceProtocol();

    bool good() const;
    void shutdown();

    static void bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
    static void requestCreateSource(wl_client* client, wl_resource* manager, uint32_t id,
                                    wl_resource* workspace);
    static void requestDestroy(wl_client* client, wl_resource* manager);
    static void managerDestroyed(wl_resource* manager);

  private:
    wl_global* m_global = nullptr;
    std::unordered_set<wl_resource*> m_managers;
};

} // namespace Hyprmic
