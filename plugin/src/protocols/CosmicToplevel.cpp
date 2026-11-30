#include "CosmicToplevel.hpp"

#include <hyprland/src/config/shared/actions/ConfigActions.hpp>

#include <cmath>
#include <cstring>

namespace Hyprmic {
namespace {

const struct zcosmic_toplevel_handle_v1_interface TOPLEVEL_HANDLE_IMPL{
    .destroy = CCosmicToplevelHandle::requestDestroy,
};

const struct zcosmic_toplevel_info_v1_interface TOPLEVEL_INFO_IMPL{
    .stop = CCosmicToplevelInfoManager::requestStop,
    .get_cosmic_toplevel = CCosmicToplevelInfoManager::requestGetCosmicToplevel,
};

const struct zcosmic_toplevel_manager_v1_interface TOPLEVEL_MANAGER_IMPL{
    .destroy = CCosmicToplevelManagerResource::requestDestroy,
    .close = CCosmicToplevelManagerResource::requestClose,
    .activate = CCosmicToplevelManagerResource::requestActivate,
    .set_maximized = CCosmicToplevelManagerResource::requestSetMaximized,
    .unset_maximized = CCosmicToplevelManagerResource::requestUnsetMaximized,
    .set_minimized = CCosmicToplevelManagerResource::requestSetMinimized,
    .unset_minimized = CCosmicToplevelManagerResource::requestUnsetMinimized,
    .set_fullscreen = CCosmicToplevelManagerResource::requestSetFullscreen,
    .unset_fullscreen = CCosmicToplevelManagerResource::requestUnsetFullscreen,
    .set_rectangle = CCosmicToplevelManagerResource::requestSetRectangle,
    .move_to_workspace = CCosmicToplevelManagerResource::requestMoveToWorkspace,
    .set_sticky = CCosmicToplevelManagerResource::requestSetSticky,
    .unset_sticky = CCosmicToplevelManagerResource::requestUnsetSticky,
    .move_to_ext_workspace = CCosmicToplevelManagerResource::requestMoveToExtWorkspace,
};

void appendU32(wl_array& array, uint32_t value) {
    auto* slot = static_cast<uint32_t*>(wl_array_add(&array, sizeof(uint32_t)));
    if (slot)
        *slot = value;
}

bool sameBox(const CBox& lhs, const CBox& rhs) {
    constexpr double epsilon = 0.5;
    return std::abs(lhs.x - rhs.x) < epsilon &&
           std::abs(lhs.y - rhs.y) < epsilon &&
           std::abs(lhs.width - rhs.width) < epsilon &&
           std::abs(lhs.height - rhs.height) < epsilon;
}

int32_t toInt(double value) {
    if (value > static_cast<double>(INT32_MAX))
        return INT32_MAX;
    if (value < static_cast<double>(INT32_MIN))
        return INT32_MIN;
    return static_cast<int32_t>(std::lround(value));
}

CCosmicToplevelHandle* toHandle(wl_resource* resource) {
    return CCosmicToplevelHandle::fromResource(resource);
}

PHLWINDOW windowFor(wl_resource* handleResource) {
    const auto* handle = toHandle(handleResource);
    return handle ? handle->window() : nullptr;
}

void requestMaximized(const PHLWINDOW& window, bool value) {
    if (!Desktop::View::validMapped(window))
        return;
    window->requestClientFullscreen({
        .maximized = value,
        .origin = Desktop::View::SClientFullscreenRequest::ORIGIN_FOREIGN_TOPLEVEL,
    });
}

void requestFullscreen(const PHLWINDOW& window, bool value, wl_resource* output) {
    if (!Desktop::View::validMapped(window))
        return;

    std::optional<MONITORID> monitor;
    if (output) {
        if (const auto outputResource = CWLOutputResource::fromResource(output)) {
            if (const auto target = outputResource->m_monitor.lock())
                monitor = target->m_id;
        }
    }

    window->requestClientFullscreen({
        .fullscreen = value,
        .fullscreenMonitor = monitor,
        .origin = Desktop::View::SClientFullscreenRequest::ORIGIN_FOREIGN_TOPLEVEL,
    });
}

} // namespace

CCosmicToplevelHandle::CCosmicToplevelHandle(CCosmicToplevelProtocol* owner,
                                             CCosmicToplevelInfoManager* manager,
                                             wl_client* client,
                                             uint32_t version,
                                             uint32_t id,
                                             const PHLWINDOW& window)
    : m_owner(owner), m_manager(manager), m_window(window) {
    m_resource = wl_resource_create(client, &zcosmic_toplevel_handle_v1_interface,
                                    std::min<uint32_t>(version, 3), id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &TOPLEVEL_HANDLE_IMPL, this,
                                   CCosmicToplevelHandle::resourceDestroyed);
}

CCosmicToplevelHandle::~CCosmicToplevelHandle() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
}

