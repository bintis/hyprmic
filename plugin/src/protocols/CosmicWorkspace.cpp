#include "CosmicWorkspace.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace Hyprmic {
namespace {

const struct zcosmic_workspace_manager_v2_interface WORKSPACE_MANAGER_IMPL{
    .get_cosmic_workspace = CCosmicWorkspaceProtocol::requestGetCosmicWorkspace,
    .destroy              = CCosmicWorkspaceProtocol::requestManagerDestroy,
};

const struct zcosmic_workspace_handle_v2_interface WORKSPACE_HANDLE_IMPL{
    .destroy          = CCosmicWorkspaceHandleV2::requestDestroy,
    .rename           = CCosmicWorkspaceHandleV2::requestRename,
    .set_tiling_state = CCosmicWorkspaceHandleV2::requestSetTilingState,
    .move_before      = CCosmicWorkspaceHandleV2::requestMoveBefore,
    .move_after       = CCosmicWorkspaceHandleV2::requestMoveAfter,
    .pin              = CCosmicWorkspaceHandleV2::requestPin,
    .unpin            = CCosmicWorkspaceHandleV2::requestUnpin,
};

bool isWorkspacePersistent(const PHLWORKSPACE& workspace) {
    if (!workspace)
        return false;
    if (const auto* regular = dynamic_cast<const Workspace::CRegularWorkspace*>(workspace.get()))
        return regular->isPersistent();
    return false;
}

void arrangeFloatingWindowOnMonitor(const PHLWINDOW& window, size_t index) {
    if (!Desktop::View::validMapped(window))
        return;

    const auto monitor = window->m_monitor.lock();
    if (!monitor)
        return;

    CBox usable{monitor->m_position, monitor->m_size};
    monitor->m_reservedArea.applyip(usable);

    const double width  = std::max(640.0, std::min(1600.0, std::round(usable.w * 0.70)));
    const double height = std::max(480.0, std::min(1040.0, std::round(usable.h * 0.74)));
    const double stepX  = static_cast<double>((index % 6) * 44);
    const double stepY  = static_cast<double>((index % 6) * 36);
    const double x      = std::min(usable.x + usable.w - width, usable.x + (usable.w - width) / 2.0 + stepX);
    const double y      = std::min(usable.y + usable.h - height, usable.y + (usable.h - height) / 2.0 + stepY);

    if (const auto target = window->windowTarget()) {
        CBox targetBox{x, y, width, height};
        target->setPositionGlobal(targetBox);
        target->damageEntire();
        g_layoutManager->setTargetGeom(target->position(), target);
    }
}

} // namespace

CCosmicWorkspaceHandleV2::CCosmicWorkspaceHandleV2(CCosmicWorkspaceProtocol* owner,
                                                   wl_client* client,
                                                   uint32_t version,
                                                   uint32_t id,
                                                   wl_resource* extWorkspaceResource,
                                                   const PHLWORKSPACE& workspace)
    : m_owner(owner), m_extWorkspaceResource(extWorkspaceResource), m_workspace(workspace) {
    m_resource = wl_resource_create(client, &zcosmic_workspace_handle_v2_interface,
                                    std::min<uint32_t>(version, 2), id);
    if (!m_resource)
        return;

    wl_resource_set_implementation(m_resource, &WORKSPACE_HANDLE_IMPL, this,
                                   CCosmicWorkspaceHandleV2::resourceDestroyed);

    if (workspace) {
        m_listeners.destroyed = workspace->m_events.destroy.listen([this] {
            m_workspace.reset();
            m_extWorkspaceResource = nullptr;
        });
    }

    // Capabilities bitfield: rename(1) | set_tiling_state(2) | pin(3) | move(4) = 7.
    const uint32_t caps = wl_resource_get_version(m_resource) >= 2 ? 7U : 3U;
    zcosmic_workspace_handle_v2_send_capabilities(m_resource, caps);
    refresh(true);
}

CCosmicWorkspaceHandleV2::~CCosmicWorkspaceHandleV2() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
}

bool CCosmicWorkspaceHandleV2::good() const {
    return m_resource != nullptr;
}

PHLWORKSPACE CCosmicWorkspaceHandleV2::workspace() const {
    return m_workspace.lock();
}

wl_resource* CCosmicWorkspaceHandleV2::extWorkspaceResource() const {
    return m_extWorkspaceResource;
}

