#include "browser-shell-action-policy.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    const unsigned all=(1u<<14)-1u;
    const unsigned page_actions[]={BB10_SHELL_BACK, BB10_SHELL_FORWARD, BB10_SHELL_RELOAD, BB10_SHELL_HOME};
    unsigned i;
    for(i=0;i<sizeof(page_actions)/sizeof(page_actions[0]);++i){
        unsigned action=page_actions[i];
        assert(bb10_shell_action_available(all,0,action));
        /* Simulate an action queued while a page was visible but delivered
         * after returning home; the dispatch must re-evaluate current state. */
        assert(!bb10_shell_action_available(all,1,action));
        assert(!bb10_shell_action_available(all&~action,0,action));
    }
    assert(bb10_shell_action_available(all,1,BB10_SHELL_NAVIGATE));
    assert(bb10_shell_action_available(all,0,BB10_SHELL_NAVIGATE));
    assert(bb10_shell_action_available(all,1,BB10_SHELL_BOOKMARKS));
    assert(!bb10_shell_action_available(all&~BB10_SHELL_NAVIGATE,1,BB10_SHELL_NAVIGATE));
    assert(!bb10_shell_action_available(all,0,0));
    assert(!bb10_shell_action_available(all,0,BB10_SHELL_BACK|BB10_SHELL_FORWARD));
    assert(!bb10_shell_action_available(~0u,0,1u<<14));
    puts("PASS shell action capability and home-state dispatch policy; no Cascades UI");
    return 0;
}