bool CCosmicToplevelHandle::good() const {
    return m_resource != nullptr && !m_window.expired();
}

PHLWINDOW CCosmicToplevelHandle::window() const {
    return m_window.lock();
}

wl_resource* CCosmicToplevelHandle::resource() const {
    return m_resource;
}

CCosmicToplevelProtocol* CCosmicToplevelHandle::owner() const {
    return m_owner;
}

CCosmicToplevelHandle* CCosmicToplevelHandle::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicToplevelHandle*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicToplevelHandle::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicToplevelHandle::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    if (self->m_owner)
        self->m_owner->remove(self);
    delete self;
}

void CCosmicToplevelHandle::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

void CCosmicToplevelHandle::refresh(bool force) {
    const auto window = m_window.lock();
    if (!m_resource || !Desktop::View::validMapped(window))
        return;

    const auto client = wl_resource_get_client(m_resource);
    const auto version = wl_resource_get_version(m_resource);

    bool changed = false;
    uint64_t stateFingerprint = 0;
    wl_array states;
    wl_array_init(&states);

    if (Desktop::focusState() && Desktop::focusState()->isWindowActive(window)) {
        appendU32(states, ZCOSMIC_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED);
        stateFingerprint |= 1ULL << 0;
    }

    if (Fullscreen::controller() &&
        Fullscreen::controller()->isFullscreen(window, Fullscreen::FSMODE_MAXIMIZED)) {
        appendU32(states, ZCOSMIC_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED);
        stateFingerprint |= 1ULL << 1;
    }

    if (Fullscreen::controller() &&
        Fullscreen::controller()->isFullscreen(window, Fullscreen::FSMODE_FULLSCREEN)) {
        appendU32(states, ZCOSMIC_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN);
        stateFingerprint |= 1ULL << 2;
    }

    if (m_owner && m_owner->minimized(window)) {
        appendU32(states, ZCOSMIC_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED);
        stateFingerprint |= 1ULL << 3;
    }

    if (version >= 2 && window->isFloating() && (window->m_state & Desktop::View::WINDOW_STATE_PINNED)) {
        appendU32(states, ZCOSMIC_TOPLEVEL_HANDLE_V1_STATE_STICKY);
        stateFingerprint |= 1ULL << 4;
    }

    if (force || stateFingerprint != m_lastStateFingerprint) {
        zcosmic_toplevel_handle_v1_send_state(m_resource, &states);
        m_lastStateFingerprint = stateFingerprint;
        changed = true;
    }
    wl_array_release(&states);

    const auto monitor = window->m_monitor.lock();
    wl_resource* currentOutput = nullptr;
    if (monitor) {
        auto resources = ProtocolUtils::outputResourcesFor(monitor, client);
        if (!resources.empty())
            currentOutput = resources.front();
    }

    if (currentOutput != m_lastOutput) {
        if (m_lastOutput)
            zcosmic_toplevel_handle_v1_send_output_leave(m_resource, m_lastOutput);
        if (currentOutput)
            zcosmic_toplevel_handle_v1_send_output_enter(m_resource, currentOutput);
        m_lastOutput = currentOutput;
        changed = true;
    }

    if (version >= 3) {
        wl_resource* currentWorkspace =
            ProtocolUtils::extWorkspaceResourceFor(window->m_workspace, client);
        if (currentWorkspace != m_lastWorkspace) {
            if (m_lastWorkspace)
                zcosmic_toplevel_handle_v1_send_ext_workspace_leave(m_resource, m_lastWorkspace);
            if (currentWorkspace)
                zcosmic_toplevel_handle_v1_send_ext_workspace_enter(m_resource, currentWorkspace);
            m_lastWorkspace = currentWorkspace;
            changed = true;
        }
    }

    if (version >= 2 && currentOutput) {
        if (const auto geometry = ProtocolUtils::monitorRelativeWindowBox(window)) {
            if (force || !m_haveGeometry || !sameBox(*geometry, m_lastGeometry)) {
                zcosmic_toplevel_handle_v1_send_geometry(
                    m_resource,
                    currentOutput,
                    toInt(geometry->x),
                    toInt(geometry->y),
                    std::max<int32_t>(0, toInt(geometry->width)),
                    std::max<int32_t>(0, toInt(geometry->height)));
                m_lastGeometry = *geometry;
                m_haveGeometry = true;
                changed = true;
            }
        }
    }

    // done terminates a batch of actual changes. Sending it from every polling
    // tick wakes all COSMIC clients (including the full-screen Files desktop
    // surfaces) even when no toplevel state changed.
    //
    // cosmic-client-toolkit ignores zcosmic_toplevel_info_v1.done for the
    // per-toplevel state. It applies the pending COSMIC state only on the next
    // ext_foreign_toplevel_handle_v1.done. Hyprland sends that event only for
    // app_id and title changes. Without this, a new window is not reported
    // until its title changes (the COSMIC App List shows only windows with a
    // changing title), and activated/minimized/workspace changes stay pending.
    if (changed) {
        if (m_manager)
            m_manager->sendDone();
        ProtocolUtils::sendForeignToplevelDone(window, client);
    }
}

