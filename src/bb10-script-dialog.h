#ifndef BB10_SCRIPT_DIALOG_H
#define BB10_SCRIPT_DIALOG_H

/* Per-web-view policy for JavaScript alert/confirm/prompt/beforeunload
 * dialogs. It owns no WebKit objects: the bridge keeps the referenced
 * WebKitScriptDialog and asks this policy whether to show it, which request
 * is current, and whether a host answer is still valid.
 *
 * Behaviour follows the BB10 10.3.3 stock browser (static reading of its
 * chrome): per page, from the fourth alert/confirm/prompt on, the dialog
 * offers "suppress further dialogs"; once chosen, further dialogs of those
 * types get their default answer without being shown until the page
 * changes. beforeunload is never counted or suppressed.
 *
 * Single-threaded: call everything from the thread that runs the WebKit
 * main context. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BB10_SCRIPT_DIALOG_ALERT = 1,
    BB10_SCRIPT_DIALOG_CONFIRM = 2,
    BB10_SCRIPT_DIALOG_PROMPT = 3,
    BB10_SCRIPT_DIALOG_BEFORE_UNLOAD = 4
};

/* Dialogs per page shown before "suppress further dialogs" is offered. */
#define BB10_SCRIPT_DIALOG_SUPPRESS_AFTER 3u

typedef enum {
    BB10_SCRIPT_DIALOG_SHOW = 1,     /* keep the dialog and ask the user */
    BB10_SCRIPT_DIALOG_DEFAULT = 2,  /* answer with the default now (suppressed) */
    BB10_SCRIPT_DIALOG_REJECT = 3    /* invalid type or one already pending */
} BB10ScriptDialogDecision;

typedef struct {
    unsigned next_serial;
    unsigned pending_serial;   /* 0 when nothing is waiting for the user */
    int pending_type;
    int pending_offers_suppress;
    unsigned page_count;       /* alert/confirm/prompt seen on this page, saturating */
    int suppressed;
} BB10ScriptDialogPolicy;

void bb10_script_dialog_policy_init(BB10ScriptDialogPolicy*);

/* A new dialog arrived. On SHOW, *serial is the non-zero id the host must
 * echo in its answer and *offer_suppress says whether to include the
 * suppress option. */
BB10ScriptDialogDecision bb10_script_dialog_offer(BB10ScriptDialogPolicy*, int type, unsigned* serial, int* offer_suppress);

/* The host answered. Returns 1 when serial is the pending request (the
 * caller must then complete the WebKit dialog), 0 for a stale or unknown
 * serial (the caller must ignore the answer). suppress is honoured only if
 * it was offered for that request. */
int bb10_script_dialog_answer(BB10ScriptDialogPolicy*, unsigned serial, int suppress);

/* The pending dialog ended without a user answer (view destroyed, web
 * process terminated). Returns the serial that was pending, or 0. */
unsigned bb10_script_dialog_abandon(BB10ScriptDialogPolicy*);

/* The main frame committed a new page: reset counting and suppression.
 * A pending dialog, if any, stays pending. */
void bb10_script_dialog_page_changed(BB10ScriptDialogPolicy*);

#ifdef __cplusplus
}
#endif

#endif
