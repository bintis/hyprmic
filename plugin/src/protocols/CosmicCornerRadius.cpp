#include "CosmicCornerRadius.hpp"

#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>

#include <cmath>

namespace Hyprmic {
namespace {

const struct cosmic_corner_radius_manager_v1_interface MANAGER_IMPL{
    .destroy                   = CCosmicCornerRadiusProtocol::requestDestroy,
    .get_corner_radius         = CCosmicCornerRadiusProtocol::requestGetCornerRadius,
    .get_corner_radius_surface = CCosmicCornerRadiusProtocol::requestGetCornerRadiusSurface,
    .get_corner_radius_layer   = CCosmicCornerRadiusProtocol::requestGetCornerRadiusLayer,
};

const struct cosmic_corner_radius_toplevel_v1_interface TOPLEVEL_IMPL{
    .destroy      = CCosmicCornerRadiusToplevel::requestDestroy,
    .set_radius   = CCosmicCornerRadiusToplevel::requestSetRadius,
    .unset_radius = CCosmicCornerRadiusToplevel::requestUnsetRadius,
};

const struct cosmic_corner_radius_layer_v1_interface LAYER_IMPL{
    .destroy       = CCosmicCornerRadiusLayer::requestDestroy,
    .set_radius    = CCosmicCornerRadiusLayer::requestSetRadius,
    .unset_radius  = CCosmicCornerRadiusLayer::requestUnsetRadius,
    .set_padding   = CCosmicCornerRadiusLayer::requestSetPadding,
    .unset_padding = CCosmicCornerRadiusLayer::requestUnsetPadding,
};

void damageHlSurface(const SP<Desktop::View::CWLSurface>& hlSurface) {
    if (!hlSurface || !g_pHyprRenderer)
        return;
    if (const auto box = hlSurface->getSurfaceBoxGlobal(); box.has_value())
        g_pHyprRenderer->damageBox(*box);
}

} // namespace

CCosmicCornerRadiusToplevel::CCosmicCornerRadiusToplevel(
    CCosmicCornerRadiusProtocol* owner,
    wl_client* client,
    uint32_t id,
    const SP<CXDGSurfaceResource>& xdgSurface)
    : m_owner(owner), m_xdgSurface(xdgSurface) {
    m_resource = wl_resource_create(client, &cosmic_corner_radius_toplevel_v1_interface, 1, id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &TOPLEVEL_IMPL, this,
                                   CCosmicCornerRadiusToplevel::resourceDestroyed);

    if (xdgSurface && xdgSurface->m_surface) {
        m_wlSurface = xdgSurface->m_surface;
        if (const auto surf = m_wlSurface.lock()) {
            m_listeners.commit = surf->m_events.commit.listen([this] { onCommit(); });
            m_listeners.destroy = surf->m_events.destroy.listen([this] {
                m_xdgSurface.reset();
                m_wlSurface.reset();
                if (m_destroyedByClient && m_owner) {
                    m_owner->remove(this);
                    delete this;
                }
            });
        }
    }
}

CCosmicCornerRadiusToplevel::~CCosmicCornerRadiusToplevel() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
    SP<Desktop::View::CWLSurface> hlSurface;
    if (const auto surf = m_wlSurface.lock()) {
        if ((hlSurface = Desktop::View::CWLSurface::fromResource(surf))) {
            hlSurface->m_cosmicCornerRadius.reset();
            damageHlSurface(hlSurface);
        }
    }
    syncWindowRounding(hlSurface, std::nullopt);
}

