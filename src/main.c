#include "configuration.h"

static inline xcb_window_t getMappedWindow(int workspace, int index) {
    return global.workspaces.mappedWindows[workspace][index];
}

static inline xcb_window_t* getMappedWindowArray(int workspace) {
    return global.workspaces.mappedWindows[workspace];
}

static inline size_t* getFocusedWindowIndex(int workspace) {
    return &global.workspaces.focusedWindowIndexes[workspace];
}

static inline size_t* getNumberOfMappedWindows(int workspace) {
    return &global.workspaces.numberOfMappedWindows[workspace];
}

static inline bool getIsFullscreen(int workspace) {
    return global.workspaces.isFullscreen[workspace];
}


static inline void spawn(char* args) {
    if (fork() == 0)
        execvp("/bin/sh", (char*[]){"sh", "-c", args, NULL});
}


static inline void setWindowBorderColor(xcb_window_t window, unsigned int* color) {
    xcb_change_window_attributes(
        global.connection,
        window,
        XCB_CW_BORDER_PIXEL,
        color
    );
}

void getUsableScreenSpace() {
    global.screenWidth = global.screen->width_in_pixels;
    global.screenHeight = global.screen->height_in_pixels - global.strut.top;
}

void addWindow(xcb_window_t window, xcb_window_t* windowArray, size_t* numberOfWindows) {
    windowArray[(*numberOfWindows)++] = window;
}

void removeWindow(xcb_window_t window, xcb_window_t* windowArray, size_t* numberOfWindows) {
    for (size_t i = 0; i < *numberOfWindows; i++) {
        if (windowArray[i] == window) {
            for (size_t j = i; j < *numberOfWindows - 1; j++) {
                windowArray[j] = windowArray[j + 1];
            }

            (*numberOfWindows)--;
            return;
        }
    }
}

void focusWindow(size_t index) {
    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);

    xcb_window_t window = getMappedWindow(global.currentWorkspace, index);
    unsigned int stackMode = XCB_STACK_MODE_ABOVE;

    if (index >= global.workspaces.numberOfMasterWindows[global.currentWorkspace])
        global.workspaces.masterWindowIndexes[global.currentWorkspace] = index;
    
    *focusedWindowIndex = index;
    
    xcb_set_input_focus(global.connection, XCB_INPUT_FOCUS_POINTER_ROOT, window, XCB_CURRENT_TIME);
    setWindowBorderColor(window, &global.configuration.border.focusedColor);
    xcb_configure_window(global.connection, window, XCB_CONFIG_WINDOW_STACK_MODE, &stackMode);

    xcb_flush(global.connection);
}

void focusNextWindow() {
    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);

    setWindowBorderColor(mappedWindows[*focusedWindowIndex], &global.configuration.border.unfocusedColor);

    if (*focusedWindowIndex >= *numberOfMappedWindows - 1) {
        focusWindow(0);
    }
    else {
        focusWindow(++(*focusedWindowIndex));
    }

    xcb_flush(global.connection);
}

void focusPreviousWindow() {
    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);

    setWindowBorderColor(mappedWindows[*focusedWindowIndex], &global.configuration.border.unfocusedColor);

    if (*focusedWindowIndex <= 0) {
        *focusedWindowIndex = *numberOfMappedWindows;
    }
    
    
    focusWindow(--(*focusedWindowIndex));

    xcb_flush(global.connection);
}

void focusClickedWindow() {
    xcb_window_t window = ((xcb_button_press_event_t*)global.event)->child;
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(global.currentWorkspace);
    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);

    setWindowBorderColor(mappedWindows[*focusedWindowIndex], &global.configuration.border.unfocusedColor);

    for (size_t i = 0; i < *numberOfMappedWindows; i++) {
        if (mappedWindows[i] == window) {
            focusWindow(i);
            break;
        }
    }

    xcb_flush(global.connection);
}

void killWindow(xcb_window_t window) {
    xcb_kill_client(global.connection, window);
    xcb_flush(global.connection);
}

