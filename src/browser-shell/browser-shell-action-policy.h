#ifndef BB10_BROWSER_SHELL_ACTION_POLICY_H
#define BB10_BROWSER_SHELL_ACTION_POLICY_H

/* Used for both control state and action dispatch. Capabilities describe
 * backend support; visibility describes whether a page is being shown. */
enum BB10ShellCapability {
    BB10_SHELL_NAVIGATE=1u<<0, BB10_SHELL_BACK=1u<<1,
    BB10_SHELL_FORWARD=1u<<2, BB10_SHELL_RELOAD=1u<<3,
    BB10_SHELL_DESKTOP_MODE=1u<<4, BB10_SHELL_HOME=1u<<5,
    BB10_SHELL_BOOKMARKS=1u<<6, BB10_SHELL_HISTORY=1u<<7,
    BB10_SHELL_PRIVATE_BROWSE=1u<<8, BB10_SHELL_NEW_TAB=1u<<9,
    BB10_SHELL_SETTINGS=1u<<10, BB10_SHELL_DOWNLOADS=1u<<11,
    BB10_SHELL_SELECT_ITEMS=1u<<12, BB10_SHELL_SEARCH=1u<<13
};

/* An action is one known single capability, not an arbitrary mask. Call at
 * the moment of dispatch as well as while rendering an enabled control. */
static inline int bb10_shell_action_available(unsigned capabilities, int home_visible, unsigned action)
{
    const unsigned known=(1u<<14)-1u;
    const unsigned page_only=BB10_SHELL_BACK|BB10_SHELL_FORWARD|BB10_SHELL_RELOAD|BB10_SHELL_HOME;
    if (!action || (action & (action-1u)) || !(action & known) || !(capabilities & action))
        return 0;
    return !(home_visible && (action & page_only));
}
#endif