// The client draws its own corners (CSD) with this radius. Hyprland clips the
// window, and draws the border and the shadow, with decoration:rounding. If the
// two radii are different, a rim of the wrong shape shows at each corner. So
// the window gets the client radius as a set-prop override. The power is 2,
// because libcosmic draws circular arcs. The global rounding then has no effect
// on windows that announce their own radius.
void CCosmicCornerRadiusToplevel::syncWindowRounding(const SP<Desktop::View::CWLSurface>& hlSurface,
                                                     std::optional<uint32_t> radius) {
    PHLWINDOW window;
    if (hlSurface) {
        if (const auto view = hlSurface->view())
            window = Desktop::View::CWindow::fromView(view);
    }
    if (!window)
        window = m_roundedWindow.lock();
    if (!window || !window->m_ruleApplicator)
        return;

    const bool sameWindow = m_roundedWindow.lock() == window;
    if (sameWindow && m_appliedRadius == radius)
        return;
    if (!radius && !sameWindow)
        return;

    if (radius) {
        window->m_ruleApplicator->rounding().set(static_cast<Config::INTEGER>(*radius), Desktop::Types::PRIORITY_SET_PROP);
        window->m_ruleApplicator->roundingPower().set(2.F, Desktop::Types::PRIORITY_SET_PROP);
        m_roundedWindow = window;
    } else {
        window->m_ruleApplicator->rounding().unset(Desktop::Types::PRIORITY_SET_PROP);
        window->m_ruleApplicator->roundingPower().unset(Desktop::Types::PRIORITY_SET_PROP);
        m_roundedWindow.reset();
    }
    m_appliedRadius = radius;

    if (window->mapped())
        window->presentation().refreshValues();
    if (g_pHyprRenderer)
        g_pHyprRenderer->damageWindow(window);
}

bool CCosmicCornerRadiusToplevel::good() const {
    return m_resource != nullptr;
}

SP<CXDGSurfaceResource> CCosmicCornerRadiusToplevel::xdgSurface() const {
    return m_xdgSurface.lock();
}

CCosmicCornerRadiusToplevel* CCosmicCornerRadiusToplevel::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicCornerRadiusToplevel*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicCornerRadiusToplevel::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicCornerRadiusToplevel::requestSetRadius(
    wl_client*, wl_resource* resource,
    uint32_t topLeft, uint32_t topRight, uint32_t bottomRight, uint32_t bottomLeft) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_xdgSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_TOPLEVEL_V1_ERROR_TOPLEVEL_DESTROYED,
                               "associated xdg_surface was destroyed");
        return;
    }
    self->m_pendingRadius = std::max({topLeft, topRight, bottomRight, bottomLeft});
    self->m_dirty = true;
}

void CCosmicCornerRadiusToplevel::requestUnsetRadius(wl_client*, wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_xdgSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_TOPLEVEL_V1_ERROR_TOPLEVEL_DESTROYED,
                               "associated xdg_surface was destroyed");
        return;
    }
    self->m_pendingRadius.reset();
    self->m_dirty = true;
}

void CCosmicCornerRadiusToplevel::onCommit() {
    const auto surf = m_wlSurface.lock();
    const auto hlSurface = surf ? Desktop::View::CWLSurface::fromResource(surf) : nullptr;
    if (!hlSurface) {
        if (m_destroyedByClient && m_owner) {
            m_owner->remove(this);
            delete this;
        }
        return;
    }

    if (m_destroyedByClient) {
        hlSurface->m_cosmicCornerRadius.reset();
        damageHlSurface(hlSurface);
        syncWindowRounding(hlSurface, std::nullopt);
        if (m_owner)
            m_owner->remove(this);
        delete this;
        return;
    }

    if (!m_dirty && !hlSurface->m_cosmicCornerRadius.has_value())
        return;
    m_dirty = false;

    if (!m_pendingRadius.has_value()) {
        hlSurface->m_cosmicCornerRadius.reset();
        damageHlSurface(hlSurface);
        syncWindowRounding(hlSurface, std::nullopt);
        return;
    }

    // Also when the radius is the same: the window can be created after the
    // first commit that carries the radius.
    syncWindowRounding(hlSurface, *m_pendingRadius);

    Desktop::View::CWLSurface::SCosmicCornerRadius cr;
    cr.radius = *m_pendingRadius;
    if (const auto xdg = m_xdgSurface.lock(); xdg && xdg->m_current.geometry.width > 0 && xdg->m_current.geometry.height > 0) {
        const auto& geom = xdg->m_current.geometry;
        const auto& size = surf->m_current.size;
        cr.padLeft   = static_cast<int32_t>(std::lround(geom.x));
        cr.padTop    = static_cast<int32_t>(std::lround(geom.y));
        cr.padRight  = std::max<int32_t>(0, static_cast<int32_t>(std::lround(size.x - (geom.x + geom.width))));
        cr.padBottom = std::max<int32_t>(0, static_cast<int32_t>(std::lround(size.y - (geom.y + geom.height))));
    }
    hlSurface->m_cosmicCornerRadius = cr;
    damageHlSurface(hlSurface);
}

