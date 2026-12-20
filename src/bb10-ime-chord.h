#ifndef BB10_IME_CHORD_H
#define BB10_IME_CHORD_H

/* Cascades reports the modifier snapshot separately from the physical
 * transition. The snapshot may still include Alt on Alt-up. IMF needs
 * the transition's own keycap and the post-transition modifier state. */
typedef struct {
    unsigned altCap;
    int returnHeld;
} BB10IMEChord;

enum BB10ChordAction {
    BB10ChordOrdinary, BB10ChordAltDown, BB10ChordAltUp,
    BB10ChordReturn, BB10ChordRepeat
};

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
