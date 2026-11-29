#include "CosmicOverlap.hpp"

#include <cmath>

namespace Hyprmic {
namespace {

const struct zcosmic_overlap_notification_v1_interface NOTIFICATION_IMPL{
    .destroy = CCosmicOverlapNotification::requestDestroy,
};

const struct zcosmic_overlap_notify_v1_interface MANAGER_IMPL{
    .notify_on_overlap = CCosmicOverlapProtocol::notifyOnOverlap,
};

bool sameOverlapBox(const CBox& lhs, const CBox& rhs) {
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

} // namespace

CCosmicOverlapNotification::CCosmicOverlapNotification(CCosmicOverlapProtocol* owner,
                                                       wl_client* client,
                                                       uint32_t version,
                                                       uint32_t id,
                                                       wl_resource* targetLayerResource)
    : m_owner(owner) {
    m_resource = wl_resource_create(client, &zcosmic_overlap_notification_v1_interface,
                                    std::min<uint32_t>(version, 1), id);
    if (!m_resource)
        return;

    const auto target = ProtocolUtils::layerShellResourceFromRaw(targetLayerResource);
    m_targetResource = target;
    m_targetView = ProtocolUtils::layerViewForResource(target);

    wl_resource_set_implementation(m_resource, &NOTIFICATION_IMPL, this,
                                   CCosmicOverlapNotification::resourceDestroyed);
}

CCosmicOverlapNotification::~CCosmicOverlapNotification() {
    if (m_resource)
        wl_resource_set_user_data(m_resource, nullptr);
}

bool CCosmicOverlapNotification::good() const {
    return m_resource != nullptr && !m_targetResource.expired();
}

CCosmicOverlapNotification* CCosmicOverlapNotification::fromResource(wl_resource* resource) {
    return resource ? static_cast<CCosmicOverlapNotification*>(wl_resource_get_user_data(resource))
                    : nullptr;
}

void CCosmicOverlapNotification::requestDestroy(wl_client*, wl_resource* resource) {
    if (resource)
        wl_resource_destroy(resource);
}

void CCosmicOverlapNotification::resourceDestroyed(wl_resource* resource) {
    auto* self = fromResource(resource);
    if (!self)
        return;

    self->m_resource = nullptr;
    if (self->m_owner)
        self->m_owner->remove(self);
    delete self;
}

void CCosmicOverlapNotification::destroyResource() {
    if (m_resource)
        wl_resource_destroy(m_resource);
}

void CCosmicOverlapNotification::refresh() {
    if (!m_resource)
        return;

    auto* client = wl_resource_get_client(m_resource);
    auto targetResource = m_targetResource.lock();
    auto targetView = m_targetView.lock();
    if (!targetResource || !Desktop::View::validMapped(targetView)) {
        for (const auto& [identifier, _] : m_reportedLayers)
            zcosmic_overlap_notification_v1_send_layer_leave(m_resource, identifier.c_str());
        m_reportedLayers.clear();
        for (const auto& [toplevelRes, _] : m_reportedToplevels) {
            if (ProtocolUtils::isLiveForeignToplevelResource(toplevelRes, client))
                zcosmic_overlap_notification_v1_send_toplevel_leave(m_resource, toplevelRes);
        }
        m_reportedToplevels.clear();
        return;
    }

    const auto targetBox = ProtocolUtils::globalLayerBox(targetView);
    if (!targetBox)
        return;

    std::unordered_map<std::string, SReportedLayer> current;

    for (const auto& otherView : Desktop::layerState()->layers()) {
        if (!Desktop::View::validMapped(otherView) || otherView == targetView)
            continue;

        const auto otherResource = otherView->m_layerSurface.lock();
        if (!otherResource)
            continue;

        const auto otherBox = ProtocolUtils::globalLayerBox(otherView);
        if (!otherBox)
            continue;

        const auto overlap = ProtocolUtils::intersect(*targetBox, *otherBox);
        if (!overlap)
            continue;

        auto relative = *overlap;
        relative.x -= targetBox->x;
        relative.y -= targetBox->y;

        SReportedLayer reported{
            .namespaceName = otherResource->m_layerNamespace,
            .exclusive = static_cast<uint32_t>(std::max<int32_t>(0, otherResource->m_current.exclusive)),
            .layer = static_cast<uint32_t>(otherResource->m_current.layer),
            .relativeBox = relative,
        };

        const auto identifier = ProtocolUtils::layerIdentifier(otherResource);
        const auto prev = m_reportedLayers.find(identifier);
        current.emplace(identifier, reported);

        if (prev == m_reportedLayers.end() ||
            prev->second.exclusive != reported.exclusive ||
            prev->second.layer != reported.layer ||
            !sameOverlapBox(prev->second.relativeBox, relative)) {
            zcosmic_overlap_notification_v1_send_layer_enter(
                m_resource,
                identifier.c_str(),
                reported.namespaceName.c_str(),
                reported.exclusive,
                reported.layer,
                toInt(relative.x),
                toInt(relative.y),
                std::max<int32_t>(0, toInt(relative.width)),
                std::max<int32_t>(0, toInt(relative.height)));
        }
    }

    for (const auto& [identifier, _] : m_reportedLayers) {
        if (!current.contains(identifier))
            zcosmic_overlap_notification_v1_send_layer_leave(m_resource, identifier.c_str());
    }

    m_reportedLayers = std::move(current);

    // Emit toplevel_enter / toplevel_leave for windows visible on the layer's
    // monitor so COSMIC Dock auto-hide ("Dodge windows" / Intellihide) works
    // identically to macOS Dock.
    std::unordered_map<wl_resource*, CBox> currentToplevels;
    const auto targetMonitor = targetView->m_monitor.lock();
    if (targetMonitor && Desktop::windowState()) {
        const auto activeWs = targetMonitor->m_activeSpecialWorkspace ?
            targetMonitor->m_activeSpecialWorkspace : targetMonitor->m_activeWorkspace;

        for (const auto& window : Desktop::windowState()->windows()) {
            if (!Desktop::View::validMapped(window) || window->isHidden())
                continue;
            const bool isPinnedFloating = window->isFloating() && (window->m_state & Desktop::View::WINDOW_STATE_PINNED);
            if (!isPinnedFloating && window->m_workspace != activeWs)
                continue;

            const auto winBox = ProtocolUtils::globalWindowBox(window);
            if (!winBox)
                continue;

            const auto overlap = ProtocolUtils::intersect(*targetBox, *winBox);
            if (!overlap)
                continue;

            auto relative = *overlap;
            relative.x -= targetBox->x;
            relative.y -= targetBox->y;

            for (auto* handleRes : ProtocolUtils::foreignToplevelResourcesFor(window, client)) {
                currentToplevels.emplace(handleRes, relative);
                const auto prev = m_reportedToplevels.find(handleRes);
                if (prev == m_reportedToplevels.end() || !sameOverlapBox(prev->second, relative)) {
                    zcosmic_overlap_notification_v1_send_toplevel_enter(
                        m_resource,
                        handleRes,
                        toInt(relative.x),
                        toInt(relative.y),
                        std::max<int32_t>(0, toInt(relative.width)),
                        std::max<int32_t>(0, toInt(relative.height)));
                }
            }
        }
    }

    for (const auto& [handleRes, _] : m_reportedToplevels) {
        if (!currentToplevels.contains(handleRes) &&
            ProtocolUtils::isLiveForeignToplevelResource(handleRes, client)) {
            zcosmic_overlap_notification_v1_send_toplevel_leave(m_resource, handleRes);
        }
    }

    m_reportedToplevels = std::move(currentToplevels);
}

CCosmicOverlapProtocol::CCosmicOverlapProtocol() {
    if (!g_pCompositor || !g_pCompositor->m_wlDisplay)
        return;

    m_global = wl_global_create(g_pCompositor->m_wlDisplay,
                                &zcosmic_overlap_notify_v1_interface,
                                1,
                                this,
                                CCosmicOverlapProtocol::bindManager);
    m_lastRefresh = std::chrono::steady_clock::now();
}

CCosmicOverlapProtocol::~CCosmicOverlapProtocol() {
    shutdown();
}

bool CCosmicOverlapProtocol::good() const {
    return m_global != nullptr;
}

void CCosmicOverlapProtocol::bindManager(wl_client* client, void* data,
                                         uint32_t version, uint32_t id) {
    auto* self = static_cast<CCosmicOverlapProtocol*>(data);
    if (!self)
        return;

    auto* resource = wl_resource_create(client, &zcosmic_overlap_notify_v1_interface,
                                        std::min<uint32_t>(version, 1), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }

    self->m_managers.insert(resource);
    wl_resource_set_implementation(resource, &MANAGER_IMPL, self,
                                   CCosmicOverlapProtocol::managerDestroyed);
}

void CCosmicOverlapProtocol::notifyOnOverlap(wl_client* client,
                                             wl_resource* manager,
                                             uint32_t id,
                                             wl_resource* layerSurface) {
    auto* self = manager ? static_cast<CCosmicOverlapProtocol*>(wl_resource_get_user_data(manager))
                         : nullptr;
    if (!self)
        return;

    auto* notification = new CCosmicOverlapNotification(
        self, client, wl_resource_get_version(manager), id, layerSurface);
    if (!notification->good()) {
        delete notification;
        wl_client_post_implementation_error(client,
            "hyprmic: notify_on_overlap was called with an unknown layer surface");
        return;
    }

    self->m_notifications.insert(notification);
    notification->refresh();
}

void CCosmicOverlapProtocol::managerDestroyed(wl_resource* manager) {
    if (!manager)
        return;
    auto* self = static_cast<CCosmicOverlapProtocol*>(wl_resource_get_user_data(manager));
    if (self)
        self->m_managers.erase(manager);
}

void CCosmicOverlapProtocol::remove(CCosmicOverlapNotification* notification) {
    m_notifications.erase(notification);
}

void CCosmicOverlapProtocol::tick() {
    const auto now = std::chrono::steady_clock::now();
    if (now - m_lastRefresh < std::chrono::milliseconds(50))
        return;
    refreshNow();
}

void CCosmicOverlapProtocol::refreshNow() {
    m_lastRefresh = std::chrono::steady_clock::now();

    const auto copy = m_notifications;
    for (auto* notification : copy) {
        if (notification)
            notification->refresh();
    }
}

void CCosmicOverlapProtocol::shutdown() {
    const auto notifications = m_notifications;
    for (auto* notification : notifications) {
        if (notification)
            notification->destroyResource();
    }
    m_notifications.clear();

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
