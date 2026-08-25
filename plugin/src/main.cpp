#include "compat.hpp"
#include "globals.hpp"
#include "protocols/CosmicOverlap.hpp"
#include "protocols/CosmicToplevel.hpp"
#include "protocols/CosmicWorkspaceCapture.hpp"

#include <optional>
#include <stdexcept>

namespace {

std::unique_ptr<Hyprmic::CCosmicOverlapProtocol> g_overlap;
std::unique_ptr<Hyprmic::CCosmicToplevelProtocol> g_toplevel;
std::unique_ptr<Hyprmic::CCosmicWorkspaceCaptureSourceProtocol> g_workspaceCapture;
std::optional<CHyprSignalListener> g_tickListener;
std::optional<CHyprSignalListener> g_windowCloseListener;

void tick() {
    if (g_overlap)
        g_overlap->tick();
    if (g_toplevel)
        g_toplevel->tick();
}

void windowClosed(PHLWINDOW window) {
    if (g_toplevel)
        g_toplevel->windowClosed(window);
}

} // namespace

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    const std::string runtimeHash = __hyprland_api_get_hash();
    const std::string headerHash = __hyprland_api_get_client_hash();
    if (runtimeHash != headerHash) {
        HyprlandAPI::addNotification(
            PHANDLE,
            "[hyprmic] Refusing to load: plugin headers do not match the running Hyprland build",
            CHyprColor{1.0, 0.2, 0.2, 1.0},
            8000);
        throw std::runtime_error("hyprmic: Hyprland ABI mismatch");
    }

    g_overlap = std::make_unique<Hyprmic::CCosmicOverlapProtocol>();
    g_toplevel = std::make_unique<Hyprmic::CCosmicToplevelProtocol>();
    g_workspaceCapture = std::make_unique<Hyprmic::CCosmicWorkspaceCaptureSourceProtocol>();

    if (!g_overlap->good() || !g_toplevel->good() || !g_workspaceCapture->good()) {
        HyprlandAPI::addNotification(
            PHANDLE,
            "[hyprmic] One or more COSMIC Wayland globals failed to initialize",
            CHyprColor{1.0, 0.55, 0.15, 1.0},
            8000);
    }

    g_tickListener.emplace(Event::bus()->m_events.tick.listen([] { tick(); }));
    g_windowCloseListener.emplace(
        Event::bus()->m_events.window.close.listen([](PHLWINDOW window) { windowClosed(window); }));

    HyprlandAPI::addNotification(
        PHANDLE,
        "[hyprmic] COSMIC overlap, toplevel and workspace-capture globals loaded",
        CHyprColor{0.2, 0.8, 0.45, 1.0},
        5000);

    return {
        "hyprmic",
        "COSMIC shell protocol compatibility for Hyprland",
        "Hyprmic contributors",
        "0.2.0",
    };
}

APICALL EXPORT void PLUGIN_EXIT() {
    // Stop callbacks before destroying protocol resources. Existing clients are
    // disconnected from the plugin-owned globals during protocol shutdown.
    g_windowCloseListener.reset();
    g_tickListener.reset();

    g_workspaceCapture.reset();
    g_toplevel.reset();
    g_overlap.reset();
    PHANDLE = nullptr;
}