void setWindowPositionAndSize(
                     xcb_window_t window,
                     unsigned int x,
                     unsigned int y,
                     unsigned int width,
                     unsigned int height) {

    int mask = XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y |
               XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT |
        XCB_CONFIG_WINDOW_BORDER_WIDTH;
	
    size_t borderSize = (!global.workspaces.isFullscreen[global.currentWorkspace]) ?
	   global.configuration.border.size : 0;

    unsigned int values[] = {x, y, width, height, borderSize};

    xcb_configure_window(global.connection, window, mask, values);
}

void placeWindow(
                 xcb_window_t window,
                 unsigned int x,
                 unsigned int y,
                 unsigned int width,
                 unsigned int height) {

    unsigned int innerGaps = global.configuration.gaps.inner;
    unsigned int outerGaps = global.configuration.gaps.outer;
    unsigned int borderSize = global.configuration.border.size;
    
    setWindowPositionAndSize(window,
        outerGaps + x + (innerGaps / 2),
        (outerGaps + y + (innerGaps / 2)) + global.strut.top,
        width - innerGaps - 2 * borderSize,
        height - innerGaps - 2 * borderSize
    );

    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);
    if (mappedWindows[*focusedWindowIndex] != window) setWindowBorderColor(window, &global.configuration.border.unfocusedColor);
}

