#include "common.h"

static inline void configure(Configuration* configuration) {
    configuration->gaps = (Gaps) {
        .inner = 1,
        .outer = 1
    };

    configuration->border = (Border) {
        .unfocusedColor = 0x222222,
        .focusedColor = 0xfa0000,
        .size = 0
    };

    static const char* autostart[] = {
        "xset r rate 200 35 &"
        "setxkbmap latam &",
        "picom -b &",
        NULL
    };

    configuration->desktop = (Desktop) {
        .names = "1\0 2\0 3\0 4\0 5\0 6\0 7\0 8\0 9\0",
        .autostart = autostart,
    };
   
    configuration->keybinds.mod = modkeySuper;
    addKeybind(configuration, actionKillWindow, XK_q, NULL);
    addKeybind(configuration, actionPreviousWindow, XK_j, NULL);
    addKeybind(configuration, actionNextWindow, XK_k, NULL);
    addKeybind(configuration, actionSwapMainWindow, XK_s, NULL);
    addKeybind(configuration, actionIncreaseMainWindows, XK_p, NULL);
    addKeybind(configuration, actionDecreaseMainWindows, XK_m, NULL);
    addKeybind(configuration, actionToggleMainWindows, XK_a, NULL);
    addKeybind(configuration, actionToggleFullscreen, XK_f, NULL);
    addKeybind(configuration, actionToggleOverview, XK_o, NULL);
    addKeybind(configuration, actionSwitchToWorkspace0, XK_1, NULL);
    addKeybind(configuration, actionSwitchToWorkspace1, XK_2, NULL);
    addKeybind(configuration, actionSwitchToWorkspace2, XK_3, NULL);
    addKeybind(configuration, actionSwitchToWorkspace3, XK_4, NULL);
    addKeybind(configuration, actionSwitchToWorkspace4, XK_5, NULL);
    addKeybind(configuration, actionSwitchToWorkspace5, XK_6, NULL);
    addKeybind(configuration, actionSwitchToWorkspace6, XK_7, NULL);
    addKeybind(configuration, actionSwitchToWorkspace7, XK_8, NULL);
    addKeybind(configuration, actionSwitchToWorkspace8, XK_9, NULL);
    addKeybind(configuration, actionSwitchToWorkspace9, XK_0, NULL);
    addKeybind(configuration, actionExit, XK_e, NULL);
    
    addKeybind(configuration, actionExtra1, XK_Return, "xterm");
    addKeybind(configuration, actionExtra2, XK_space, "dmenu_run");
    addKeybind(configuration, actionExtra3, XK_w, "firefox");

    addWindowRule(configuration, "firefox", "Navigator", 2, false);
}
