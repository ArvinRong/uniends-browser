#include "bb10-ime-publication-gate.h"

BB10IMEPublicationResult bb10_ime_publication_observe(BB10IMEPublicationGate* gate,guint64 serial)
{
    if(!gate || gate->retired || !serial || serial==G_MAXUINT64)return BB10_IME_PUBLICATION_INVALID;
    if(serial<=gate->latest)return BB10_IME_PUBLICATION_STALE;
    gate->latest=serial;return BB10_IME_PUBLICATION_NEW;
}
gboolean bb10_ime_publication_commit_barrier(BB10IMEPublicationGate* gate,guint64 serial)
{
    if(!gate || gate->retired || !serial || serial==G_MAXUINT64 || serial<=gate->latest)return FALSE;
    gate->latest=serial;return TRUE;
}
void bb10_ime_publication_retire(BB10IMEPublicationGate* gate)
{if(gate)gate->retired=TRUE;}
