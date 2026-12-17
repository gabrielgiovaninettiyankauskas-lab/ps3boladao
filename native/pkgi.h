#ifndef BOLADAO_PKGI_H
#define BOLADAO_PKGI_H
#include <stdint.h>
#include "library.h"

#define PKGI_LIMIT 8192
/* Idioma da versao (0.5.4): a tela do jogo mostra so portugues
   (legendado/dublado) ou ingles; outra lingua nem aparece. */
enum { PKGI_LANG_EN = 0, PKGI_LANG_PT = 1, PKGI_LANG_OTHER = 2 };
enum { PKGI_PS1 = 1, PKGI_PS2 = 2, PKGI_PS3 = 3 };
typedef struct {
    char id[10], name[100], url[LIBRARY_URL], sha256[65], region[4], key[100], local_id[20];
    uint64_t bytes;
    unsigned char platform; /* PKGI_PS1/2/3 */
    unsigned char lang; /* PKGI_LANG_* */
    bool no_rap_declared; /* aviso explicito da lista; nao comprova licenca */
} PkgiGame;

static inline bool pkgi_no_rap_candidate(const PkgiGame *g)
{
    return g && g->no_rap_declared && *g->url;
}

typedef struct {
    unsigned files;        /* bits: games, geral, ps1, ps2, ps3 */
    unsigned rows;         /* linhas lidas nos arquivos encontrados */
    unsigned before_dedup; /* jogos validos antes da deduplicacao */
    unsigned long bytes;   /* tamanho somado dos arquivos lidos */
    bool format_ok;        /* dbformat.txt legivel ou padrao assumido */
    unsigned rej_format, rej_type, rej_id, rej_name, rej_filtered; /* motivos */
    unsigned installable; /* apos dedup: URL compatível disponível */
    bool unknown_accepted; /* type 0 aceito por nao haver tipo 1 */
    char reason[72];       /* motivo dominante quando 0 jogos */
    char sample[110];      /* primeira linha mascarada, sem URL/chave */
} PkgiDiag;
/* Vitrine "so jogo que funciona": demo/trial/PSX/PS2/PSP/DLC/tema/
   avatar/update pelo nome (o type nem sempre identifica demo). */
bool pkgi_name_excluded(const char *name);
/* Destaques da abertura (Far Cry, GTA IV/V, grandes franquias):
   -1 = comum; menor = mais na frente. So ordena o que existe. */
int pkgi_highlight_rank(const char *name);
unsigned pkgi_read(const char *directory, PkgiGame games[PKGI_LIMIT], bool *truncated);
/* Variantes antes da deduplicacao (mesma chave = mesmo jogo em outra
   regiao/idioma), retidas da ultima leitura para a tela do jogo
   listar as versoes PT/EN e baixar a melhor instalavel. */
unsigned pkgi_variant_count(void);
const PkgiGame *pkgi_variant(unsigned index);
/* Classifica o idioma pelo nome/regiao da linha do catalogo. */
unsigned pkgi_language(const char *name, const char *region);
unsigned pkgi_read_diag(const char *directory, PkgiGame games[PKGI_LIMIT],
                        bool *truncated, PkgiDiag *diag);
#endif
