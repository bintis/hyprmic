#include "CosmicInputSettings.hpp"

#include <hyprland/src/plugins/PluginAPI.hpp>

#include <cstdlib>
#include <fstream>
#include <sstream>

#include <sys/inotify.h>
#include <unistd.h>

namespace Hyprmic {
namespace {

std::optional<bool> readBoolFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.good())
        return std::nullopt;

    std::stringstream stream;
    stream << file.rdbuf();
    std::string value = stream.str();

    const auto first = value.find_first_not_of(" \t\r\n");
    const auto last = value.find_last_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::nullopt;
    value = value.substr(first, last - first + 1);

    if (value == "true")
        return true;
    if (value == "false")
        return false;
    return std::nullopt;
}

} // namespace

CCosmicInputSettingsAdapter::CCosmicInputSettingsAdapter() {
    const char* home = getenv("HOME");
    if (!home || !*home)
        return;

    m_watchDir = std::string(home) + "/.config/cosmic/com.system76.CosmicComp/v1";

    const int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd < 0) {
        m_watchDir.clear();
        return;
    }

    // cosmic-config writes each value through a temp file + rename, so watch
    // for both an in-place close and the file appearing via rename/creation.
    const int wd = inotify_add_watch(fd, m_watchDir.c_str(), IN_CLOSE_WRITE | IN_CREATE | IN_MOVED_TO | IN_DONT_FOLLOW);
    if (wd < 0) {
        close(fd);
        m_watchDir.clear();
        return;
    }

    m_inotifyFd = fd;
    m_readableWaiter =
        g_pEventLoopManager->doOnReadable(Hyprutils::OS::CFileDescriptor(fd), [this] { onInotifyEvent(); });

    m_windowActiveListener = Event::bus()->m_events.window.active.listen(
        [this](PHLWINDOW window, Desktop::eFocusReason reason) { windowActivated(window, reason); });

    // Pick up whatever cosmic-settings already has configured, rather than
    // waiting for the next change.
    reconcile();
}

CCosmicInputSettingsAdapter::~CCosmicInputSettingsAdapter() {
    if (m_readableWaiter)
        g_pEventLoopManager->removeReadableWaiter(m_readableWaiter);
}

void CCosmicInputSettingsAdapter::onInotifyEvent() {
    if (m_inotifyFd < 0)
        return;

    // We only watch one directory for two known keys, so there is no need to
    // parse individual inotify_event records: just drain the (non-blocking)
    // fd and re-reconcile against whatever is on disk now.
    char buffer[4096];
    while (read(m_inotifyFd, buffer, sizeof(buffer)) > 0)
        ;

    reconcile();
}

void CCosmicInputSettingsAdapter::reconcile() {
    if (m_watchDir.empty())
        return;

    const auto focusFollowsCursor = readBoolFile(m_watchDir + "/focus_follows_cursor");
    if (focusFollowsCursor.has_value() && focusFollowsCursor != m_focusFollowsCursor) {
        m_focusFollowsCursor = focusFollowsCursor;
        HyprlandAPI::invokeHyprctlCommand("keyword", std::format("input:follow_mouse {}", *m_focusFollowsCursor ? 1 : 0));
    }

    const auto cursorFollowsFocus = readBoolFile(m_watchDir + "/cursor_follows_focus");
    if (cursorFollowsFocus.has_value())
        m_cursorFollowsFocus = cursorFollowsFocus;
}

void CCosmicInputSettingsAdapter::windowActivated(PHLWINDOW window, Desktop::eFocusReason reason) {
    if (!m_cursorFollowsFocus || !*m_cursorFollowsFocus)
        return;

    // Skip reasons where the pointer is already at (or caused) the new
    // focus, and reasons that are not a deliberate focus change.
    switch (reason) {
        case Desktop::FOCUS_REASON_UNKNOWN:
        case Desktop::FOCUS_REASON_FFM:
        case Desktop::FOCUS_REASON_CLICK:
        case Desktop::FOCUS_REASON_UNMAP_WINDOW_TILING:
        case Desktop::FOCUS_REASON_UNMAP_WINDOW_FLOATING:
        case Desktop::FOCUS_REASON_UNMAP_GROUPED_WINDOW:
        case Desktop::FOCUS_REASON_GHOSTS: return;
        default: break;
    }

    if (!Desktop::View::validMapped(window) || !window->m_workspace || !window->m_workspace->isVisible())
        return;

    const auto box = window->geometricBox(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    if (box.containsPoint(Pointer::mgr()->position()))
        return;

    Pointer::mgr()->warpTo(window->middle());
}

} // namespace Hyprmic
