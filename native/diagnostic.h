#ifndef BOLADAO_DIAGNOSTIC_H
#define BOLADAO_DIAGNOSTIC_H
#include "transfer.h"
#include <stdio.h>
#include <string.h>

static inline bool diagnostic_title(const char *id)
{
    return id && strlen(id) == 9 &&
           strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == 9;
}
static inline const char *diagnostic_state(TransferState state)
{
    switch (state) {
    case CONNECTING: return "CONECTANDO";
    case DOWNLOADING: return "BAIXANDO";
    case VERIFYING: return "VERIFICANDO";
    case COMPLETE: return "PKG_SALVO";
    case FAILED: return "ERRO";
    case PAUSED: return "PAUSADO";
    case EXPORTING: return "PREPARANDO";
    case EXPORTED: return "PKG_XMB";
    default: return "INATIVO";
    }
}
static inline const char *diagnostic_action(TransferState state)
{
    switch (state) {
    case CONNECTING: return "CONECTANDO";
    case DOWNLOADING: return "BAIXANDO";
    case VERIFYING: return "VERIFICANDO";
    case EXPORTING: return "PREPARANDO";
    case PAUSED: return "CONTINUAR";
    case FAILED: return "TENTAR NOVAMENTE";
    case COMPLETE: case EXPORTED: return "INSTALAR";
    default: return NULL;
    }
}
/* Only state transitions or errors; no per-chunk disk writes. */
static inline bool diagnostic_changed(const char *old_id, Transfer old,
                                      const char *id, Transfer next)
{
    return diagnostic_title(id) && next.state != IDLE &&
        (strcmp(old_id, id) || old.state != next.state ||
         old.code != next.code || old.detail != next.detail);
}
static inline bool diagnostic_format(char *out, size_t cap, const char *event,
                                     const char *id, Transfer state)
{
    if (!cap || !diagnostic_title(id)) return false;
    const int n = snprintf(out, cap, "%s %s BOL-%03d %08X %llu/%llu",
        id, event, state.code, (unsigned)state.detail,
        (unsigned long long)state.received, (unsigned long long)state.total);
    return n >= 0 && (size_t)n < cap;
}
#endif