void CCosmicCornerRadiusToplevel::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    self->m_pendingRadius.reset();
    self->m_destroyedByClient = true;

    if (self->m_wlSurface.expired()) {
        if (self->m_owner)
            self->m_owner->remove(self);
        delete self;
    }
}

void CCosmicCornerRadiusToplevel::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

CCosmicCornerRadiusLayer::CCosmicCornerRadiusLayer(
    CCosmicCornerRadiusProtocol* owner,
    wl_client* client,
    uint32_t id,
    const SP<CLayerShellResource>& layerSurface)
    : m_owner(owner), m_layerSurface(layerSurface) {
    m_resource = wl_resource_create(client, &cosmic_corner_radius_layer_v1_interface, 1, id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &LAYER_IMPL, this,
                                   CCosmicCornerRadiusLayer::resourceDestroyed);

    if (layerSurface && layerSurface->m_surface) {
        m_wlSurface = layerSurface->m_surface;
        if (const auto surf = m_wlSurface.lock()) {
            m_listeners.commit = surf->m_events.commit.listen([this] { onCommit(); });
            m_listeners.destroy = surf->m_events.destroy.listen([this] {
                m_layerSurface.reset();
                m_wlSurface.reset();
                if (m_destroyedByClient && m_owner) {
                    m_owner->remove(this);
                    delete this;
                }
            });
        }
    }
}

CCosmicCornerRadiusLayer::~CCosmicCornerRadiusLayer() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
    if (const auto surf = m_wlSurface.lock()) {
        if (const auto hlSurface = Desktop::View::CWLSurface::fromResource(surf)) {
            hlSurface->m_cosmicCornerRadius.reset();
            damageHlSurface(hlSurface);
        }
    }
}

bool CCosmicCornerRadiusLayer::good() const {
    return m_resource != nullptr;
}

SP<CLayerShellResource> CCosmicCornerRadiusLayer::layerSurface() const {
    return m_layerSurface.lock();
}

CCosmicCornerRadiusLayer* CCosmicCornerRadiusLayer::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicCornerRadiusLayer*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicCornerRadiusLayer::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicCornerRadiusLayer::requestSetRadius(
    wl_client*, wl_resource* resource,
    uint32_t topLeft, uint32_t topRight, uint32_t bottomRight, uint32_t bottomLeft) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_layerSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_LAYER_V1_ERROR_LAYER_DESTROYED,
                               "associated layer surface was destroyed");
        return;
    }
    self->m_pendingRadius = std::max({topLeft, topRight, bottomRight, bottomLeft});
    self->m_dirty = true;
}

void CCosmicCornerRadiusLayer::requestUnsetRadius(wl_client*, wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_layerSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_LAYER_V1_ERROR_LAYER_DESTROYED,
                               "associated layer surface was destroyed");
        return;
    }
    self->m_pendingRadius.reset();
    self->m_dirty = true;
}

void CCosmicCornerRadiusLayer::requestSetPadding(
    wl_client*, wl_resource* resource,
    int32_t top, int32_t right, int32_t bottom, int32_t left) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_layerSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_LAYER_V1_ERROR_LAYER_DESTROYED,
                               "associated layer surface was destroyed");
        return;
    }
    self->m_pendingPadding = SPadding{top, right, bottom, left};
    self->m_dirty = true;
}