CCosmicToplevelInfoManager::CCosmicToplevelInfoManager(CCosmicToplevelProtocol* owner,
                                                       wl_client* client,
                                                       uint32_t version,
                                                       uint32_t id)
    : m_owner(owner) {
    m_resource = wl_resource_create(client, &zcosmic_toplevel_info_v1_interface,
                                    std::min<uint32_t>(version, 3), id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &TOPLEVEL_INFO_IMPL, this,
                                   CCosmicToplevelInfoManager::resourceDestroyed);
}

CCosmicToplevelInfoManager::~CCosmicToplevelInfoManager() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
}

bool CCosmicToplevelInfoManager::good() const {
    return m_resource != nullptr;
}

wl_resource* CCosmicToplevelInfoManager::resource() const {
    return m_resource;
}

CCosmicToplevelProtocol* CCosmicToplevelInfoManager::owner() const {
    return m_owner;
}

CCosmicToplevelInfoManager* CCosmicToplevelInfoManager::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicToplevelInfoManager*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicToplevelInfoManager::requestStop(wl_client*, wl_resource* resource) {
    if (!resource)
        return;
    zcosmic_toplevel_info_v1_send_finished(resource);
}

void CCosmicToplevelInfoManager::requestGetCosmicToplevel(wl_client*,
                                                          wl_resource* resource,
                                                          uint32_t id,
                                                          wl_resource* foreignToplevel) {
    auto* self = fromResource(resource);
    if (self && self->m_owner)
        self->m_owner->createHandle(self, id, foreignToplevel);
}

void CCosmicToplevelInfoManager::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    if (self->m_owner)
        self->m_owner->remove(self);
    delete self;
}

