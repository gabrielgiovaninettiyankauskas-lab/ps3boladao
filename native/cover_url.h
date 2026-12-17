#ifndef BOLADAO_COVER_URL_H
#define BOLADAO_COVER_URL_H

/* Cadeia de capas (0.5.3), medida a partir da VM em 2026-12-16:
   - "cover" do GameTDB e a capa LEVE (160x184, ~12-19 KB, JPEG
     baseline). "coverM" nao e leve: 60-646 KB e 404 para IDs
     digitais NPUB/NPEB. Comecar por coverM (0.5.2) fazia toda capa
     falhar na primeira tentativa e estourar o teto de 384 KB.
   - IDs digitais dos destaques: GTA IV NPUB30127 e Far Cry 3
     NPUB31188 tem cover/US (200); Black Flag NPUB31386 nao tem
     nenhuma variante. O ID de disco equivalente tem: BLUS31193.
   - libretro-thumbnails por nome simples retorna 404 para os tres
     (nomes reais levam sufixo de regiao e PNGs de ~0,5 MB), por
     isso saiu da cadeia.
   Ordem: cover HTTPS do ID do catalogo -> cover HTTP do mesmo ID
   (arte publica, sem credencial; contorna TLS antigo do PS3 se o
   HTTPS falhar) -> cover HTTPS do ID de disco conhecido dos
   destaques -> cover HTTP do ID de disco. Uma tentativa por vez,
   timeout curto, cache negativo depois. */

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define BOLADAO_COVER_STAGES 6

static inline const char *boladao_cover_language(const char *region)
{
    if (region && !strcmp(region, "USA")) return "US";
    if (region && !strcmp(region, "JPN")) return "JA";
    return "EN";
}

/* ID de disco equivalente, so para os destaques pedidos cujo ID
   digital nao tem capa no GameTDB. Sem inventar mapeamento geral. */
static inline bool boladao_name_contains(const char *name, const char *needle)
{
    const size_t n = strlen(needle);
    for (const char *p = name; *p; ++p)
        if (!strncasecmp(p, needle, n)) return true;
    return false;
}

static inline const char *boladao_cover_disc_id(const char *name,
                                                const char *region)
{
    const bool usa = region && !strcmp(region, "USA");
    if (!name) return NULL;
    if (!strcasecmp(name, "Grand Theft Auto IV"))
        return usa ? "BLUS30127" : "BLES00229";
    if (!strcasecmp(name, "Far Cry 3"))
        return usa ? "BLUS30687" : "BLES01138";
    /* Black Flag so com Assassin no nome: "Black Flag" sozinho nao
       pode casar outro jogo e trazer capa errada (foto 0.5.3). */
    if (boladao_name_contains(name, "Black Flag") &&
        boladao_name_contains(name, "Assassin"))
        return usa ? "BLUS31193" : "BLES01882";
    if (!strcasecmp(name, "Far Cry 4"))
        return usa ? "BLUS31420" : "BLES02011";
    if (!strcasecmp(name, "Far Cry 3: Blood Dragon") ||
        !strcasecmp(name, "Far Cry 3 - Blood Dragon") ||
        !strcasecmp(name, "Far Cry Blood Dragon"))
        return usa ? "NPUB31142" : "NPEB01322";
    return NULL;
}

/* Monta a URL da etapa; false quando a etapa nao existe para o jogo
   (sem ID de disco conhecido) e a cadeia deve parar. */
static inline bool boladao_cover_url_mapped(char *out, size_t capacity,
                                     unsigned stage, const char *name,
                                     const char *title_id,
                                     const char *region, const char *mapped)
{
    if (!out || !capacity || !title_id || !*title_id ||
        stage >= BOLADAO_COVER_STAGES)
        return false;
    /* Etapas: 0 ID catalogo HTTPS idioma da regiao; 1 ID catalogo
       HTTPS US; 2 ID disco HTTPS idioma; 3 ID disco HTTPS US;
       4 ID catalogo HTTP; 5 ID disco HTTP. A variante US cobre
       catalogos EUR cuja capa so existe na pasta US do GameTDB. */
    const char *disc = mapped && *mapped ? mapped : boladao_cover_disc_id(name, region);
    const char *id = (stage == 2 || stage == 3 || stage == 5) ? disc : title_id;
    if (!id || !*id) return false;
    if (id == disc && !strcmp(id, title_id)) return false;
    const char *lang = boladao_cover_language(region);
    if ((stage == 1 || stage == 3) && !strcmp(lang, "US")) return false;
    if (stage == 1 || stage == 3) lang = "US";
    const char *scheme = stage >= 4 ? "http" : "https";
    const int written = snprintf(out, capacity,
                                 "%s://art.gametdb.com/ps3/cover/%s/%s.jpg",
                                 scheme, lang, id);
    return written > 0 && (size_t)written < capacity;
}

static inline bool boladao_cover_url(char *out, size_t capacity,
                                      unsigned stage, const char *name, const char *title_id,
                                      const char *region)
{
    return boladao_cover_url_mapped(out, capacity, stage, name, title_id, region, NULL);
}

static inline bool boladao_cover_next_mapped(char *out, size_t capacity,
                                            unsigned *stage, const char *name,
                                            const char *title_id, const char *region,
                                            const char *mapped)
{
    while (*stage < BOLADAO_COVER_STAGES) {
        if (boladao_cover_url_mapped(out, capacity, *stage, name, title_id, region, mapped))
            return true;
        ++*stage;
    }
    return false;
}

/* Capa de disco exata primeiro: muitos IDs digitais não possuem arte.
   A etapa é posição na cadeia e permanece estável durante retries. */
static inline bool boladao_cover_next_preferred(char *out, size_t capacity,
                                            unsigned *stage, const char *name,
                                            const char *title_id, const char *region,
                                            const char *mapped)
{
    static const unsigned order[] = {2, 3, 0, 1, 5, 4};
    while (*stage < BOLADAO_COVER_STAGES) {
        if (boladao_cover_url_mapped(out, capacity, order[*stage], name, title_id, region, mapped))
            return true;
        ++*stage;
    }
    return false;
}

static inline bool boladao_cover_next(char *out, size_t capacity,
                                      unsigned *stage, const char *name,
                                      const char *title_id, const char *region)
{
    while (*stage < BOLADAO_COVER_STAGES) {
        if (boladao_cover_url(out, capacity, *stage, name, title_id, region))
            return true;
        ++*stage;
    }
    return false;
}

#endif
