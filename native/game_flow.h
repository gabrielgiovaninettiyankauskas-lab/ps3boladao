#ifndef BOLADAO_GAME_FLOW_H
#define BOLADAO_GAME_FLOW_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef enum { FLOW_UNAVAILABLE, FLOW_DOWNLOAD, FLOW_INSTALL, FLOW_PLAY } GameFlow;
static inline GameFlow game_flow(bool installed, bool package, bool downloadable, bool protected_title)
{
    if (installed) return FLOW_PLAY;
    if (protected_title) return FLOW_UNAVAILABLE;
    if (package) return FLOW_INSTALL;
    return downloadable ? FLOW_DOWNLOAD : FLOW_UNAVAILABLE;
}
static inline const char *flow_label(GameFlow flow)
{
    switch (flow) {
        case FLOW_PLAY: return "INSTALADO";
        case FLOW_INSTALL: return "INSTALAR";
        case FLOW_DOWNLOAD: return "BAIXAR";
        default: return "CONSULTA";
    }
}
/* Os IDs são relatos desta instalação, não uma regra universal de licença.
   O filtro não altera o PKG, o entitlement nem a validação feita pelo PS3. */
static inline bool reported_license_failure(const char *id)
{
    return id && (!strcmp(id, "NPUB30825") || !strcmp(id, "NPUB30702"));
}
/* Indicação do catálogo local é um sinal de seleção, NÃO licença válida. */
static inline bool selection_candidate(bool local_pkgi, bool catalog_hint,
                                       bool installed, bool downloadable,
                                       bool protected_title, bool known_failure)
{
    return !known_failure && (installed ||
        (downloadable && !protected_title && (!local_pkgi || catalog_hint)));
}
/* Filtro de apresentação, jamais autorização para baixar. O catálogo
   completo inclui itens sem pacote; o modo disponíveis é voluntário. */
static inline bool catalog_visible(bool available_only, bool installed,
                                   bool downloadable, bool protected_title)
{
    return !available_only || installed || (downloadable && !protected_title);
}
/* Nome ASCII seguro para o XMB, nunca usado como ID interno. */
static inline void pkg_friendly_name(char *out, size_t capacity, const char *name)
{
    size_t used = 0;
    if (!capacity) return;
    for (const unsigned char *p = (const unsigned char *)name; *p && used + 1 < capacity; ++p) {
        unsigned char ch = *p;
        if (ch >= 128) continue;
        if (!( (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
               (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '\'' || ch == '(' || ch == ')' ))
            ch = ' ';
        if (ch == ' ' && (!used || out[used-1] == ' ')) continue;
        out[used++] = (char)ch;
    }
    while (used && out[used-1] == ' ') --used;
    out[used] = 0;
    if (!used) snprintf(out, capacity, "Jogo");
}
#endif
