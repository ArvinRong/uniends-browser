#ifndef BB10_IME_REGION_PLAN_H
#define BB10_IME_REGION_PLAN_H
#include <glib.h>

/* A pure proposal: no editor mutation or IMF acknowledgement. Offsets are
 * explicitly UTF-16 code units; the target firmware's native units must be
 * established separately for every callback before using this plan. */
typedef struct {
    gunichar* base;
    gsize base_length;
    gsize base_cursor_scalar;
    gunichar* composition;
    gsize composition_length;
    guint32 base_cursor_utf16;
    guint32 composition_cursor_utf16;
} BB10IMERegionPlan;

BB10IMERegionPlan* bb10_ime_region_plan_new(const gunichar*,gsize,guint32,guint32,guint32);
void bb10_ime_region_plan_free(BB10IMERegionPlan*);

/* Pure scalar-delete proposal. It does not infer grapheme boundaries, native
 * callback units, focus ownership or completion of an editor operation. */
typedef struct {
    gunichar* base;
    gsize base_length,base_cursor_scalar;
    guint32 cursor_utf16,delete_utf16;
} BB10IMEScalarDeletePlan;
BB10IMEScalarDeletePlan* bb10_ime_scalar_delete_plan_new(const gunichar*,gsize,gsize);
void bb10_ime_scalar_delete_plan_free(BB10IMEScalarDeletePlan*);
#endif
