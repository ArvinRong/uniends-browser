#include "browser-library-panel-model.h"
#include <stdlib.h>

struct BB10LibraryPanelModel {
    BB10LibraryView *view; uint64_t lifetime, ticket, revision;
    BB10LibraryKind kind; size_t page;
};
BB10LibraryPanelModel *bb10_library_panel_new(uint64_t lifetime)
{
    BB10LibraryPanelModel *panel;
    if (!lifetime) return 0;
    panel = (BB10LibraryPanelModel *)calloc(1, sizeof(*panel));
    if (!panel) return 0;
    panel->view = bb10_library_view_new(lifetime);
    if (!panel->view) { free(panel); return 0; }
    panel->lifetime = lifetime; return panel;
}
void bb10_library_panel_free(BB10LibraryPanelModel *panel)
{ if (panel) { bb10_library_view_free(panel->view); free(panel); } }
uint64_t bb10_library_panel_begin(BB10LibraryPanelModel *panel, BB10LibraryKind kind)
{
    uint64_t ticket;
    if (!panel || panel->revision == UINT64_MAX) return 0;
    ticket = bb10_library_view_begin(panel->view, kind);
    if (!ticket) return 0;
    panel->ticket = ticket; panel->kind = kind; panel->page = 0; ++panel->revision;
    return ticket;
}
void bb10_library_panel_close(BB10LibraryPanelModel *panel)
{
    if (!panel) return;
    bb10_library_view_close(panel->view); panel->ticket = 0; panel->page = 0;
}
BB10LibraryResult bb10_library_panel_complete(BB10LibraryPanelModel *panel, uint64_t lifetime,
    uint64_t ticket, BB10LibraryKind kind, BB10LibraryResult result, BB10StoreResult store_error,
    BB10LibrarySnapshot *snapshot)
{
    BB10LibraryResult applied;
    if (!panel || panel->lifetime != lifetime || panel->ticket != ticket || !ticket) {
        bb10_library_snapshot_free(snapshot); return BB10_LIBRARY_STALE;
    }
    if (panel->revision == UINT64_MAX) {
        bb10_library_snapshot_free(snapshot); bb10_library_panel_close(panel); return BB10_LIBRARY_INVALID;
    }
    applied = bb10_library_view_complete(panel->view, lifetime, ticket, kind, result, store_error, snapshot);
    if (applied != BB10_LIBRARY_STALE) { panel->page = 0; ++panel->revision; }
    return applied;
}
BB10LibraryPanelInfo bb10_library_panel_info(const BB10LibraryPanelModel *panel)
{
    BB10LibraryPanelInfo info = {0}; size_t count, offset;
    if (!panel) return info;
    info.lifetime = panel->lifetime; info.ticket = panel->ticket; info.revision = panel->revision;
    info.kind = panel->kind; info.state = bb10_library_view_state(panel->view);
    if (info.state != BB10_LIBRARY_READY) return info;
    count = bb10_library_view_count(panel->view); offset = panel->page * BB10_LIBRARY_PANEL_PAGE_SIZE;
    info.page = panel->page;
    info.rows = count > offset ? count - offset : 0;
    if (info.rows > BB10_LIBRARY_PANEL_PAGE_SIZE) info.rows = BB10_LIBRARY_PANEL_PAGE_SIZE;
    info.can_previous = panel->page > 0; info.can_next = count > offset + info.rows;
    return info;
}
BB10LibraryResult bb10_library_panel_error(const BB10LibraryPanelModel *panel, BB10StoreResult *store_error)
{ return panel ? bb10_library_view_error(panel->view, store_error) : BB10_LIBRARY_INVALID; }
int bb10_library_panel_move(BB10LibraryPanelModel *panel, uint64_t lifetime, uint64_t ticket,
    uint64_t revision, int direction)
{
    BB10LibraryPanelInfo info;
    if (!panel || panel->lifetime != lifetime || !ticket || panel->ticket != ticket ||
        panel->revision != revision || panel->revision == UINT64_MAX || (direction != -1 && direction != 1)) return 0;
    info = bb10_library_panel_info(panel);
    if (info.state != BB10_LIBRARY_READY || (direction == -1 && !info.can_previous) ||
        (direction == 1 && !info.can_next)) return 0;
    if (direction == -1) --panel->page; else ++panel->page;
    ++panel->revision; return 1;
}
BB10LibraryResult bb10_library_panel_copy_row(const BB10LibraryPanelModel *panel, uint64_t lifetime,
    uint64_t ticket, uint64_t revision, size_t row, char *url, size_t url_size,
    char *title, size_t title_size, int64_t *timestamp_ms, BB10LibraryKind *kind)
{
    BB10LibraryPanelInfo info;
    if (url && url_size) url[0] = '\0';
    if (title && title_size) title[0] = '\0';
    if (timestamp_ms) *timestamp_ms = 0;
    if (kind) *kind = 0;
    if (!panel || panel->lifetime != lifetime || !ticket || panel->ticket != ticket || panel->revision != revision)
        return BB10_LIBRARY_STALE;
    info = bb10_library_panel_info(panel);
    if (info.state != BB10_LIBRARY_READY) return BB10_LIBRARY_STALE;
    if (row >= info.rows) return BB10_LIBRARY_INVALID;
    return bb10_library_view_copy_row(panel->view, lifetime, ticket,
        info.page * BB10_LIBRARY_PANEL_PAGE_SIZE + row, url, url_size, title, title_size, timestamp_ms, kind);
}
