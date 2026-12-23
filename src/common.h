#include "stddef.h"
#include "stdio.h"
#include "stdlib.h"
#include "xcb/xcb.h"
#include "xcb/xcb_keysyms.h"
#include "xcb/xcb_ewmh.h"
#include "X11/keysym.h"
#include "unistd.h"
#include "stdbool.h"
#include "string.h"
#include "signal.h"
#include "math.h"

static const unsigned int maxWindows = 64;
static const unsigned int maxWorkspaces = 10;
static const unsigned int maxKeybinds = 64;
static const unsigned int maxProcessSize = 64;

typedef struct {
    size_t size;
    unsigned int focusedColor;
    unsigned int unfocusedColor;
} Border;

typedef struct {
    size_t inner;
    size_t outer;
} Gaps;

typedef enum {
    modkeySuper = XCB_MOD_MASK_4,
    modkeyAlt = XCB_MOD_MASK_1,
} Modkey;

typedef struct {
    Modkey mod;
    xcb_keysym_t keys[64];
    char process[128][64];
} Keybinds;

typedef struct {
    char classes[64][32];
    char instances[64][32];

    unsigned int workspaces[32];
    bool fullscreen[32];

    size_t numberOfWindowRules;
} WindowRules;

typedef struct {
    xcb_window_t mappedWindows[10][64];
    size_t focusedWindowIndexes[10];
    size_t masterWindowIndexes[10];
    size_t numberOfMappedWindows[10];
    size_t numberOfMasterWindows[10];
    bool isFullscreen[10];
} Workspaces;

typedef struct {
    xcb_intern_atom_reply_t* netWmWindowType;
    xcb_intern_atom_reply_t* netWmWindowTypeDock;
    xcb_intern_atom_reply_t* netWmStrutPartial;
} Atoms;

typedef struct {
    xcb_ewmh_connection_t connection;
} Ewmh;

typedef struct {
    const char* names;
    const char** autostart;
} Desktop;

typedef struct {
    unsigned int top;
    unsigned int bottom;
    unsigned int left;
    unsigned int right;
    bool isOnTop;
} Strut;

typedef struct {
    Border border;
    Gaps gaps;
    Keybinds keybinds;
    WindowRules windowRules;
    Desktop desktop;
} Configuration;

typedef enum {
    actionKillWindow,
    actionPreviousWindow,
    actionToggleMainWindows,
    actionNextWindow,
    actionSwapMainWindow,
    actionToggleOverview,
    actionIncreaseMainWindows,
    actionDecreaseMainWindows,
    actionToggleFullscreen,
    actionSwitchToWorkspace0,
    actionSwitchToWorkspace1,
    actionSwitchToWorkspace2,
    actionSwitchToWorkspace3,
    actionSwitchToWorkspace4, 
    actionSwitchToWorkspace5, 
    actionSwitchToWorkspace6,
    actionSwitchToWorkspace7,
    actionSwitchToWorkspace8,
    actionSwitchToWorkspace9,
    actionExit,
    actionExtra1,
    actionExtra2,
    actionExtra3,
    actionExtra4,
    actionExtra5,
    actionExtra6,
    actionExtra7,
    actionExtra8,
    actionExtra9,
    actionExtra10,
    actionSize,
} Action;

typedef struct {
    Workspaces workspaces;
    Ewmh ewmh;
    xcb_connection_t* connection;
    xcb_setup_t* setup;
    xcb_screen_iterator_t screenIterator;
    xcb_screen_t* screen;
    xcb_key_symbols_t* keySymbols;
    xcb_window_t rootWindow;
    xcb_generic_event_t* event;
    Strut strut;
    Atoms atoms;
    int screenNumber;
    unsigned int currentWorkspace;
    unsigned int screenWidth;
    unsigned int screenHeight;
    bool isOverviewOn;
    bool running;
    Configuration configuration;
} Globals;

static Globals global;

void addKeybind(Configuration* configuration, Action action, xcb_keysym_t key, const char* process) {
    configuration->keybinds.keys[action] = key;

    if (process != NULL)
        strncpy(configuration->keybinds.process[action], process, maxProcessSize);
}

void addWindowRule(Configuration* configuration, char* class, char* instance, unsigned int workspace, bool isFullscreen) {
    strncpy(configuration->windowRules.classes[configuration->windowRules.numberOfWindowRules], class, 32);
    strncpy(configuration->windowRules.instances[configuration->windowRules.numberOfWindowRules], instance, 32);

    configuration->windowRules.workspaces[configuration->windowRules.numberOfWindowRules] = workspace - 1;
    configuration->windowRules.fullscreen[configuration->windowRules.numberOfWindowRules] = isFullscreen;

    configuration->windowRules.numberOfWindowRules++;
}
