#include "compat.hpp"
#include "globals.hpp"
#include "CosmicInputSettings.hpp"
#include "protocols/CosmicOverlap.hpp"
#include "protocols/CosmicToplevel.hpp"
#include "protocols/CosmicWorkspaceCapture.hpp"

#include <hyprland/src/config/lua/bindings/LuaBindingsInternal.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>

#include <optional>
#include <stdexcept>

namespace {

std::unique_ptr<Hyprmic::CCosmicOverlapProtocol> g_overlap;
std::unique_ptr<Hyprmic::CCosmicToplevelProtocol> g_toplevel;
std::unique_ptr<Hyprmic::CCosmicWorkspaceCaptureSourceProtocol> g_workspaceCapture;
std::unique_ptr<Hyprmic::CCosmicInputSettingsAdapter> g_inputSettings;
std::optional<CHyprSignalListener> g_tickListener;
std::optional<CHyprSignalListener> g_windowOpenLateListener;
std::optional<CHyprSignalListener> g_windowCloseListener;

void tick() {
    if (g_overlap)
        g_overlap->tick();
    if (g_toplevel)
        g_toplevel->tick();
}

void windowOpened(PHLWINDOW window) {
    if (!Desktop::View::validMapped(window) || window->shouldntFocus() ||
        window->m_ruleApplicator->noFocus().valueOrDefault() ||
        window->m_ruleApplicator->static_.noInitialFocus.value_or(false) ||
        !window->m_workspace || !window->m_workspace->isVisible() ||
        Desktop::focusState()->window() == window)
        return;

    // Hyprland deliberately preserves keyboard focus while any interactive
    // layer surface is active. That is normally correct, but an on-demand
    // launcher/desktop layer is also the component that starts applications in
    // a COSMIC session. Restore normal initial focus once the new window has
    // completed mapping; exclusive layers (lock screens, permission prompts,
    // etc.) must continue to retain focus.
    const auto focusedSurface = Desktop::focusState()->surface();
    const auto focusedLayer = focusedSurface ?
        Desktop::viewState()->query()
            .type(Desktop::View::VIEW_TYPE_LAYER_SURFACE)
            .surface(focusedSurface)
            .runLayer() :
        nullptr;

    if (!Desktop::View::validMapped(focusedLayer) ||
        focusedLayer->m_keyboardInteractivity != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND)
        return;

    Desktop::focusState()->fullWindowFocus(window, Desktop::FOCUS_REASON_NEW_WINDOW);
}

void windowClosed(PHLWINDOW window) {
    if (g_toplevel)
        g_toplevel->windowClosed(window);
}

// hyprbars actions execute after focusing the clicked window. Expose the one
// conventional title-bar action Hyprland does not provide as a native Lua
// dispatcher: minimize while keeping COSMIC's toplevel state in sync so its
// Minimize/AppList applets can restore the window.
int minimizeActive(lua_State* L) {
    const auto window = Desktop::focusState()->window();
    if (!window) {
        lua_pushboolean(L, false);
        return 1;
    }

    if (g_toplevel)
        g_toplevel->setMinimized(window, true);
    window->backend().setMinimized(true);
    window->setHidden(true);

    lua_pushboolean(L, true);
    return 1;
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
    g_inputSettings = std::make_unique<Hyprmic::CCosmicInputSettingsAdapter>();

    if (!g_overlap->good() || !g_toplevel->good() || !g_workspaceCapture->good()) {
        HyprlandAPI::addNotification(
            PHANDLE,
            "[hyprmic] One or more COSMIC Wayland globals failed to initialize",
            CHyprColor{1.0, 0.55, 0.15, 1.0},
            8000);
    }

    g_tickListener.emplace(Event::bus()->m_events.tick.listen([] { tick(); }));
    g_windowOpenLateListener.emplace(
        Event::bus()->m_events.window.openLate.listen([](PHLWINDOW window) { windowOpened(window); }));
    g_windowCloseListener.emplace(
        Event::bus()->m_events.window.close.listen([](PHLWINDOW window) { windowClosed(window); }));

    HyprlandAPI::addLuaFunction(PHANDLE, "hyprmic", "minimize_active", minimizeActive);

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
    g_windowOpenLateListener.reset();
    g_tickListener.reset();

    g_inputSettings.reset();
    g_workspaceCapture.reset();
    g_toplevel.reset();
    g_overlap.reset();
    PHANDLE = nullptr;
}
