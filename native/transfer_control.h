#ifndef BOLADAO_TRANSFER_CONTROL_H
#define BOLADAO_TRANSFER_CONTROL_H
#include "transfer.h"
/* All these operations belong to one worker. Requesting a pause is safe
   before or during validation/export: neither path destroys the source PKG. */
static inline bool transfer_working(TransferState s)
{
    return s == CONNECTING || s == DOWNLOADING || s == VERIFYING || s == EXPORTING;
}
typedef enum { SWITCH_WAIT, SWITCH_BEGIN, SWITCH_VIEW, SWITCH_STOP } SwitchAction;
static inline SwitchAction switch_action(int active, int requested,
                                          TransferState state, bool cover_or_import)
{
    if (active == requested && active >= 0) return SWITCH_VIEW;
    if (cover_or_import || transfer_working(state)) return SWITCH_STOP;
    return SWITCH_BEGIN;
}
static inline bool switch_keep_previous(int active, TransferState s)
{
    return active >= 0 && s != COMPLETE && s != EXPORTED;
}
#endif