CCosmicWorkspaceHandleV2* CCosmicWorkspaceHandleV2::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicWorkspaceHandleV2*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicWorkspaceHandleV2::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicWorkspaceHandleV2::requestRename(wl_client*, wl_resource* resource, const char* name) {
    auto* self = fromResource(resource);
    if (!self || !name)
        return;
    if (const auto ws = self->workspace()) {
        ws->rename(name);
        ProtocolUtils::scheduleExtWorkspaceDone();
    }
}

void CCosmicWorkspaceHandleV2::requestSetTilingState(wl_client*, wl_resource* resource, uint32_t state) {
    auto* self = fromResource(resource);
    if (!self || !self->m_owner)
        return;
    if (const auto ws = self->workspace()) {
        const bool tiling = (state == ZCOSMIC_WORKSPACE_HANDLE_V2_TILING_STATE_TILING_ENABLED);
        self->m_owner->setWorkspaceTiling(ws, tiling, true);
    }
}

void CCosmicWorkspaceHandleV2::requestMoveBefore(wl_client*, wl_resource* resource,
                                                 wl_resource* otherWorkspace, uint32_t) {
    auto* self = fromResource(resource);
    if (!self || !self->m_owner)
        return;
    const auto ws = self->workspace();
    const auto anchor = ProtocolUtils::workspaceFromExtWorkspace(otherWorkspace);
    if (ws && anchor)
        self->m_owner->reorderWorkspace(ws, anchor, true);
}

void CCosmicWorkspaceHandleV2::requestMoveAfter(wl_client*, wl_resource* resource,
                                                wl_resource* otherWorkspace, uint32_t) {
    auto* self = fromResource(resource);
    if (!self || !self->m_owner)
        return;
    const auto ws = self->workspace();
    const auto anchor = ProtocolUtils::workspaceFromExtWorkspace(otherWorkspace);
    if (ws && anchor)
        self->m_owner->reorderWorkspace(ws, anchor, false);
}

void CCosmicWorkspaceHandleV2::requestPin(wl_client*, wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self || !self->m_owner)
        return;
    if (const auto ws = self->workspace())
        self->m_owner->setWorkspacePinned(ws, true);
}

void CCosmicWorkspaceHandleV2::requestUnpin(wl_client*, wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self || !self->m_owner)
        return;
    if (const auto ws = self->workspace())
        self->m_owner->setWorkspacePinned(ws, false);
}

void CCosmicWorkspaceHandleV2::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    if (self->m_owner)
        self->m_owner->remove(self);
    delete self;
}

void CCosmicWorkspaceHandleV2::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

void CCosmicWorkspaceHandleV2::refresh(bool force) {
    if (!m_resource || !m_owner)
        return;

    const auto ws = m_workspace.lock();
    if (!ws)
        return;

    const uint32_t tilingState = m_owner->workspaceTilingEnabled(ws) ?
        ZCOSMIC_WORKSPACE_HANDLE_V2_TILING_STATE_TILING_ENABLED :
        ZCOSMIC_WORKSPACE_HANDLE_V2_TILING_STATE_FLOATING_ONLY;

    bool changed = false;
    if (force || tilingState != m_lastTilingState) {
        zcosmic_workspace_handle_v2_send_tiling_state(m_resource, tilingState);
        m_lastTilingState = tilingState;
        changed = true;
    }

    if (wl_resource_get_version(m_resource) >= 2) {
        const uint32_t state = isWorkspacePersistent(ws) ? static_cast<uint32_t>(ZCOSMIC_WORKSPACE_HANDLE_V2_STATE_PINNED) : 0U;
        if (force || state != m_lastState) {
            zcosmic_workspace_handle_v2_send_state(m_resource, state);
            m_lastState = state;
            changed = true;
        }
    }

    if (changed)
        ProtocolUtils::scheduleExtWorkspaceDone();
}

CCosmicWorkspaceProtocol::CCosmicWorkspaceProtocol() {
    m_defaultAutotile = readCosmicAutotileDefault();

    if (!g_pCompositor || !g_pCompositor->m_wlDisplay)
        return;

    m_global = wl_global_create(g_pCompositor->m_wlDisplay,
                                &zcosmic_workspace_manager_v2_interface,
                                2,
                                this,
                                CCosmicWorkspaceProtocol::bindManager);
    m_lastRefresh = std::chrono::steady_clock::now();
}

CCosmicWorkspaceProtocol::~CCosmicWorkspaceProtocol() {
    shutdown();
}

