#ifndef BB10_TAB_LIST_H
#define BB10_TAB_LIST_H

/* Bookkeeping for browser tabs that share one WebKit view. Each tab keeps
 * its title, address and an opaque serialized session (back/forward history
 * of that tab); the host saves the session when leaving a tab and restores
 * it when coming back. A tab without a session is an empty new tab.
 *
 * There is always at least one tab and exactly one active tab. Strings and
 * session data are copied. Single-threaded; no I/O. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BB10_TAB_MAX 8
#define BB10_TAB_TEXT_MAX 2048              /* bytes kept of title/address */
#define BB10_TAB_SESSION_MAX (4u*1024u*1024u)

typedef struct BB10TabList BB10TabList;

/* Starts with one empty, active tab. NULL on allocation failure. */
BB10TabList* bb10_tab_list_new(void);
void bb10_tab_list_free(BB10TabList*);

int bb10_tab_list_count(const BB10TabList*);
int bb10_tab_list_active(const BB10TabList*);
/* Stable nonzero identifier of a tab, 0 for an invalid index. */
unsigned bb10_tab_list_id(const BB10TabList*,int index);

/* Appends an empty tab and makes it active. Returns its index, or -1 when
 * BB10_TAB_MAX tabs exist or memory is exhausted (nothing changes). */
int bb10_tab_list_add(BB10TabList*);
/* Returns 1 if index is valid (the tab is then active), else 0. */
int bb10_tab_list_activate(BB10TabList*,int index);
/* Removes a tab. Closing the active tab activates the one that takes its
 * place (or the previous one if it was last); closing the only tab leaves
 * one fresh empty tab. Returns the new active index, or -1 if index is
 * invalid. */
int bb10_tab_list_close(BB10TabList*,int index);

/* Title/address shown for the tab. NULL is treated as "". Returns 0 for an
 * invalid index or allocation failure (the previous values are kept). */
int bb10_tab_list_set_page(BB10TabList*,int index,const char* title,const char* address);
const char* bb10_tab_list_title(const BB10TabList*,int index);    /* never NULL */
const char* bb10_tab_list_address(const BB10TabList*,int index);  /* never NULL */

/* Saved session of the tab; data==NULL or length==0 clears it (empty tab).
 * Returns 0 for an invalid index, oversized data or allocation failure (the
 * previous session is kept). */
int bb10_tab_list_set_session(BB10TabList*,int index,const void* data,size_t length);
/* NULL and *length 0 when the tab has no session. */
const void* bb10_tab_list_session(const BB10TabList*,int index,size_t* length);

/* Whether the tab was showing the home page instead of its web page. */
int bb10_tab_list_set_home(BB10TabList*,int index,int home);
int bb10_tab_list_home(const BB10TabList*,int index);

#ifdef __cplusplus
}
#endif

#endif