void CCosmicCornerRadiusLayer::requestUnsetPadding(wl_client*, wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;
    if (self->m_layerSurface.expired()) {
        wl_resource_post_error(resource, COSMIC_CORNER_RADIUS_LAYER_V1_ERROR_LAYER_DESTROYED,
                               "associated layer surface was destroyed");
        return;
    }
    self->m_pendingPadding.reset();
    self->m_dirty = true;
}

void CCosmicCornerRadiusLayer::onCommit() {
    const auto surf = m_wlSurface.lock();
    const auto hlSurface = surf ? Desktop::View::CWLSurface::fromResource(surf) : nullptr;
    if (!hlSurface) {
        if (m_destroyedByClient && m_owner) {
            m_owner->remove(this);
            delete this;
        }
        return;
    }

    if (m_destroyedByClient) {
        hlSurface->m_cosmicCornerRadius.reset();
        damageHlSurface(hlSurface);
        if (m_owner)
            m_owner->remove(this);
        delete this;
        return;
    }

    if (!m_dirty)
        return;
    m_dirty = false;

    if (!m_pendingRadius.has_value() && !m_pendingPadding.has_value()) {
        hlSurface->m_cosmicCornerRadius.reset();
        damageHlSurface(hlSurface);
        return;
    }

    Desktop::View::CWLSurface::SCosmicCornerRadius cr;
    cr.radius = m_pendingRadius.value_or(0);
    if (m_pendingPadding.has_value()) {
        cr.padTop    = m_pendingPadding->top;
        cr.padRight  = m_pendingPadding->right;
        cr.padBottom = m_pendingPadding->bottom;
        cr.padLeft   = m_pendingPadding->left;
    }
    hlSurface->m_cosmicCornerRadius = cr;
    damageHlSurface(hlSurface);
}

void CCosmicCornerRadiusLayer::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    self->m_pendingRadius.reset();
    self->m_pendingPadding.reset();
    self->m_destroyedByClient = true;

    if (self->m_wlSurface.expired()) {
        if (self->m_owner)
            self->m_owner->remove(self);
        delete self;
    }
}

void CCosmicCornerRadiusLayer::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

CCosmicCornerRadiusProtocol::CCosmicCornerRadiusProtocol() {
    if (!g_pCompositor || !g_pCompositor->m_wlDisplay)
        return;

    m_global = wl_global_create(g_pCompositor->m_wlDisplay,
                                &cosmic_corner_radius_manager_v1_interface,
                                2,
                                this,
                                CCosmicCornerRadiusProtocol::bindManager);
}

CCosmicCornerRadiusProtocol::~CCosmicCornerRadiusProtocol() {
    shutdown();
}

bool CCosmicCornerRadiusProtocol::good() const {
    return m_global != nullptr;
}

void CCosmicCornerRadiusProtocol::bindManager(wl_client* client, void* data, uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicCornerRadiusProtocol*>(data);
    if (!self)
        return;

    auto* resource = wl_resource_create(client, &cosmic_corner_radius_manager_v1_interface,
                                        std::min<uint32_t>(version, 2), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }

    self->m_managers.insert(resource);
    wl_resource_set_implementation(resource, &MANAGER_IMPL, self,
                                   CCosmicCornerRadiusProtocol::managerDestroyed);
}

void CCosmicCornerRadiusProtocol::requestDestroy(wl_client*, wl_resource* manager) {
    if (manager)
        wl_resource_destroy(manager);
}

