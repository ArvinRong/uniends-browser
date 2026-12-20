#include "bb10-ime-region-plan.h"
#include <string.h>

enum { MAX_REGION_SCALARS=4096 };
static void wipe(gunichar* text,gsize count)
{if(text){volatile gunichar* p=text;for(gsize i=0;i<count;i++)p[i]=0;g_free(text);}}
void bb10_ime_region_plan_free(BB10IMERegionPlan* plan)
{if(plan){wipe(plan->base,plan->base_length);wipe(plan->composition,plan->composition_length);g_free(plan);}}
void bb10_ime_scalar_delete_plan_free(BB10IMEScalarDeletePlan* plan)
{if(plan){wipe(plan->base,plan->base_length);g_free(plan);}}

BB10IMEScalarDeletePlan* bb10_ime_scalar_delete_plan_new(const gunichar* text,gsize count,gsize cursor)
{
    if(!text || !count || count>MAX_REGION_SCALARS || !cursor || cursor>count)return NULL;
    guint32 utf16_cursor=0;
    for(gsize i=0;i<count;i++){
        if(!text[i] || !g_unichar_validate(text[i]))return NULL;
        if(i<cursor)utf16_cursor+=text[i]>0xffff?2u:1u;
    }
    BB10IMEScalarDeletePlan* plan=g_try_new0(BB10IMEScalarDeletePlan,1);if(!plan)return NULL;
    plan->base_length=count-1;plan->base_cursor_scalar=cursor-1;plan->cursor_utf16=utf16_cursor;plan->delete_utf16=text[cursor-1]>0xffff?2u:1u;
    if(plan->base_length){plan->base=g_try_new(gunichar,plan->base_length);if(!plan->base){g_free(plan);return NULL;}}
    if(cursor>1)memcpy(plan->base,text,(cursor-1)*sizeof(*text));
    if(cursor<count)memcpy(plan->base+cursor-1,text+cursor,(count-cursor)*sizeof(*text));
    return plan;
}

BB10IMERegionPlan* bb10_ime_region_plan_new(const gunichar* text,gsize count,guint32 cursor,guint32 start,guint32 end)
{
    if(!text || !count || count>MAX_REGION_SCALARS || start>=end || end!=cursor)return NULL;
    guint32 units=0;gsize first=G_MAXSIZE,last=G_MAXSIZE;
    for(gsize i=0;i<=count;i++){
        if(units==start)first=i;
        if(units==end)last=i;
        if(i<count){gunichar c=text[i];if(!c || !g_unichar_validate(c))return NULL;units+=c>0xffff?2u:1u;}
    }
    if(first==G_MAXSIZE || last==G_MAXSIZE || first>=last)return NULL;
    gsize base_length=count-(last-first),composition_length=last-first;
    BB10IMERegionPlan* plan=g_try_new0(BB10IMERegionPlan,1);if(!plan)return NULL;
    plan->base_length=base_length;plan->base_cursor_scalar=first;plan->composition_length=composition_length;
    plan->base_cursor_utf16=start;plan->composition_cursor_utf16=end-start;
    if(base_length){plan->base=g_try_new(gunichar,base_length);if(!plan->base){bb10_ime_region_plan_free(plan);return NULL;}}
    plan->composition=g_try_new(gunichar,composition_length);if(!plan->composition){bb10_ime_region_plan_free(plan);return NULL;}
    if(first)memcpy(plan->base,text,first*sizeof(*text));
    if(count>last)memcpy(plan->base+first,text+last,(count-last)*sizeof(*text));
    memcpy(plan->composition,text+first,composition_length*sizeof(*text));
    return plan;
}