bool CCosmicWorkspaceProtocol::good() const {
    return m_global != nullptr;
}

bool CCosmicWorkspaceProtocol::readCosmicAutotileDefault() const {
    const char* home = std::getenv("HOME");
    if (!home || !*home)
        return true;

    std::ifstream file(std::string(home) + "/.config/cosmic/com.system76.CosmicComp/v1/autotile");
    if (!file.good())
        return true;

    std::stringstream ss;
    ss << file.rdbuf();
    std::string val = ss.str();
    const auto first = val.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return true;
    const auto last = val.find_last_not_of(" \t\r\n");
    return val.substr(first, last - first + 1) != "false";
}

void CCosmicWorkspaceProtocol::bindManager(wl_client* client, void* data, uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicWorkspaceProtocol*>(data);
    if (!self)
        return;

    auto* resource = wl_resource_create(client, &zcosmic_workspace_manager_v2_interface,
                                        std::min<uint32_t>(version, 2), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }

    self->m_managers.insert(resource);
    wl_resource_set_implementation(resource, &WORKSPACE_MANAGER_IMPL, self,
                                   CCosmicWorkspaceProtocol::managerDestroyed);
}

void CCosmicWorkspaceProtocol::requestGetCosmicWorkspace(wl_client* client, wl_resource* manager,
                                                         uint32_t id, wl_resource* extWorkspace) {
    auto* self = manager ? static_cast<CCosmicWorkspaceProtocol*>(wl_resource_get_user_data(manager))
                         : nullptr;
    if (!self)
        return;

    for (const auto* existing : self->m_handles) {
        if (existing && existing->extWorkspaceResource() == extWorkspace) {
            wl_resource_post_error(manager, ZCOSMIC_WORKSPACE_MANAGER_V2_ERROR_WORKSPACE_EXISTS,
                                   "zcosmic_workspace_handle_v2 already exists for ext_workspace_handle_v1");
            return;
        }
    }

    const auto workspace = ProtocolUtils::workspaceFromExtWorkspace(extWorkspace);
    auto* handle = new CCosmicWorkspaceHandleV2(
        self, client, wl_resource_get_version(manager), id, extWorkspace, workspace);
    if (!handle->good()) {
        delete handle;
        wl_client_post_no_memory(client);
        return;
    }

    self->m_handles.insert(handle);
}

void CCosmicWorkspaceProtocol::requestManagerDestroy(wl_client*, wl_resource* manager) {
    if (manager)
        wl_resource_destroy(manager);
}

void CCosmicWorkspaceProtocol::managerDestroyed(wl_resource* manager) {
    if (!manager)
        return;
    auto* self = static_cast<CCosmicWorkspaceProtocol*>(wl_resource_get_user_data(manager));
    if (self)
        self->m_managers.erase(manager);
}

void CCosmicWorkspaceProtocol::remove(CCosmicWorkspaceHandleV2* handle) {
    m_handles.erase(handle);
}

bool CCosmicWorkspaceProtocol::workspaceTilingEnabled(const PHLWORKSPACE& workspace) const {
    if (!workspace)
        return m_defaultAutotile;

    const auto it = m_workspaceTilingOverrides.find(workspace->addressableName());
    if (it != m_workspaceTilingOverrides.end())
        return it->second;

    return m_defaultAutotile;
}

void CCosmicWorkspaceProtocol::setDefaultAutotile(bool autotile) {
    if (m_defaultAutotile == autotile)
        return;
    m_defaultAutotile = autotile;
    refreshAll(false);
}

void CCosmicWorkspaceProtocol::setWorkspaceTiling(const PHLWORKSPACE& workspace,
                                                  bool tilingEnabled,
                                                  bool transformExisting) {
    if (!workspace)
        return;

    m_workspaceTilingOverrides[workspace->addressableName()] = tilingEnabled;

    if (transformExisting && Desktop::windowState() && g_layoutManager) {
        size_t floatIndex = 0;
        for (const auto& window : Desktop::windowState()->windows()) {
            if (!Desktop::View::validMapped(window) || window->isHidden() || window->m_workspace != workspace)
                continue;
            if (Fullscreen::controller() && Fullscreen::controller()->isFullscreen(window))
                continue;
            if (window->isFloating() == (!tilingEnabled))
                continue;

            g_layoutManager->changeFloatingMode(window->layoutTarget());
            if (!tilingEnabled && window->isFloating())
                arrangeFloatingWindowOnMonitor(window, floatIndex++);
        }
    }

    refreshAll(false);
}

