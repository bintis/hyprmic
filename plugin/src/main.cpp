#include "compat.hpp"
#include "globals.hpp"
#include "CosmicInputSettings.hpp"
#include "protocols/CosmicCornerRadius.hpp"
#include "protocols/CosmicOverlap.hpp"
#include "protocols/CosmicToplevel.hpp"
#include "protocols/CosmicWorkspace.hpp"
#include "protocols/CosmicWorkspaceCapture.hpp"

#include <hyprland/src/config/lua/bindings/LuaBindingsInternal.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>

#include <optional>
#include <stdexcept>
#include <vector>

namespace {

std::unique_ptr<Hyprmic::CCosmicOverlapProtocol> g_overlap;
std::unique_ptr<Hyprmic::CCosmicToplevelProtocol> g_toplevel;
std::unique_ptr<Hyprmic::CCosmicWorkspaceCaptureSourceProtocol> g_workspaceCapture;
std::unique_ptr<Hyprmic::CCosmicWorkspaceProtocol> g_workspace;
std::unique_ptr<Hyprmic::CCosmicCornerRadiusProtocol> g_cornerRadius;
std::unique_ptr<Hyprmic::CCosmicInputSettingsAdapter> g_inputSettings;
std::vector<CHyprSignalListener> g_listeners;

void tick() {
    if (g_overlap)
        g_overlap->tick();
    if (g_toplevel)
        g_toplevel->tick();
    if (g_workspace)
        g_workspace->tick();
}

void windowOpened(PHLWINDOW window) {
    if (g_workspace)
        g_workspace->applyWindowWorkspaceMode(window);

    if (!Desktop::View::validMapped(window) || window->shouldntFocus() ||
        window->m_ruleApplicator->noFocus().valueOrDefault() ||
        window->m_ruleApplicator->static_.noInitialFocus.value_or(false) ||
        !window->m_workspace || !window->m_workspace->visible() ||
        Desktop::focusState()->window() == window)
        return;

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
    if (g_overlap)
        g_overlap->refreshNow();
}

int minimizeActive(lua_State* L) {
    const auto window = Desktop::focusState()->window();
    if (!window) {
        lua_pushboolean(L, false);
        return 1;
    }

    if (g_toplevel)
        g_toplevel->applyMinimized(window, true);
    else {
        window->backend().setMinimized(true);
        window->setHidden(true);
    }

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

    g_overlap          = std::make_unique<Hyprmic::CCosmicOverlapProtocol>();
    g_toplevel         = std::make_unique<Hyprmic::CCosmicToplevelProtocol>();
    g_workspaceCapture = std::make_unique<Hyprmic::CCosmicWorkspaceCaptureSourceProtocol>();
    g_workspace        = std::make_unique<Hyprmic::CCosmicWorkspaceProtocol>();
    g_cornerRadius     = std::make_unique<Hyprmic::CCosmicCornerRadiusProtocol>();
    g_inputSettings    = std::make_unique<Hyprmic::CCosmicInputSettingsAdapter>();

    if (!g_overlap->good() || !g_toplevel->good() || !g_workspaceCapture->good() ||
        !g_workspace->good() || !g_cornerRadius->good()) {
        HyprlandAPI::addNotification(
            PHANDLE,
            "[hyprmic] One or more COSMIC Wayland globals failed to initialize",
            CHyprColor{1.0, 0.55, 0.15, 1.0},
            8000);
    }

    auto& ev = Event::bus()->m_events;
    g_listeners.push_back(ev.tick.listen([] { tick(); }));
    g_listeners.push_back(ev.window.openLate.listen([](PHLWINDOW window) {
        windowOpened(window);
        if (g_toplevel)
            g_toplevel->refreshWindow(window, false);
        if (g_overlap)
            g_overlap->refreshNow();
    }));
    g_listeners.push_back(ev.window.close.listen([](PHLWINDOW window) { windowClosed(window); }));
    g_listeners.push_back(ev.window.active.listen([](PHLWINDOW, Desktop::eFocusReason) {
        if (g_toplevel)
            g_toplevel->refreshAll();
    }));
    g_listeners.push_back(ev.window.fullscreen.listen([](PHLWINDOW window) {
        if (g_toplevel)
            g_toplevel->refreshWindow(window, false);
        if (g_overlap)
            g_overlap->refreshNow();
    }));
    g_listeners.push_back(ev.window.pin.listen([](PHLWINDOW window) {
        if (g_toplevel)
            g_toplevel->refreshWindow(window, false);
        if (g_overlap)
            g_overlap->refreshNow();
    }));
    g_listeners.push_back(ev.window.moveToWorkspace.listen([](PHLWINDOW window, PHLWORKSPACE) {
        if (g_toplevel)
            g_toplevel->refreshWindow(window, false);
        if (g_overlap)
            g_overlap->refreshNow();
    }));
    g_listeners.push_back(ev.window.minimize.listen([](PHLWINDOW window, bool minimize) {
        if (g_toplevel)
            g_toplevel->applyMinimized(window, minimize);
        if (g_overlap)
            g_overlap->refreshNow();
    }));

    HyprlandAPI::addLuaFunction(PHANDLE, "hyprmic", "minimize_active", minimizeActive);

    return {
        "hyprmic",
        "COSMIC 1.11 shell protocol & macOS visual compatibility for Hyprland 0.57",
        "Hyprmic contributors",
        "0.3.0",
    };
}

APICALL EXPORT void PLUGIN_EXIT() {
    g_listeners.clear();

    g_inputSettings.reset();
    g_cornerRadius.reset();
    g_workspace.reset();
    g_workspaceCapture.reset();
    g_toplevel.reset();
    g_overlap.reset();
    PHANDLE = nullptr;
}