void stackSlaveWindows(unsigned int workspace, unsigned int height) {
    xcb_window_t* mappedWindows = getMappedWindowArray(workspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(workspace);
    size_t numberOfMasterWindows = (global.workspaces.numberOfMasterWindows[workspace] > 0) ? 
                                    global.workspaces.numberOfMasterWindows[workspace] : 1;

    const unsigned int outerGaps = global.configuration.gaps.outer;
    const unsigned int screenWidth = global.screenWidth - 2 * outerGaps;

    const unsigned int each = (global.workspaces.numberOfMasterWindows[workspace] >= *numberOfMappedWindows) 
                              ? screenWidth / *numberOfMappedWindows : screenWidth / numberOfMasterWindows;
    
    size_t loopCount = numberOfMasterWindows < *numberOfMappedWindows
                   ? numberOfMasterWindows
                   : *numberOfMappedWindows;

    for (size_t i = 0; i < loopCount; i++) {
        placeWindow(mappedWindows[i], i * each, height, each, height);
    }
}


void arrangeMonocleLayout(unsigned int workspace) {
    xcb_window_t* mappedWindows = getMappedWindowArray(workspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(workspace);
    size_t numberOfMasterWindows = global.workspaces.numberOfMasterWindows[workspace];
    //size_t* focusedWindowIndex = getFocusedWindowIndex(workspace);
    
    if (*numberOfMappedWindows == 0) return;

    const unsigned int outerGaps = global.configuration.gaps.outer;
    const unsigned int screenWidth = global.screenWidth - 2 * outerGaps;
    const unsigned int screenHeight = global.screenHeight - 2 * outerGaps;
    const unsigned int midHeight = screenHeight / 2;

    
    if (numberOfMasterWindows == 0 || (*numberOfMappedWindows == 1 && numberOfMasterWindows == 0)) {
        for (size_t i = 0; i < *numberOfMappedWindows; i++) {
            placeWindow(mappedWindows[i], 0, 0, screenWidth, screenHeight);
        }
        return;
    }

    stackSlaveWindows(workspace, midHeight);
    for (size_t i = numberOfMasterWindows; i < *numberOfMappedWindows; i++) {
            placeWindow(mappedWindows[i], 0, 0, screenWidth, midHeight);
 
    }
}


void tile(unsigned int workspace) {
    if (getIsFullscreen(workspace)) return;
    
    arrangeMonocleLayout(workspace);

    xcb_flush(global.connection);
}

void makeWindowRule(const char* class, const char* instance, unsigned int workspace, bool isFullscreen) {
    memcpy(global.configuration.windowRules.classes[global.configuration.windowRules.numberOfWindowRules], class, strlen(class));
    memcpy(global.configuration.windowRules.instances[global.configuration.windowRules.numberOfWindowRules], instance, strlen(instance));

    global.configuration.windowRules.workspaces[global.configuration.windowRules.numberOfWindowRules] = workspace;
    global.configuration.windowRules.fullscreen[global.configuration.windowRules.numberOfWindowRules] = isFullscreen;

    global.configuration.windowRules.numberOfWindowRules++;
}

bool isWindowRule(xcb_window_t window, size_t windowRuleIndex) {
    xcb_get_property_cookie_t propertyCookie = xcb_get_property(global.connection, 0, window, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 0, 64);
    xcb_get_property_reply_t* propertyReply = xcb_get_property_reply(global.connection, propertyCookie, NULL);
    
    if (propertyReply == NULL) return false;


    if (propertyReply && xcb_get_property_value_length(propertyReply) <= 0) {
        free(propertyReply);
        return false;
    }

    char* data = (char*)xcb_get_property_value(propertyReply);
    size_t size = xcb_get_property_value_length(propertyReply);

    char* instance = data;
    char* class = NULL;

    for (size_t i = 0; i < size - 1; i++) {
        if (data[i] == '\0') {
            class = &data[i + 1];
            break;
        }
    }

    if ((class && strcmp(class, global.configuration.windowRules.classes[windowRuleIndex]) == 0) ||

        (instance && strcmp(instance, global.configuration.windowRules.instances[windowRuleIndex]) == 0)) {
        free(propertyReply);
        return true;
    }

    free(propertyReply);
    return false;
}
void switchWorkspace(unsigned int workspace) {
    size_t* numberOfMappedWindowsOfCurrentWorkspace = getNumberOfMappedWindows(global.currentWorkspace);
    size_t* numberOfMappedWindowsOfNewWorkspace = getNumberOfMappedWindows(workspace);

    for (size_t i = 0; i < *numberOfMappedWindowsOfCurrentWorkspace; i++) {
        xcb_window_t window = getMappedWindow(global.currentWorkspace, i);
        xcb_unmap_window(global.connection, window);
    }

    global.currentWorkspace = workspace;

    for (size_t i = 0; i < *numberOfMappedWindowsOfNewWorkspace; i++) {
        xcb_window_t window = getMappedWindow(workspace, i);
        xcb_map_window(global.connection, window);
    }

    tile(global.currentWorkspace);

    xcb_ewmh_set_current_desktop(&global.ewmh.connection, global.screenNumber, workspace);
    xcb_flush(global.connection);
}

void toggleMasterWindows(unsigned int workspace) {
    size_t focusedMappedWindowIndex = *getFocusedWindowIndex(workspace);
    size_t numberOfMasterWindows = global.workspaces.numberOfMasterWindows[workspace];
    size_t numberOfMappedWindows = *getNumberOfMappedWindows(workspace);

    xcb_window_t window = getMappedWindow(workspace, focusedMappedWindowIndex);
    setWindowBorderColor(window, &global.configuration.border.unfocusedColor);

    if (focusedMappedWindowIndex >= numberOfMasterWindows) {
        if (focusedMappedWindowIndex < numberOfMappedWindows)
            focusWindow(0);
    }
    else {
        focusWindow(numberOfMasterWindows);
    }
}


void swapMainWindow() {
    size_t* focusedWindowIndex = getFocusedWindowIndex(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);
    xcb_window_t* target = &mappedWindows[*focusedWindowIndex];

    setWindowBorderColor(mappedWindows[*focusedWindowIndex], &global.configuration.border.unfocusedColor);

    xcb_window_t temp = mappedWindows[global.workspaces.masterWindowIndexes[global.currentWorkspace]];
    mappedWindows[global.workspaces.masterWindowIndexes[global.currentWorkspace]] = *target;
    *target = temp;

    focusWindow(global.workspaces.masterWindowIndexes[global.currentWorkspace]);

    tile(global.currentWorkspace);
    xcb_flush(global.connection);
}

void toggleOverview() {
    size_t numberOfMappedWindows = *getNumberOfMappedWindows(global.currentWorkspace);
    global.isOverviewOn = !global.isOverviewOn;

    if (global.isOverviewOn) {
        global.workspaces.numberOfMasterWindows[global.currentWorkspace] = (numberOfMappedWindows >= 1) 
                                                                           ? numberOfMappedWindows - 1 : 0;
    }
    else {
        global.workspaces.numberOfMasterWindows[global.currentWorkspace] = 0;
    }

    tile(global.currentWorkspace);
}

void loadEwmhAtoms() {
    xcb_intern_atom_cookie_t* cookie = xcb_ewmh_init_atoms(global.connection, &global.ewmh.connection);

    if (!xcb_ewmh_init_atoms_replies(&global.ewmh.connection, cookie, NULL)) return;

    xcb_atom_t atoms[] = {
        global.ewmh.connection._NET_SUPPORTED,
        global.ewmh.connection._NET_NUMBER_OF_DESKTOPS,
        global.ewmh.connection._NET_DESKTOP_NAMES,
        global.ewmh.connection._NET_CLIENT_LIST,
        global.ewmh.connection._NET_WM_DESKTOP,
        global.ewmh.connection._NET_CURRENT_DESKTOP,
        global.ewmh.connection._NET_ACTIVE_WINDOW,
    };

    xcb_ewmh_set_supported(
            &global.ewmh.connection, 
            global.screenNumber,
            sizeof(atoms) / sizeof(xcb_atom_t),
            atoms
    );
}

void setWorkspaces() {
    xcb_ewmh_set_number_of_desktops(&global.ewmh.connection, global.screenNumber, maxWorkspaces);
    const char* names = global.configuration.desktop.names;

    xcb_ewmh_set_desktop_names(&global.ewmh.connection, global.screenNumber, sizeof(names) - 1, names);

    unsigned int currentWorkspace = 0;
    xcb_ewmh_set_current_desktop(&global.ewmh.connection, global.screenNumber, currentWorkspace);
}

void loadAtoms() {
    xcb_intern_atom_cookie_t typeCookie = xcb_intern_atom(global.connection, 0, strlen("_NET_WM_WINDOW_TYPE"), "_NET_WM_WINDOW_TYPE");
    xcb_intern_atom_cookie_t dockCookie = xcb_intern_atom(global.connection, 0, strlen("_NET_WM_WINDOW_TYPE_DOCK"), "_NET_WM_WINDOW_TYPE_DOCK");
    xcb_intern_atom_cookie_t strutPartialCookie = xcb_intern_atom(global.connection, 0, strlen("_NET_WM_STRUT_PARTIAL"), "_NET_WM_STRUT_PARTIAL");

    global.atoms.netWmWindowType = xcb_intern_atom_reply(global.connection, typeCookie, NULL);
    global.atoms.netWmWindowTypeDock = xcb_intern_atom_reply(global.connection, dockCookie, NULL);
    global.atoms.netWmStrutPartial = xcb_intern_atom_reply(global.connection, strutPartialCookie, NULL);
}

void freeAtoms() {
    free(global.atoms.netWmWindowType);
    free(global.atoms.netWmWindowTypeDock);
    free(global.atoms.netWmStrutPartial);
}

void setWorkspacesProperties() {
    xcb_ewmh_set_number_of_desktops(&global.ewmh.connection, global.screenNumber, maxWorkspaces);
    xcb_ewmh_set_current_desktop(&global.ewmh.connection, global.screenNumber, global.currentWorkspace);
}

void toggleFullscreen(unsigned int workspace, unsigned int window) {
    bool* isFullscreen = &global.workspaces.isFullscreen[workspace];
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(workspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(workspace);
    xcb_window_t targetWindow = getMappedWindow(workspace, window);

    if (!(*isFullscreen)) {
        *isFullscreen = true;

        for (size_t i = 0; i <*numberOfMappedWindows; i++) {
            if (mappedWindows[i] != targetWindow)
                xcb_unmap_window(global.connection, mappedWindows[i]);
        }

        setWindowPositionAndSize(targetWindow, 0, 0, global.screen->width_in_pixels, global.screen->height_in_pixels);
    }
    else {
        *isFullscreen = false;

        for (size_t i = 0; i < *numberOfMappedWindows; i++) {
            if (mappedWindows[i] != targetWindow)
                xcb_map_window(global.connection, mappedWindows[i]);
        }

        tile(workspace);
    }

    xcb_flush(global.connection);
}

void getProperty(xcb_get_property_reply_t** propertyReply, 
                 xcb_intern_atom_reply_t* atomReply, 
                 xcb_atom_t type, 
                 xcb_window_t window, 
                 int bytesAfter, 
                 int valueLength
    ) {
    xcb_atom_t atom = atomReply->atom;

    xcb_get_property_cookie_t propertyCookie = xcb_get_property(global.connection, 0, window, atom, type, bytesAfter, valueLength);
    *propertyReply = xcb_get_property_reply(global.connection, propertyCookie, NULL);
}   

void getAndSetStrut(xcb_get_property_reply_t** propertyReplyStrutPartial, xcb_window_t window) {
    getProperty(propertyReplyStrutPartial, global.atoms.netWmStrutPartial, XCB_ATOM_CARDINAL, window, 0, 12);
    if (*propertyReplyStrutPartial == NULL || xcb_get_property_value_length(*propertyReplyStrutPartial) <= 0) {
        free(*propertyReplyStrutPartial);
        return;
    }

    xcb_atom_t* strutPartialAtoms = (xcb_atom_t*)xcb_get_property_value(*propertyReplyStrutPartial);

    global.strut = (Strut) {
        .left = strutPartialAtoms[0],
        .right = strutPartialAtoms[1],
        .top = strutPartialAtoms[2],
        .bottom = strutPartialAtoms[3],
        .isOnTop = true
    };


    getUsableScreenSpace();
    tile(global.currentWorkspace);
    free(*propertyReplyStrutPartial);
}

bool isDockWindow(xcb_window_t window) {
    xcb_intern_atom_reply_t* netWmWindowType = global.atoms.netWmWindowType;
    xcb_intern_atom_reply_t* netWmWindowTypeDock = global.atoms.netWmWindowTypeDock;
    xcb_intern_atom_reply_t* netWmStrutPartial = global.atoms.netWmStrutPartial;


    if (netWmWindowType == NULL || netWmWindowTypeDock == NULL || netWmStrutPartial == NULL) {
        return false;
    }

    xcb_get_property_reply_t* propertyReplyType;
    getProperty(&propertyReplyType, netWmWindowType, XCB_ATOM_ATOM, window, 0, 16);

    if (propertyReplyType == NULL || xcb_get_property_value_length(propertyReplyType) <= 0) {
        free(propertyReplyType);
        return false;
    }

    xcb_atom_t* atoms = (xcb_atom_t*)xcb_get_property_value(propertyReplyType);
    size_t atomCount = xcb_get_property_value_length(propertyReplyType) / sizeof(xcb_atom_t);

    bool found = false;
    xcb_atom_t dockAtom = netWmWindowTypeDock->atom;

    for (size_t i = 0; i < atomCount; i++) {
        if (atoms[i] == dockAtom) {
            found = true;
            break;
        }
    }

    free(propertyReplyType);

    return found;
}

void handleMapRequestEvent() {
    int currentWorkspace = global.currentWorkspace;

    xcb_window_t window = ((xcb_map_request_event_t*)global.event)->window;

    if (isDockWindow(window)) {
        xcb_get_property_reply_t* propertyReplyStrutPartial;
        getAndSetStrut(&propertyReplyStrutPartial, window);

        xcb_map_window(global.connection, window);
        xcb_flush(global.connection);

        return;
    }

    xcb_ewmh_set_wm_desktop(&global.ewmh.connection, window, global.currentWorkspace);
    
    bool hasWindowRule = false;
    size_t windowRuleIndex = 0;
    

    for (size_t i = 0; i < global.configuration.windowRules.numberOfWindowRules; i++) {
        if (isWindowRule(window, i)) {
            fflush(stdout);

            hasWindowRule = true;
            windowRuleIndex = i;
       }
    }

    if (hasWindowRule) {
        unsigned int workspace = global.configuration.windowRules.workspaces[windowRuleIndex];
        switchWorkspace(workspace);

        currentWorkspace = global.currentWorkspace;
    }

    size_t* focusedWindowIndex = getFocusedWindowIndex(currentWorkspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(currentWorkspace);

    if (*numberOfMappedWindows >= maxWindows)
        return;

    if (hasWindowRule && global.configuration.windowRules.fullscreen[windowRuleIndex]) 
        toggleFullscreen(currentWorkspace, *focusedWindowIndex);
    
    addWindow(window, mappedWindows, numberOfMappedWindows);

    (*focusedWindowIndex) = *numberOfMappedWindows - 1;
    if (*focusedWindowIndex >= *numberOfMappedWindows - 1)
        *focusedWindowIndex = *numberOfMappedWindows - 1;

    xcb_map_window(global.connection, window);

    focusWindow(*focusedWindowIndex);

    if (hasWindowRule && global.configuration.windowRules.fullscreen[windowRuleIndex]) 
        toggleFullscreen(currentWorkspace, *focusedWindowIndex);
    
    tile(currentWorkspace);

    xcb_flush(global.connection);
}

int getWindowWorkspace(xcb_window_t window) {
    for (size_t i = 0; i < maxWorkspaces; i++) {
        xcb_window_t* mappedWindows = getMappedWindowArray(i);
        for (size_t j = 0; j < *getNumberOfMappedWindows(i); j++) {
            if (window == mappedWindows[j]) 
                return i;

        }
    }

    return -1;
}

void handleDestroyNotifyEvent() {
    xcb_window_t window = ((xcb_destroy_notify_event_t*)global.event)->window;
    int workspace = getWindowWorkspace(window);

    if (workspace == -1) 
        return;

    size_t* focusedWindowIndex = getFocusedWindowIndex(workspace);
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(workspace);
    xcb_window_t* windows = getMappedWindowArray(workspace);

    removeWindow(window, windows, numberOfMappedWindows);

    if (global.workspaces.numberOfMasterWindows[workspace] >= *numberOfMappedWindows)
       if (global.workspaces.numberOfMasterWindows[workspace] != 0)
            global.workspaces.numberOfMasterWindows[workspace]--;

    if (*numberOfMappedWindows == 0) {
        *focusedWindowIndex = 0;
        xcb_set_input_focus(
            global.connection,
            XCB_INPUT_FOCUS_POINTER_ROOT,
            global.rootWindow,
            XCB_CURRENT_TIME
        );

        tile(global.currentWorkspace);
        xcb_flush(global.connection);
        return;
    }

    if (*focusedWindowIndex >= *numberOfMappedWindows) {
        *focusedWindowIndex = *numberOfMappedWindows - 1;
    }

    focusWindow(*focusedWindowIndex);
    tile(workspace);

    xcb_ewmh_set_client_list(&global.ewmh.connection, global.screenNumber, *numberOfMappedWindows, windows);
    xcb_flush(global.connection);
}

void handleConfigureRequestEvent() {
    xcb_configure_request_event_t* event = (xcb_configure_request_event_t*)global.event;
    xcb_window_t window = event->window;
    size_t* numberOfMappedWindows = getNumberOfMappedWindows(global.currentWorkspace);
    xcb_window_t* mappedWindows = getMappedWindowArray(global.currentWorkspace);

    for (size_t i = 0; i < *numberOfMappedWindows; i++) {
        if (mappedWindows[i] == window) {
            tile(global.currentWorkspace);
            return;
        }
    }

    if (isDockWindow(window)) {
        getUsableScreenSpace();
        tile(global.currentWorkspace);
    }

    unsigned int values[] = {event->x, event->y, event->width, event->height, event->border_width, event->sibling, event->stack_mode};
    unsigned int mask =
        XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y |
        XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT |
        XCB_CONFIG_WINDOW_BORDER_WIDTH | XCB_CONFIG_WINDOW_SIBLING | XCB_CONFIG_WINDOW_STACK_MODE;
    
    unsigned int stackModeAbove = XCB_STACK_MODE_ABOVE;

    xcb_configure_window(global.connection, event->window, XCB_CONFIG_WINDOW_STACK_MODE, &stackModeAbove);
    xcb_configure_window(global.connection, event->window, mask, values);
    xcb_flush(global.connection);
}

void mapStartupWindows() {
    xcb_query_tree_cookie_t queryTreeCookie = xcb_query_tree(global.connection, global.rootWindow);
    xcb_query_tree_reply_t* queryTreeReply = xcb_query_tree_reply(global.connection, queryTreeCookie, NULL);

    if (queryTreeReply == NULL)
        return;

    xcb_window_t* windows = xcb_query_tree_children(queryTreeReply);
    size_t numberOfWindows = xcb_query_tree_children_length(queryTreeReply);
    xcb_get_property_reply_t* propertyReplyStrutPartial;

    for (size_t i = 0; i < numberOfWindows; i++) {
        if (!isDockWindow(windows[i]))
            xcb_map_window(global.connection, windows[i]);
        else
            getAndSetStrut(&propertyReplyStrutPartial, windows[i]);
    }

    free(queryTreeReply);
}

void grabButtons() {
    xcb_grab_button(global.connection, 0, global.rootWindow, XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC, global.rootWindow, XCB_NONE, 1, XCB_MOD_MASK_1);
    xcb_grab_button(global.connection, 0, global.rootWindow, XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC, global.rootWindow, XCB_NONE, 3, XCB_MOD_MASK_1);
    xcb_grab_button(global.connection, 0, global.rootWindow, XCB_EVENT_MASK_BUTTON_PRESS, XCB_GRAB_MODE_SYNC, XCB_GRAB_MODE_ASYNC, global.rootWindow, XCB_NONE, 1, XCB_NONE);
}

void loadKeysAndButtons() {
    for (int i = 0; i < actionSize; i++) {
        xcb_keycode_t* keycode = xcb_key_symbols_get_keycode(global.keySymbols, global.configuration.keybinds.keys[i]);

        xcb_grab_key(
            global.connection,
            1,
            global.rootWindow,
            global.configuration.keybinds.mod,
            keycode[0],
            XCB_GRAB_MODE_ASYNC,
            XCB_GRAB_MODE_ASYNC
        );

        free(keycode);
    }

    grabButtons();
}

void loadGlobals() {
    global.screenNumber = 0;
    global.connection = xcb_connect(NULL, &global.screenNumber);

    if (xcb_connection_has_error(global.connection)) {
        exit(1);
    }

    global.setup = (xcb_setup_t*)xcb_get_setup(global.connection);
    global.screenIterator = xcb_setup_roots_iterator(global.setup);

    for (int i = 0; i < global.screenNumber; i++) {
        xcb_screen_next(&global.screenIterator);
    }

    global.screen = global.screenIterator.data;
    global.rootWindow = global.screen->root;

    int mask = XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT;

    xcb_void_cookie_t cookie = xcb_change_window_attributes_checked(
        global.connection,
        global.rootWindow,
        XCB_CW_EVENT_MASK,
        &mask
    );


    xcb_generic_error_t* error = xcb_request_check(global.connection, cookie);
    if (error != NULL) {
        free(error);
        xcb_disconnect(global.connection);
        exit(1);
    }

    for (size_t i = 0; i < maxWorkspaces; i++) {
        global.workspaces.numberOfMasterWindows[i] = 0;
    }

    global.keySymbols = xcb_key_symbols_alloc(global.connection);
    global.running = true;
    global.isOverviewOn = false;
	
    loadKeysAndButtons();
    loadEwmhAtoms();
    setWorkspaces();
    loadAtoms();
    setWorkspacesProperties();
    mapStartupWindows();;
    getUsableScreenSpace();
    tile(global.currentWorkspace);

    xcb_change_property(
        global.connection,
        XCB_PROP_MODE_REPLACE,
        global.rootWindow,
        XCB_ATOM_WM_NAME,
        XCB_ATOM_STRING,
        8,
        strlen("DoomWM"),
        "DoomWM"
    );

    const char** processes = global.configuration.desktop.autostart;

    for (int i = 0; processes[i] != NULL; i++) {
        spawn((char*)processes[i]);
    }

    xcb_flush(global.connection);

    signal(SIGCHLD, SIG_IGN);
}

void handleResponse(int response) {
    xcb_generic_error_t* error;
    xcb_key_press_event_t* keyPressEvent;

    //TRIGGER WARNING: YANDERE DEV ASS CODE!1!1!1!1!
        
    switch (response) {
    case 0:
        error = (xcb_generic_error_t*)global.event;
        printf("error: %d\n", error->error_code);
        fflush(stdout);
    break;
    case XCB_KEY_PRESS:
        keyPressEvent = (xcb_key_press_event_t*)global.event;
        xcb_keysym_t keysym = xcb_key_symbols_get_keysym(global.keySymbols, keyPressEvent->detail, 0);
        unsigned int mods = keyPressEvent->state & ~XCB_MOD_MASK_LOCK;

        unsigned int configMod = global.configuration.keybinds.mod;
        xcb_keysym_t* configKeys = global.configuration.keybinds.keys;


        
        if ((mods & configMod) && keysym == configKeys[actionKillWindow]) {
	        if (global.workspaces.isFullscreen[global.currentWorkspace])
		break;

            size_t* focusedWindowIndex = getFocusedWindowIndex((int)global.currentWorkspace);
            const size_t* numberOfMappedWindows = getNumberOfMappedWindows((int)global.currentWorkspace);

            if (*numberOfMappedWindows == 0)
                break;
            if (*focusedWindowIndex >= *numberOfMappedWindows)
                *focusedWindowIndex = *numberOfMappedWindows - 1;

            killWindow(getMappedWindow((int)global.currentWorkspace, (int)*focusedWindowIndex));
        }
        else if ((mods & configMod) && keysym == configKeys[actionPreviousWindow]) {
            focusPreviousWindow();
        }
        else if ((mods & configMod) && keysym == configKeys[actionNextWindow]) {
            focusNextWindow();
        }
        else if ((mods & configMod) && keysym == configKeys[actionToggleMainWindows]) {
            toggleMasterWindows(global.currentWorkspace);      
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwapMainWindow]) {
            swapMainWindow();
        }
        else if ((mods & configMod) && keysym == configKeys[actionIncreaseMainWindows]) {
            size_t numberOfMappedWindows = *getNumberOfMappedWindows(global.currentWorkspace);
            if (global.workspaces.numberOfMasterWindows[global.currentWorkspace] >= numberOfMappedWindows - 1) break;

            global.workspaces.numberOfMasterWindows[global.currentWorkspace]++;
            tile(global.currentWorkspace);
        }
        else if ((mods & configMod) && keysym == configKeys[actionDecreaseMainWindows]) {
            if (global.workspaces.numberOfMasterWindows[global.currentWorkspace] <= 0) break;

            global.workspaces.numberOfMasterWindows[global.currentWorkspace]--;
            tile(global.currentWorkspace);
        }
        else if ((mods & configMod) && keysym == configKeys[actionToggleFullscreen]) {
            size_t* focusedWindowIndex = getFocusedWindowIndex((int)global.currentWorkspace);

            toggleFullscreen(global.currentWorkspace, *focusedWindowIndex);
        }
        else if ((mods & configMod) && keysym == configKeys[actionToggleOverview]) {
            toggleOverview();
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace1]) {
            switchWorkspace(1);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace2]) {
            switchWorkspace(2);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace3]) {
            switchWorkspace(3);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace4]) {
            switchWorkspace(4);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace5]) {
            switchWorkspace(5);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace6]) {
            switchWorkspace(6);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace7]) {
            switchWorkspace(7);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace8]) {
            switchWorkspace(8);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace9]) {
            switchWorkspace(9);
        }
        else if ((mods & configMod) && keysym == configKeys[actionSwitchToWorkspace0]) {
            switchWorkspace(0);
        }
        else if ((mods & configMod) && keysym == configKeys[actionExit]) {
            global.running = false;
        }
        else if ((mods & configMod)) {
            for (size_t i = actionExtra1; i < actionSize; i++) {
                if ((mods & configMod) && keysym == configKeys[i] 
                    && global.configuration.keybinds.process[i] != NULL)
                    spawn(global.configuration.keybinds.process[i]);
            } 
        }
    break;


    case XCB_BUTTON_PRESS:
	xcb_allow_events(global.connection, XCB_ALLOW_REPLAY_POINTER, XCB_CURRENT_TIME);
        focusClickedWindow();
    break;

    case XCB_MAP_REQUEST:
        handleMapRequestEvent();
    break;

    case XCB_UNMAP_NOTIFY:
    break;

    case XCB_DESTROY_NOTIFY:
        handleDestroyNotifyEvent();
    break;

    case XCB_CONFIGURE_REQUEST:
        handleConfigureRequestEvent();
    break;

    }

    fflush(stdout);
}

void mainLoop() {
    while ((global.event = xcb_wait_for_event(global.connection)) != NULL) {
        int response = global.event->response_type & ~0x80;
        handleResponse(response);

        free(global.event);

        if (global.running == false) break;
    }
}

void freeGlobals() {
    xcb_disconnect(global.connection);
    xcb_key_symbols_free(global.keySymbols);

    freeAtoms();
}

int main() {
    configure(&global.configuration);
    loadGlobals();

    mainLoop();

    freeGlobals();
    return 0;
}
