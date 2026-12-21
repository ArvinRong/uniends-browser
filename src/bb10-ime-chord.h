#ifndef BB10_IME_CHORD_H
#define BB10_IME_CHORD_H

/* Cascades reports the modifier snapshot separately from the physical
 * transition. The snapshot may still include Alt on Alt-up. IMF needs
 * the transition's own keycap and the post-transition modifier state. */
typedef struct {
    unsigned altCap;
    int returnHeld;
} BB10IMEChord;

/* Classic physical Sym, measured on both edges. Cascades exposes the low
 * byte as its character value (U+00D3). Never match that character alone. */
enum { BB10KeySym = 0xf0d3u };
static inline int bb10_ime_is_sym(unsigned cap, unsigned symbol)
{
    return cap == BB10KeySym && (symbol == 0xd3u || symbol == BB10KeySym || !symbol);
}

enum BB10ChordAction {
    BB10ChordOrdinary, BB10ChordAltDown, BB10ChordAltUp,
    BB10ChordReturn, BB10ChordRepeat
};

/* Accept a printed alternate glyph from the current layout, never a control,
 * a QNX function keysym or an ordinary letter shortcut. */
static inline int bb10_ime_alt_glyph(unsigned cap, unsigned symbol)
{
    if (cap < 0x21 || cap > 0x7e || symbol == cap)
        return 0;
    return (symbol >= 0x21 && symbol <= 0x40)
        || (symbol >= 0x5b && symbol <= 0x60)
        || (symbol >= 0x7b && symbol <= 0x7e)
        || (symbol >= 0xa1 && symbol <= 0xbf)
        || (symbol >= 0x20a0 && symbol <= 0x20cf);
}

/* A translated letter key can arrive after physical Alt-up with no transient
 * Alt bit. Like digits, trust the supplied glyph. Never infer a lock from a
 * timer or from an earlier key, which would turn normal typing into symbols. */
static inline int bb10_ime_translated_alt(unsigned cap, unsigned symbol)
{
    unsigned lower = cap | 32u;
    return lower >= 'a' && lower <= 'z' && bb10_ime_alt_glyph(cap, symbol);
}

enum { BB10IMENumLock = 0x20000u, BB10IMEModifierMask = 0x707u | BB10IMENumLock };

/* Cascades has no num-lock flag. A translated symbol without a held Alt
 * is the lock case. Never carry this state into the next keystroke. */
static inline unsigned bb10_ime_alt_modifiers(int translated, int held, unsigned modifiers)
{
    if (translated && !held)
        return (modifiers & ~4u) | BB10IMENumLock;
    return modifiers;
}

/* A Classic TextField sends '(' as 40 / 116 for Alt+T. Cascades exposes
 * those values in the other order (keycap / key). Keep WebKit's physical
 * code intact and convert only when serializing a key for the input service. */
static inline void bb10_ime_native_key_words(unsigned *words, unsigned cap,
    unsigned symbol, unsigned modifiers)
{
    int alternate = bb10_ime_alt_glyph(cap, symbol);
    words[0] = alternate ? symbol : cap;
    words[1] = alternate ? cap : symbol;
    words[2] = modifiers;
}

/* Pair the release with the glyph delivered on press, even across Alt-up. */
typedef struct { unsigned glyph[94]; } BB10IMEPunctuation;

static inline unsigned bb10_ime_punctuation(BB10IMEPunctuation* keys,
    int predictive, int down, unsigned cap, unsigned symbol, int alt, int ctrl)
{
    if (cap < 0x21 || cap > 0x7e)
        return 0;
    unsigned *slot = &keys->glyph[cap - 0x21];
    if (!down) {
        unsigned held = *slot;
        *slot = 0;
        return held;
    }
    *slot = predictive && !ctrl && (alt || bb10_ime_translated_alt(cap, symbol))
        && bb10_ime_alt_glyph(cap, symbol)
        && !(symbol >= '0' && symbol <= '9') ? symbol : 0;
    return *slot;
}

static inline enum BB10ChordAction bb10_ime_chord_key(BB10IMEChord* chord,
    unsigned cap, int isAlt, int isReturn, int pressed, int altFlag)
{
    if (isAlt) {
        chord->altCap = pressed ? cap : 0;
        return pressed ? BB10ChordAltDown : BB10ChordAltUp;
    }
    if (isReturn) {
        if (chord->returnHeld) {
            if (pressed)
                return BB10ChordRepeat;
            chord->returnHeld = 0;
            return BB10ChordReturn;
        }
        if (pressed && (altFlag || chord->altCap)) {
            chord->returnHeld = 1;
            return BB10ChordReturn;
        }
    }
    return BB10ChordOrdinary;
}

#endif
