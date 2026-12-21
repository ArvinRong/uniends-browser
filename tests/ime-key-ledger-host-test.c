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
    g_assert_true(bb10_ime_is_sym(61651,211));
    g_assert_true(bb10_ime_is_sym(61651,61651));
    g_assert_true(bb10_ime_is_sym(61651,0));
    g_assert_false(bb10_ime_is_sym('o',211));
    g_assert_false(bb10_ime_is_sym(211,211));
    g_assert_false(bb10_ime_is_sym(61651,'@'));
    BB10IMEPunctuation p={0};
    /* Native Classic TextField, long Alt then release, followed by T twice. */
    unsigned words[3];
    for (int i=0;i<2;++i) {
        unsigned lock=bb10_ime_alt_modifiers(bb10_ime_translated_alt(116,40),0,4);
        g_assert_cmpuint(lock&~BB10IMEModifierMask,==,0);
        bb10_ime_native_key_words(words,116,40,lock);
        g_assert_cmpuint(words[0],==,40);
        g_assert_cmpuint(words[1],==,116);
        g_assert_cmpuint(words[2],==,131072);
    }
    g_assert_cmpuint(bb10_ime_alt_modifiers(0,0,0),==,0);
    g_assert_cmpuint(bb10_ime_alt_modifiers(0,1,4),==,4);
    bb10_ime_native_key_words(words,116,40,bb10_ime_alt_modifiers(1,1,4));
    g_assert_cmpuint(words[0],==,40);
    g_assert_cmpuint(words[1],==,116);
    g_assert_cmpuint(words[2],==,4);
    bb10_ime_native_key_words(words,'u','_',131072);
    g_assert_cmpuint(words[0],==,'_');
    g_assert_cmpuint(words[1],==,'u');
    bb10_ime_native_key_words(words,'t','t',0);
    g_assert_cmpuint(words[0],==,'t');
    g_assert_cmpuint(words[2],==,0);
    bb10_ime_native_key_words(words,61651,61651,0);
    g_assert_cmpuint(words[0],==,61651);
    g_assert_cmpuint(words[1],==,61651);
    g_assert_true(bb10_ime_translated_alt('T','('));
    g_assert_true(bb10_ime_translated_alt('u','_'));
    g_assert_false(bb10_ime_translated_alt('u','U'));
    g_assert_false(bb10_ime_translated_alt(61651,211));
    g_assert_false(bb10_ime_translated_alt('1','!'));
    /* One press with Alt held, two with only the translated key after
     * Alt-up. Each release may already carry the unmodified letter. */
    for (int i=0;i<3;++i) {
        g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'t','(',i==0,0),==,'(');
        g_assert_cmpuint(bb10_ime_punctuation(&p,1,0,'t','t',0,0),==,'(');
    }
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'u','_',0,0),==,'_');
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,0,'u','u',0,0),==,'_');
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'t','t',0,0),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'t','(',0,1),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'t','(',1,0),==,'(');
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'u','_',1,0),==,'_');
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,0,'t','t',0,0),==,'(');
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,0,'t','t',0,0),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,0,'u','u',0,0),==,'_');
    g_assert_cmpuint(bb10_ime_punctuation(&p,0,1,'t','(',1,0),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'t','(',1,1),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,'w','1',1,0),==,0);
    g_assert_cmpuint(bb10_ime_punctuation(&p,1,1,0xf00d,13,1,0),==,0);
    g_assert_true(bb10_ime_alt_glyph('w','1'));
    g_assert_true(bb10_ime_alt_glyph('j',';'));
    g_assert_true(bb10_ime_alt_glyph('a','@'));
    g_assert_true(bb10_ime_alt_glyph('k',0x20ac));
    g_assert_false(bb10_ime_alt_glyph('a','a'));
    g_assert_false(bb10_ime_alt_glyph('a','A'));
    g_assert_false(bb10_ime_alt_glyph(0xf00d,13));
    g_assert_false(bb10_ime_alt_glyph(0xf0e9,0xf0e9));
    g_assert_false(bb10_ime_alt_glyph('x',0xf050));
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