void CCosmicToplevelInfoManager::sendDone() {
    if (m_resource && wl_resource_get_version(m_resource) >= 2)
        zcosmic_toplevel_info_v1_send_done(m_resource);
}

void CCosmicToplevelInfoManager::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

CCosmicToplevelManagerResource::CCosmicToplevelManagerResource(
    CCosmicToplevelProtocol* owner,
    wl_client* client,
    uint32_t version,
    uint32_t id)
    : m_owner(owner) {
    m_resource = wl_resource_create(client, &zcosmic_toplevel_manager_v1_interface,
                                    std::min<uint32_t>(version, 4), id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &TOPLEVEL_MANAGER_IMPL, this,
                                   CCosmicToplevelManagerResource::resourceDestroyed);

    // These are enum values, not a bitmask.  Advertise only operations that
    // have a concrete Hyprland mapping in this bridge.
    wl_array capabilities;
    wl_array_init(&capabilities);
    appendU32(capabilities, 1); // close
    appendU32(capabilities, 2); // activate
    appendU32(capabilities, 3); // maximize
    appendU32(capabilities, 4); // minimize
    appendU32(capabilities, 5); // fullscreen
    if (wl_resource_get_version(m_resource) >= 3)
        appendU32(capabilities, 7); // sticky (floating pin)
    if (wl_resource_get_version(m_resource) >= 4)
        appendU32(capabilities, 8); // move_to_ext_workspace
    zcosmic_toplevel_manager_v1_send_capabilities(m_resource, &capabilities);
    wl_array_release(&capabilities);
}

CCosmicToplevelManagerResource::~CCosmicToplevelManagerResource() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
}

bool CCosmicToplevelManagerResource::good() const {
    return m_resource != nullptr;
}

