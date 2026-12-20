#include "bb10-script-dialog.h"
#include <string.h>

void bb10_script_dialog_policy_init(BB10ScriptDialogPolicy* p)
{
    if (!p)
        return;
    memset(p, 0, sizeof(*p));
    p->next_serial = 1;
}

static int counted_type(int type)
{
    return type == BB10_SCRIPT_DIALOG_ALERT || type == BB10_SCRIPT_DIALOG_CONFIRM || type == BB10_SCRIPT_DIALOG_PROMPT;
}

BB10ScriptDialogDecision bb10_script_dialog_offer(BB10ScriptDialogPolicy* p, int type, unsigned* serial, int* offer_suppress)
{
    if (serial)
        *serial = 0;
    if (offer_suppress)
        *offer_suppress = 0;
    if (!p || !serial || !offer_suppress)
        return BB10_SCRIPT_DIALOG_REJECT;
    if (!counted_type(type) && type != BB10_SCRIPT_DIALOG_BEFORE_UNLOAD)
        return BB10_SCRIPT_DIALOG_REJECT;
    /* WebKit runs at most one dialog per page; a second one means the caller
     * lost track of the first. Do not overwrite it. */
    if (p->pending_serial)
        return BB10_SCRIPT_DIALOG_REJECT;
    int offers = 0;
    if (counted_type(type)) {
        if (p->suppressed)
            return BB10_SCRIPT_DIALOG_DEFAULT;
        if (p->page_count <= BB10_SCRIPT_DIALOG_SUPPRESS_AFTER)
            p->page_count++;
        offers = p->page_count > BB10_SCRIPT_DIALOG_SUPPRESS_AFTER;
    }
    if (!p->next_serial)
        p->next_serial = 1; /* skip 0 after wrap-around */
    p->pending_serial = p->next_serial++;
    p->pending_type = type;
    p->pending_offers_suppress = offers;
    *serial = p->pending_serial;
    *offer_suppress = offers;
    return BB10_SCRIPT_DIALOG_SHOW;
}

int bb10_script_dialog_answer(BB10ScriptDialogPolicy* p, unsigned serial, int suppress)
{
    if (!p || !serial || serial != p->pending_serial)
        return 0;
    if (suppress && p->pending_offers_suppress)
        p->suppressed = 1;
    p->pending_serial = 0;
    p->pending_type = 0;
    p->pending_offers_suppress = 0;
    return 1;
}

unsigned bb10_script_dialog_abandon(BB10ScriptDialogPolicy* p)
{
    if (!p)
        return 0;
    unsigned serial = p->pending_serial;
    p->pending_serial = 0;
    p->pending_type = 0;
    p->pending_offers_suppress = 0;
    return serial;
}

void bb10_script_dialog_page_changed(BB10ScriptDialogPolicy* p)
{
    if (!p)
        return;
    p->page_count = 0;
    p->suppressed = 0;
}
