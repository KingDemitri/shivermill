// Linux only. Xvfb drops atoms when its last client disconnects, and JUCE looks some of them up with getIfExists
// when a window is created. This opens a connection first, creates them, and keeps the connection open until exit.
#include <X11/Xlib.h>

extern "C" void smKeepX11Atoms()
{
    static Display* d = XOpenDisplay (nullptr);
    if (d == nullptr) return;
    const char* names[] = { "KWM_WIN_DECORATION", "UTF8_STRING", "WM_CHANGE_STATE", "WM_DELETE_WINDOW", "WM_PROTOCOLS", "WM_STATE", "WM_TAKE_FOCUS",
        "XdndActionAsk", "XdndActionCopy", "XdndActionDescription", "XdndActionLink", "XdndActionList", "XdndActionMove", "XdndActionPrivate",
        "XdndAware", "XdndDrop", "XdndEnter", "XdndFinished", "XdndLeave", "XdndPosition", "XdndSelection", "XdndStatus", "XdndTypeList",
        "_KDE_NET_WM_WINDOW_TYPE_OVERRIDE", "_MOTIF_WM_HINTS", "_NET_ACTIVE_WINDOW", "_NET_FRAME_EXTENTS", "_NET_WM_ACTION_CLOSE",
        "_NET_WM_ACTION_FULLSCREEN", "_NET_WM_ACTION_MINIMIZE", "_NET_WM_ACTION_RESIZE", "_NET_WM_ALLOWED_ACTIONS", "_NET_WM_CM_S0",
        "_NET_WM_ICON", "_NET_WM_MOVERESIZE", "_NET_WM_PID", "_NET_WM_PING", "_NET_WM_STATE", "_NET_WM_STATE_ABOVE", "_NET_WM_STATE_FULLSCREEN",
        "_NET_WM_STATE_HIDDEN", "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_STATE_MAXIMIZED_VERT", "_NET_WM_STATE_SKIP_TASKBAR", "_NET_WM_USER_TIME",
        "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_COMBO", "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WORKAREA", "_WIN_HINTS", "_XEMBED", "_XEMBED_INFO" };
    for (auto* n : names) XInternAtom (d, n, False);
    XSync (d, False);
}