CCosmicToplevelManagerResource* CCosmicToplevelManagerResource::fromResource(
    wl_resource* resource) {
    return resource ? static_cast<CCosmicToplevelManagerResource*>(
                          wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicToplevelManagerResource::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicToplevelManagerResource::requestClose(wl_client*, wl_resource*,
                                                  wl_resource* toplevel) {
    if (const auto window = windowFor(toplevel))
        window->sendClose();
}

void CCosmicToplevelManagerResource::requestActivate(wl_client*, wl_resource*,
                                                     wl_resource* toplevel,
                                                     wl_resource*) {
    if (const auto window = windowFor(toplevel)) {
        if (auto* handle = toHandle(toplevel); handle && handle->owner())
            handle->owner()->applyMinimized(window, false);
        else {
            window->setHidden(false);
            window->backend().setMinimized(false);
        }
        window->activate(true);
    }
}

void CCosmicToplevelManagerResource::requestSetMaximized(wl_client*, wl_resource*,
                                                         wl_resource* toplevel) {
    requestMaximized(windowFor(toplevel), true);
}

void CCosmicToplevelManagerResource::requestUnsetMaximized(wl_client*, wl_resource*,
                                                           wl_resource* toplevel) {
    requestMaximized(windowFor(toplevel), false);
}

void CCosmicToplevelManagerResource::requestSetMinimized(wl_client*, wl_resource*,
                                                         wl_resource* toplevel) {
    if (const auto window = windowFor(toplevel)) {
        if (auto* handle = toHandle(toplevel); handle && handle->owner())
            handle->owner()->applyMinimized(window, true);
        else {
            window->backend().setMinimized(true);
            window->setHidden(true);
        }
    }
}

void CCosmicToplevelManagerResource::requestUnsetMinimized(wl_client*, wl_resource*,
                                                           wl_resource* toplevel) {
    if (const auto window = windowFor(toplevel)) {
        if (auto* handle = toHandle(toplevel); handle && handle->owner())
            handle->owner()->applyMinimized(window, false);
        else {
            window->setHidden(false);
            window->backend().setMinimized(false);
        }
        window->activate(true);
    }
}

void CCosmicToplevelManagerResource::requestSetFullscreen(wl_client*, wl_resource*,
                                                          wl_resource* toplevel,
                                                          wl_resource* output) {
    requestFullscreen(windowFor(toplevel), true, output);
}

void CCosmicToplevelManagerResource::requestUnsetFullscreen(wl_client*, wl_resource*,
                                                            wl_resource* toplevel) {
    requestFullscreen(windowFor(toplevel), false, nullptr);
}

void CCosmicToplevelManagerResource::requestSetRectangle(wl_client*, wl_resource* managerRes,
                                                         wl_resource* toplevel, wl_resource* surface,
                                                         int32_t x, int32_t y, int32_t width, int32_t height) {
    if (width < 0 || height < 0) {
        if (managerRes)
            wl_resource_post_error(managerRes, ZCOSMIC_TOPLEVEL_MANAGER_V1_ERROR_INVALID_RECTANGLE,
                                   "negative rectangle size");
        return;
    }
    const auto window = windowFor(toplevel);
    auto* handle = toHandle(toplevel);
    if (window && handle && handle->owner())
        handle->owner()->setIconRectangle(window, surface, x, y, width, height);
}

void CCosmicToplevelManagerResource::requestMoveToWorkspace(wl_client*, wl_resource*,
                                                            wl_resource*, wl_resource*,
                                                            wl_resource*) {
    // Legacy zcosmic_workspace_handle_v1 is intentionally unsupported. Current
    // COSMIC applets use move_to_ext_workspace (protocol v4).
}

void CCosmicToplevelManagerResource::requestSetSticky(wl_client*, wl_resource*,
                                                      wl_resource* toplevel) {
    const auto window = windowFor(toplevel);
    if (!Desktop::View::validMapped(window))
        return;
    if (!window->isFloating())
        (void)Config::Actions::floatWindow(Config::Actions::TOGGLE_ACTION_ENABLE, window);
    (void)Config::Actions::pinWindow(Config::Actions::TOGGLE_ACTION_ENABLE, window);
    if (auto* handle = toHandle(toplevel); handle && handle->owner())
        handle->owner()->refreshWindow(window, true);
}

void CCosmicToplevelManagerResource::requestUnsetSticky(wl_client*, wl_resource*,
                                                        wl_resource* toplevel) {
    const auto window = windowFor(toplevel);
    if (!Desktop::View::validMapped(window))
        return;
    (void)Config::Actions::pinWindow(Config::Actions::TOGGLE_ACTION_DISABLE, window);
    if (auto* handle = toHandle(toplevel); handle && handle->owner())
        handle->owner()->refreshWindow(window, true);
}

void CCosmicToplevelManagerResource::requestMoveToExtWorkspace(
    wl_client*, wl_resource*, wl_resource* toplevel,
    wl_resource* workspace, wl_resource*) {
    const auto window = windowFor(toplevel);
    const auto target = ProtocolUtils::workspaceFromExtWorkspace(workspace);
    if (Desktop::View::validMapped(window) && target)
        window->moveToWorkspace(target);
}

void CCosmicToplevelManagerResource::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    if (self->m_owner)
        self->m_owner->remove(self);
    delete self;
}

void CCosmicToplevelManagerResource::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

CCosmicToplevelProtocol::CCosmicToplevelProtocol() {
    if (!g_pCompositor || !g_pCompositor->m_wlDisplay)
        return;

    m_infoGlobal = wl_global_create(g_pCompositor->m_wlDisplay,
                                    &zcosmic_toplevel_info_v1_interface,
                                    3, this, CCosmicToplevelProtocol::bindInfo);
    m_managerGlobal = wl_global_create(g_pCompositor->m_wlDisplay,
                                       &zcosmic_toplevel_manager_v1_interface,
                                       4, this, CCosmicToplevelProtocol::bindManager);
    m_lastRefresh = std::chrono::steady_clock::now();
}

CCosmicToplevelProtocol::~CCosmicToplevelProtocol() {
    shutdown();
}

bool CCosmicToplevelProtocol::good() const {
    return m_infoGlobal && m_managerGlobal;
}

void CCosmicToplevelProtocol::bindInfo(wl_client* client, void* data,
                                       uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicToplevelProtocol*>(data);
    if (!self)
        return;

    auto* manager = new CCosmicToplevelInfoManager(self, client, version, id);
    if (!manager->good()) {
        delete manager;
        wl_client_post_no_memory(client);
        return;
    }
    self->m_infoManagers.insert(manager);
}

void CCosmicToplevelProtocol::bindManager(wl_client* client, void* data,
                                          uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicToplevelProtocol*>(data);
    if (!self)
        return;

    auto* manager = new CCosmicToplevelManagerResource(self, client, version, id);
    if (!manager->good()) {
        delete manager;
        wl_client_post_no_memory(client);
        return;
    }
    self->m_managerResources.insert(manager);
}

void CCosmicToplevelProtocol::createHandle(CCosmicToplevelInfoManager* manager,
                                           uint32_t id,
                                           wl_resource* foreignToplevel) {
    if (!manager || !manager->resource())
        return;

    const auto window = ProtocolUtils::windowFromForeignToplevel(foreignToplevel);
    const auto client = wl_resource_get_client(manager->resource());
    if (!window) {
        wl_client_post_implementation_error(
            client,
            "hyprmic: get_cosmic_toplevel received an unknown ext_foreign_toplevel_handle_v1");
        return;
    }

    auto* handle = new CCosmicToplevelHandle(
        this, manager, client, wl_resource_get_version(manager->resource()), id, window);
    if (!handle->good()) {
        delete handle;
        wl_client_post_no_memory(client);
        return;
    }

    m_handles.insert(handle);
    handle->refresh(true);
}

void CCosmicToplevelProtocol::remove(CCosmicToplevelHandle* handle) {
    m_handles.erase(handle);
}

void CCosmicToplevelProtocol::remove(CCosmicToplevelInfoManager* manager) {
    m_infoManagers.erase(manager);
    for (auto* handle : m_handles) {
        if (handle && handle->m_manager == manager)
            handle->m_manager = nullptr;
    }
}

void CCosmicToplevelProtocol::remove(CCosmicToplevelManagerResource* manager) {
    m_managerResources.erase(manager);
}

bool CCosmicToplevelProtocol::minimized(const PHLWINDOW& window) const {
    if (!window)
        return false;
    return m_minimizedWindows.contains(reinterpret_cast<std::uintptr_t>(window.get()));
}

void CCosmicToplevelProtocol::setMinimized(const PHLWINDOW& window, bool value) {
    if (!window)
        return;

    const auto key = reinterpret_cast<std::uintptr_t>(window.get());
    if (value)
        m_minimizedWindows.insert(key);
    else
        m_minimizedWindows.erase(key);
    refreshWindow(window, true);
}

void CCosmicToplevelProtocol::setIconRectangle(const PHLWINDOW& window, wl_resource* surface,
                                               int32_t x, int32_t y, int32_t width, int32_t height) {
    if (!window)
        return;

    const auto key = reinterpret_cast<std::uintptr_t>(window.get());
    if (width == 0 && height == 0) {
        if (auto it = m_dockRects.find(key); it != m_dockRects.end())
            it->second.globalBox = {};
        return;
    }

    const auto wlSurf = surface ? CWLSurfaceResource::fromResource(surface) : nullptr;
    const auto hlSurf = wlSurf ? Desktop::View::CWLSurface::fromResource(wlSurf) : nullptr;
    const auto surfBox = hlSurf ? hlSurf->getSurfaceBoxGlobal() : std::nullopt;
    if (!surfBox.has_value())
        return;

    auto& entry = m_dockRects[key];
    entry.globalBox = CBox{
        surfBox->x + static_cast<double>(x),
        surfBox->y + static_cast<double>(y),
        static_cast<double>(width),
        static_cast<double>(height),
    };
}

void CCosmicToplevelProtocol::applyMinimized(const PHLWINDOW& window, bool value) {
    if (!window)
        return;

    const auto key = reinterpret_cast<std::uintptr_t>(window.get());
    if (value) {
        if (window->isFloating()) {
            if (const auto box = window->logicalBox()) {
                auto& entry = m_dockRects[key];
                entry.savedFloatingBox = *box;
                entry.hasSavedFloatingBox = true;
            }
        }
        setMinimized(window, true);
        window->backend().setMinimized(true);
        window->setHidden(true);
        if (g_pHyprRenderer && window->m_monitor.lock())
            g_pHyprRenderer->damageMonitor(window->m_monitor.lock());
    } else {
        setMinimized(window, false);
        window->setHidden(false);
        window->backend().setMinimized(false);
        // Smooth macOS Dock pop-out restore animation when Dock icon rect is known
        // for a floating window.
        if (window->isFloating()) {
            if (auto it = m_dockRects.find(key); it != m_dockRects.end() &&
                it->second.globalBox.width > 0 && it->second.hasSavedFloatingBox) {
                if (const auto target = window->windowTarget()) {
                    const auto saved = it->second.savedFloatingBox;
                    target->setPositionGlobal(it->second.globalBox);
                    target->warpPositionSize();
                    target->setPositionGlobal(saved);
                    g_layoutManager->setTargetGeom(saved, target);
                }
            }
        }
        if (g_pHyprRenderer && window->m_monitor.lock())
            g_pHyprRenderer->damageMonitor(window->m_monitor.lock());
    }
}

void CCosmicToplevelProtocol::windowClosed(const PHLWINDOW& window) {
    if (!window)
        return;

    const auto key = reinterpret_cast<std::uintptr_t>(window.get());
    m_minimizedWindows.erase(key);
    m_dockRects.erase(key);

    // ext_foreign_toplevel_handle_v1.closed is the authoritative close event
    // for protocol v2/v3 clients. Do not emit any COSMIC state/done events
    // after it: cosmic-client-toolkit removes its combined toplevel record as
    // soon as the native close arrives and intentionally panics on a later
    // extension event. Keep the protocol object inert until the client sends
    // its destroy request.
    for (auto* handle : m_handles) {
        if (handle && handle->window() == window)
            handle->m_window.reset();
    }
}

void CCosmicToplevelProtocol::refreshWindow(const PHLWINDOW& window, bool force) {
    if (!window)
        return;

    const auto handles = m_handles;
    for (auto* handle : handles) {
        if (handle && handle->window() == window)
            handle->refresh(force);
    }
}

void CCosmicToplevelProtocol::refreshAll() {
    const auto handles = m_handles;
    for (auto* handle : handles) {
        if (!handle)
            continue;
        if (const auto window = handle->window(); Desktop::View::validMapped(window))
            handle->refresh(false);
    }
}

void CCosmicToplevelProtocol::tick() {
    const auto now = std::chrono::steady_clock::now();
    if (now - m_lastRefresh < std::chrono::milliseconds(100))
        return;
    m_lastRefresh = now;
    refreshAll();
}

void CCosmicToplevelProtocol::shutdown() {
    const auto handles = m_handles;
    for (auto* handle : handles) {
        if (handle)
            handle->destroyResource();
    }
    m_handles.clear();

    const auto managers = m_managerResources;
    for (auto* manager : managers) {
        if (manager)
            manager->destroyResource();
    }
    m_managerResources.clear();

    const auto infoManagers = m_infoManagers;
    for (auto* manager : infoManagers) {
        if (manager)
            manager->destroyResource();
    }
    m_infoManagers.clear();

    if (m_managerGlobal) {
        wl_global_destroy(m_managerGlobal);
        m_managerGlobal = nullptr;
    }
    if (m_infoGlobal) {
        wl_global_destroy(m_infoGlobal);
        m_infoGlobal = nullptr;
    }
}

} // namespace Hyprmic
