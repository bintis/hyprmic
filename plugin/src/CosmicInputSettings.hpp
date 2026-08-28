#pragma once

#include "compat.hpp"

#include <hyprland/src/managers/eventLoop/EventLoopManager.hpp>
#include <hyprland/src/pointer/PointerManager.hpp>

namespace Hyprmic {

// cosmic-settings writes "Focus follows cursor" / "Cursor follows focus" to
// cosmic-config value files that only cosmic-comp itself watches; under
// Hyprland nothing ever reads them, so the toggles are silently inert. This
// adapter watches the same files cosmic-comp does and reapplies them live:
// focus-follows-cursor maps onto Hyprland's native
// `input:follow_mouse`, while cursor-follows-focus (which Hyprland has no
// native equivalent for) is reproduced by warping the pointer to the newly
// active window whenever focus changes for a reason other than the pointer
// already being there.
class CCosmicInputSettingsAdapter {
  public:
    CCosmicInputSettingsAdapter();
    ~CCosmicInputSettingsAdapter();

    CCosmicInputSettingsAdapter(const CCosmicInputSettingsAdapter&) = delete;
    CCosmicInputSettingsAdapter& operator=(const CCosmicInputSettingsAdapter&) = delete;

  private:
    void reconcile();
    void onInotifyEvent();
    void windowActivated(PHLWINDOW window, Desktop::eFocusReason reason);

    std::string m_watchDir;
    int m_inotifyFd = -1; // owned by g_pEventLoopManager once handed to doOnReadable(); read from here, don't close it
    WP<SReadableWaiter> m_readableWaiter;
    CHyprSignalListener m_windowActiveListener;

    std::optional<bool> m_focusFollowsCursor;
    std::optional<bool> m_cursorFollowsFocus;
};

} // namespace Hyprmic