void CCosmicCornerRadiusProtocol::createToplevelForSurface(
    wl_client* client, wl_resource* manager, uint32_t id,
    const SP<CXDGSurfaceResource>& xdgSurface) {
    if (!xdgSurface || (xdgSurface->m_toplevel.expired() && xdgSurface->m_popup.expired())) {
        wl_resource_post_error(manager, COSMIC_CORNER_RADIUS_MANAGER_V1_ERROR_NO_ROLE,
                               "xdg_surface has no role");
        return;
    }

    for (const auto* existing : m_toplevels) {
        if (existing && existing->xdgSurface() == xdgSurface) {
            wl_resource_post_error(manager, COSMIC_CORNER_RADIUS_MANAGER_V1_ERROR_CORNER_RADIUS_EXISTS,
                                   "corner-radius object already exists for xdg_surface");
            return;
        }
    }

    auto* obj = new CCosmicCornerRadiusToplevel(this, client, id, xdgSurface);
    if (!obj->good()) {
        delete obj;
        wl_client_post_no_memory(client);
        return;
    }
    m_toplevels.insert(obj);
}

void CCosmicCornerRadiusProtocol::requestGetCornerRadius(
    wl_client* client, wl_resource* manager, uint32_t id, wl_resource* toplevelRes) {
    auto* self = manager ? static_cast<CCosmicCornerRadiusProtocol*>(wl_resource_get_user_data(manager))
                         : nullptr;
    if (!self)
        return;

    const auto toplevel = CXDGToplevelResource::fromResource(toplevelRes);
    self->createToplevelForSurface(client, manager, id, toplevel ? toplevel->m_owner.lock() : nullptr);
}

void CCosmicCornerRadiusProtocol::requestGetCornerRadiusSurface(
    wl_client* client, wl_resource* manager, uint32_t id, wl_resource* xdgSurfaceRes) {
    auto* self = manager ? static_cast<CCosmicCornerRadiusProtocol*>(wl_resource_get_user_data(manager))
                         : nullptr;
    if (!self)
        return;

    self->createToplevelForSurface(client, manager, id, CXDGSurfaceResource::fromResource(xdgSurfaceRes));
}

void CCosmicCornerRadiusProtocol::requestGetCornerRadiusLayer(
    wl_client* client, wl_resource* manager, uint32_t id, wl_resource* layerRes) {
    auto* self = manager ? static_cast<CCosmicCornerRadiusProtocol*>(wl_resource_get_user_data(manager))
                         : nullptr;
    if (!self)
        return;

    const auto layer = ProtocolUtils::layerShellResourceFromRaw(layerRes);
    if (!layer)
        return;

    for (const auto* existing : self->m_layers) {
        if (existing && existing->layerSurface() == layer) {
            wl_resource_post_error(manager, COSMIC_CORNER_RADIUS_MANAGER_V1_ERROR_CORNER_RADIUS_EXISTS,
                                   "corner-radius object already exists for layer surface");
            return;
        }
    }

    auto* obj = new CCosmicCornerRadiusLayer(self, client, id, layer);
    if (!obj->good()) {
        delete obj;
        wl_client_post_no_memory(client);
        return;
    }
    self->m_layers.insert(obj);
}

void CCosmicCornerRadiusProtocol::managerDestroyed(wl_resource* manager) {
    if (!manager)
        return;
    auto* self = static_cast<CCosmicCornerRadiusProtocol*>(wl_resource_get_user_data(manager));
    if (self)
        self->m_managers.erase(manager);
}

void CCosmicCornerRadiusProtocol::remove(CCosmicCornerRadiusToplevel* toplevel) {
    m_toplevels.erase(toplevel);
}

void CCosmicCornerRadiusProtocol::remove(CCosmicCornerRadiusLayer* layer) {
    m_layers.erase(layer);
}

void CCosmicCornerRadiusProtocol::shutdown() {
    const auto toplevels = m_toplevels;
    for (auto* t : toplevels) {
        if (t) {
            t->destroyResource();
            m_toplevels.erase(t);
            delete t;
        }
    }
    m_toplevels.clear();

    const auto layers = m_layers;
    for (auto* l : layers) {
        if (l) {
            l->destroyResource();
            m_layers.erase(l);
            delete l;
        }
    }
    m_layers.clear();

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