void CCosmicWorkspaceProtocol::applyWindowWorkspaceMode(const PHLWINDOW& window) {
    if (!Desktop::View::validMapped(window) || !window->m_workspace || !g_layoutManager)
        return;
    if (window->onSpecialWorkspace())
        return;

    const auto it = m_workspaceTilingOverrides.find(window->m_workspace->addressableName());
    if (it == m_workspaceTilingOverrides.end())
        return;

    const bool wantTiling = it->second;
    if (!wantTiling && !window->isFloating()) {
        g_layoutManager->changeFloatingMode(window->layoutTarget());
        size_t count = 0;
        if (Desktop::windowState()) {
            for (const auto& w : Desktop::windowState()->windows()) {
                if (w != window && Desktop::View::validMapped(w) && w->m_workspace == window->m_workspace && w->isFloating())
                    ++count;
            }
        }
        arrangeFloatingWindowOnMonitor(window, count);
    } else if (wantTiling && window->isFloating() && !window->suggestsFloat()) {
        g_layoutManager->changeFloatingMode(window->layoutTarget());
    }
}

void CCosmicWorkspaceProtocol::setWorkspacePinned(const PHLWORKSPACE& workspace, bool pinned) {
    if (!workspace)
        return;

    if (auto* regular = dynamic_cast<Workspace::CRegularWorkspace*>(workspace.get())) {
        regular->setPersistent(pinned);
        refreshAll(false);
    }
}

void CCosmicWorkspaceProtocol::reorderWorkspace(const PHLWORKSPACE& workspace,
                                                const PHLWORKSPACE& anchor,
                                                bool before) {
    if (!workspace || !anchor || workspace == anchor || !State::workspaceState())
        return;

    const auto srcNum = workspace->numberedID();
    const auto dstNum = anchor->numberedID();
    if (!srcNum.has_value() || !dstNum.has_value())
        return;

    std::vector<PHLWORKSPACE> ordered;
    for (const auto& candidateRef : State::workspaceState()->workspaces()) {
        const auto candidate = candidateRef.lock();
        if (!candidate || candidate->type() != Workspace::eWorkspaceType::NORMAL || !candidate->numberedID().has_value())
            continue;
        if (candidate->m_monitor.lock() != anchor->m_monitor.lock() && candidate != workspace)
            continue;
        ordered.push_back(candidate);
    }

    std::ranges::sort(ordered, [](const PHLWORKSPACE& a, const PHLWORKSPACE& b) {
        return a->numberedID().value_or(0) < b->numberedID().value_or(0);
    });

    std::erase(ordered, workspace);
    const auto pos = std::ranges::find(ordered, anchor);
    if (pos == ordered.end())
        return;

    ordered.insert(before ? pos : std::next(pos), workspace);

    std::vector<Workspace::WorkspaceIDContainer> slots;
    slots.reserve(ordered.size());
    for (const auto& w : ordered)
        slots.push_back(w->numberedID().value_or(1));
    std::ranges::sort(slots);

    // Move to temporary high IDs first so swaps never collide.
    constexpr Workspace::WorkspaceIDContainer TEMP_BASE = 90000;
    for (size_t i = 0; i < ordered.size(); ++i)
        ordered[i]->changeID(Workspace::SWorkspaceNumberedID(TEMP_BASE + static_cast<uint32_t>(i)));
    for (size_t i = 0; i < ordered.size(); ++i)
        ordered[i]->changeID(Workspace::SWorkspaceNumberedID(slots[i]));

    ProtocolUtils::scheduleExtWorkspaceDone();
}

void CCosmicWorkspaceProtocol::refreshAll(bool force) {
    const auto copy = m_handles;
    for (auto* handle : copy) {
        if (handle)
            handle->refresh(force);
    }
}

void CCosmicWorkspaceProtocol::tick() {
    const auto now = std::chrono::steady_clock::now();
    if (now - m_lastRefresh < std::chrono::milliseconds(250))
        return;
    m_lastRefresh = now;

    const bool diskAutotile = readCosmicAutotileDefault();
    if (diskAutotile != m_defaultAutotile)
        m_defaultAutotile = diskAutotile;

    refreshAll(false);
}

void CCosmicWorkspaceProtocol::shutdown() {
    const auto handles = m_handles;
    for (auto* handle : handles) {
        if (handle)
            handle->destroyResource();
    }
    m_handles.clear();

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
