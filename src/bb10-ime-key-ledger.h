#ifndef BB10_IME_KEY_LEDGER_H
#define BB10_IME_KEY_LEDGER_H
#include <glib.h>

/* Research-only per-focus ledger. Call on the owning GLib context. A returned
 * native key is replayed at most once and only for its original transaction.
 * A bounded recent window retires older unresolved transactions without ever
 * replaying them; an exceptionally late unconsumed event can therefore be lost. */
typedef struct BB10IMEKeyLedger BB10IMEKeyLedger;
typedef struct {guint32 cap,symbol,modifiers;gboolean pressed;} BB10IMEOriginalKey;
BB10IMEKeyLedger* bb10_ime_key_ledger_new(void);
void bb10_ime_key_ledger_free(BB10IMEKeyLedger*);
void bb10_ime_key_ledger_clear(BB10IMEKeyLedger*);
gboolean bb10_ime_key_ledger_add(BB10IMEKeyLedger*,guint32,const BB10IMEOriginalKey*);
gboolean bb10_ime_key_ledger_take(BB10IMEKeyLedger*,guint32,guint32,gboolean,BB10IMEOriginalKey*);
void bb10_ime_key_ledger_discard(BB10IMEKeyLedger*,guint32);
guint bb10_ime_key_ledger_size(const BB10IMEKeyLedger*);
guint64 bb10_ime_key_ledger_evictions(const BB10IMEKeyLedger*);
#endif
