#include "bb10-ime-key-ledger.h"

enum {MAX_PENDING_KEYS=256};
typedef struct {guint32 transaction;BB10IMEOriginalKey key;} LedgerEntry;
struct BB10IMEKeyLedger {GHashTable* entries;GQueue order;guint64 evictions;};
static void entry_free(gpointer data)
{if(data){volatile unsigned char* bytes=data;for(gsize i=0;i<sizeof(LedgerEntry);i++)bytes[i]=0;g_free(data);}}

BB10IMEKeyLedger* bb10_ime_key_ledger_new(void)
{
    BB10IMEKeyLedger* ledger=g_new0(BB10IMEKeyLedger,1);
    ledger->entries=g_hash_table_new_full(g_direct_hash,g_direct_equal,NULL,entry_free);g_queue_init(&ledger->order);return ledger;
}
void bb10_ime_key_ledger_clear(BB10IMEKeyLedger* ledger)
{if(ledger){g_queue_clear(&ledger->order);g_hash_table_remove_all(ledger->entries);ledger->evictions=0;}}
void bb10_ime_key_ledger_free(BB10IMEKeyLedger* ledger)
{if(ledger){bb10_ime_key_ledger_clear(ledger);g_hash_table_destroy(ledger->entries);g_free(ledger);}}
guint bb10_ime_key_ledger_size(const BB10IMEKeyLedger* ledger)
{return ledger?g_hash_table_size(ledger->entries):0;}
guint64 bb10_ime_key_ledger_evictions(const BB10IMEKeyLedger* ledger)
{return ledger?ledger->evictions:0;}
void bb10_ime_key_ledger_discard(BB10IMEKeyLedger* ledger,guint32 transaction)
{if(ledger && transaction){LedgerEntry* entry=g_hash_table_lookup(ledger->entries,GUINT_TO_POINTER(transaction));if(entry){g_queue_remove(&ledger->order,entry);g_hash_table_remove(ledger->entries,GUINT_TO_POINTER(transaction));}}}
gboolean bb10_ime_key_ledger_add(BB10IMEKeyLedger* ledger,guint32 transaction,const BB10IMEOriginalKey* key)
{
    if(!ledger || !transaction || !key || (key->pressed!=FALSE && key->pressed!=TRUE) ||
       g_hash_table_contains(ledger->entries,GUINT_TO_POINTER(transaction)))return FALSE;
    if(g_hash_table_size(ledger->entries)>=MAX_PENDING_KEYS){
        LedgerEntry* oldest=g_queue_pop_head(&ledger->order);g_assert(oldest);
        guint32 old_id=oldest->transaction;g_hash_table_remove(ledger->entries,GUINT_TO_POINTER(old_id));++ledger->evictions;
    }
    LedgerEntry* entry=g_new(LedgerEntry,1);entry->transaction=transaction;entry->key=*key;
    g_hash_table_insert(ledger->entries,GUINT_TO_POINTER(transaction),entry);g_queue_push_tail(&ledger->order,entry);return TRUE;
}
gboolean bb10_ime_key_ledger_take(BB10IMEKeyLedger* ledger,guint32 transaction,guint32 returned_value,gboolean pressed,BB10IMEOriginalKey* out)
{
    if(!ledger || !transaction || !out || (pressed!=FALSE && pressed!=TRUE))return FALSE;
    LedgerEntry* entry=g_hash_table_lookup(ledger->entries,GUINT_TO_POINTER(transaction));BB10IMEOriginalKey* key=entry?&entry->key:NULL;
    if(!key || key->pressed!=pressed || (returned_value!=key->cap && returned_value!=key->symbol))return FALSE;
    *out=*key;g_queue_remove(&ledger->order,entry);g_hash_table_remove(ledger->entries,GUINT_TO_POINTER(transaction));return TRUE;
}
