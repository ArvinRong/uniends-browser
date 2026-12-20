#ifndef BB10_BROWSER_LIBRARY_PANEL_MODEL_H
#define BB10_BROWSER_LIBRARY_PANEL_MODEL_H
#include "browser-library.h"

/* Presentation state only: no Qt, network, navigation or data mutation.
 * All operations run on the owning UI thread. */
enum { BB10_LIBRARY_PANEL_PAGE_SIZE = 5 };
typedef struct BB10LibraryPanelModel BB10LibraryPanelModel;
typedef struct {
    uint64_t lifetime, ticket, revision;
    BB10LibraryKind kind; BB10LibraryState state;
    size_t page, rows; int can_previous, can_next;
} BB10LibraryPanelInfo;

BB10LibraryPanelModel *bb10_library_panel_new(uint64_t lifetime);
void bb10_library_panel_free(BB10LibraryPanelModel *);
/* Begin invalidates displayed rows and all old tickets; returns 0 on failure. */
uint64_t bb10_library_panel_begin(BB10LibraryPanelModel *, BB10LibraryKind);
void bb10_library_panel_close(BB10LibraryPanelModel *);
/* Always takes ownership of snapshot, even for stale/invalid completion. */
BB10LibraryResult bb10_library_panel_complete(BB10LibraryPanelModel *, uint64_t lifetime,
    uint64_t ticket, BB10LibraryKind, BB10LibraryResult, BB10StoreResult, BB10LibrarySnapshot *);
BB10LibraryPanelInfo bb10_library_panel_info(const BB10LibraryPanelModel *);
BB10LibraryResult bb10_library_panel_error(const BB10LibraryPanelModel *, BB10StoreResult *);
/* Page transitions require the exact rendered identity, and increment
 * revision. 0 means stale, no such page, or revision exhaustion. */
int bb10_library_panel_move(BB10LibraryPanelModel *, uint64_t lifetime, uint64_t ticket,
    uint64_t revision, int direction);
/* Copy before emitting an action. For deletion this represents only an
 * intent; caller confirms and performs the appropriate store action. */
BB10LibraryResult bb10_library_panel_copy_row(const BB10LibraryPanelModel *, uint64_t lifetime,
    uint64_t ticket, uint64_t revision, size_t row, char *url, size_t url_size,
    char *title, size_t title_size, int64_t *timestamp_ms, BB10LibraryKind *kind);
#endif
