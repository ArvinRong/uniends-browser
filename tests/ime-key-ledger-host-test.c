#include "bb10-ime-key-ledger.h"
#include "bb10-ime-chord.h"

static void test_language_chord(void)
{
    const unsigned alt=0xf0e9,enter=0xf00d;
    BB10IMEChord keys={0};
    for(int altFirst=0;altFirst<=1;++altFirst){
        g_assert_cmpint(bb10_ime_chord_key(&keys,alt,1,0,1,0),==,BB10ChordAltDown);
        g_assert_cmpuint(keys.altCap,==,alt);
        g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,1,0),==,BB10ChordReturn);
        g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,1,1),==,BB10ChordRepeat);
        if(altFirst)
            g_assert_cmpint(bb10_ime_chord_key(&keys,alt,1,0,0,1),==,BB10ChordAltUp);
        g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,0,!altFirst),==,BB10ChordReturn);
        if(!altFirst)
            g_assert_cmpint(bb10_ime_chord_key(&keys,alt,1,0,0,1),==,BB10ChordAltUp);
        g_assert_cmpuint(keys.altCap,==,0);
        g_assert_false(keys.returnHeld);
        g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,1,0),==,BB10ChordOrdinary);
        g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,0,0),==,BB10ChordOrdinary);
    }
    g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,1,1),==,BB10ChordReturn);
    g_assert_cmpint(bb10_ime_chord_key(&keys,enter,0,1,0,0),==,BB10ChordReturn);
    g_assert_cmpint(bb10_ime_chord_key(&keys,'w',0,0,1,1),==,BB10ChordOrdinary);
}

int main(void)
{
    test_language_chord();
    BB10IMEKeyLedger* ledger=bb10_ime_key_ledger_new();BB10IMEOriginalKey a={'a','a',0,TRUE},out={0};
    g_assert_false(bb10_ime_key_ledger_add(ledger,0,&a));g_assert_true(bb10_ime_key_ledger_add(ledger,10,&a));
    g_assert_false(bb10_ime_key_ledger_add(ledger,10,&a));
    BB10IMEOriginalKey b={'b','B',2,FALSE};g_assert_true(bb10_ime_key_ledger_add(ledger,11,&b));
    g_assert_false(bb10_ime_key_ledger_take(ledger,10,'a',FALSE,&out));
    g_assert_false(bb10_ime_key_ledger_take(ledger,10,'b',TRUE,&out));
    g_assert_true(bb10_ime_key_ledger_take(ledger,11,'B',FALSE,&out));
    g_assert_cmpuint(out.cap,==,'b');g_assert_cmpuint(out.symbol,==,'B');g_assert_cmpuint(out.modifiers,==,2);
    g_assert_false(bb10_ime_key_ledger_take(ledger,11,'B',FALSE,&out));
    g_assert_true(bb10_ime_key_ledger_take(ledger,10,'a',TRUE,&out));
    for(guint32 i=1;i<=1000;i++)g_assert_true(bb10_ime_key_ledger_add(ledger,i,&a));
    g_assert_cmpuint(bb10_ime_key_ledger_size(ledger),==,256);g_assert_cmpuint(bb10_ime_key_ledger_evictions(ledger),==,744);
    g_assert_false(bb10_ime_key_ledger_take(ledger,1,'a',TRUE,&out));
    g_assert_true(bb10_ime_key_ledger_take(ledger,1000,'a',TRUE,&out));g_assert_false(bb10_ime_key_ledger_take(ledger,1000,'a',TRUE,&out));
    bb10_ime_key_ledger_discard(ledger,999);g_assert_false(bb10_ime_key_ledger_take(ledger,999,'a',TRUE,&out));
    bb10_ime_key_ledger_clear(ledger);g_assert_cmpuint(bb10_ime_key_ledger_size(ledger),==,0);
    g_assert_cmpuint(bb10_ime_key_ledger_evictions(ledger),==,0);g_assert_false(bb10_ime_key_ledger_take(ledger,1,'a',TRUE,&out));bb10_ime_key_ledger_free(ledger);
    g_print("PASS key transaction correlation, one-time return, capacity and focus cleanup\n");return 0;
}
