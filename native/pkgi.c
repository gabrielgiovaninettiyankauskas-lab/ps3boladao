#include "pkgi.h"
#include "pkg_layout.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <strings.h>
#include <string.h>

enum { MAX_FIELDS = 32, MAX_DATABASE = 24 * 1024 * 1024 };
enum { ID, TYPE, NAME, LICENSE, URL, SIZE, CHECKSUM, PLATFORM, FIELD_COUNT };

typedef struct {
    int separator;
    int map[FIELD_COUNT];
    bool defined; /* veio de dbformat.txt ou cabecalho */
} Format;

typedef struct {
    unsigned accepted, unknown_candidates;
    unsigned rej_format, rej_type, rej_id, rej_name, rej_filtered;
} Stats;

static void default_map(int map[FIELD_COUNT])
{
    const int defaults[FIELD_COUNT] = {0, 1, 2, 4, 5, 6, 7, -1};
    memcpy(map, defaults, sizeof defaults);
}

static char *trim(char *text)
{
    while (*text && isspace((unsigned char)*text)) ++text;
    size_t n = strlen(text);
    while (n && isspace((unsigned char)text[n - 1])) text[--n] = 0;
    if (n >= 2 && text[0] == '"' && text[n - 1] == '"') {
        text[n - 1] = 0;
        ++text;
        while (*text && isspace((unsigned char)*text)) ++text;
        n = strlen(text);
        while (n && isspace((unsigned char)text[n - 1])) text[--n] = 0;
    }
    return text;
}

/* Normaliza um rotulo de coluna: minusculas, so alfanumericos.
   "TITLE ID", "title_id" e "titleid" viram a mesma coisa. */
static void normalize_tag(const char *in, char out[32])
{
    size_t used = 0;
    for (; *in && used < 31; ++in)
        if (isalnum((unsigned char)*in)) out[used++] = (char)tolower((unsigned char)*in);
    out[used] = 0;
}

static int tag_index(const char *field, bool has_name)
{
    char tag[32];
    normalize_tag(field, tag);
    if (!strcmp(tag, "contentid") || !strcmp(tag, "titleid") ||
        !strcmp(tag, "content") || !strcmp(tag, "id")) return ID;
    if (!strcmp(tag, "title")) return has_name ? ID : NAME;
    if (!strcmp(tag, "platform") || !strcmp(tag, "console") ||
        !strcmp(tag, "system")) return PLATFORM;
    if (!strcmp(tag, "type") || !strcmp(tag, "category") ||
        !strcmp(tag, "contenttype")) return TYPE;
    if (!strcmp(tag, "name") || !strcmp(tag, "gamename") ||
        !strcmp(tag, "game")) return NAME;
    if (!strcmp(tag, "rap") || !strcmp(tag, "license") ||
        !strcmp(tag, "licence")) return LICENSE;
    if (!strcmp(tag, "url") || !strcmp(tag, "link") ||
        !strcmp(tag, "download") || !strcmp(tag, "pkgurl")) return URL;
    if (!strcmp(tag, "size") || !strcmp(tag, "filesize") ||
        !strcmp(tag, "bytes")) return SIZE;
    if (!strcmp(tag, "checksum") || !strcmp(tag, "sha256") ||
        !strcmp(tag, "hash")) return CHECKSUM;
    return -1;
}

static unsigned split(char *line, int delimiter, char *fields[MAX_FIELDS])
{
    unsigned count = 0;
    for (;;) {
        if (count == MAX_FIELDS) return 0;
        char *read = line, *write = line;
        fields[count] = write;
        if (*read == '"') {
            ++read;
            while (*read) {
                if (*read == '"') {
                    if (read[1] != '"') break;
                    ++read;
                }
                *write++ = *read++;
            }
            if (*read != '"') { /* aspas nao fechadas: trata como texto comum */
                read = line;
                write = line;
                read += strcspn(read, (char[]){(char)delimiter, 0});
                write = read;
            } else {
                ++read;
                while (*read && *read != delimiter && isspace((unsigned char)*read)) ++read;
            }
        } else {
            read += strcspn(read, (char[]){(char)delimiter, 0});
            write = read;
        }
        if (*read && *read != delimiter) return 0;
        const bool more = *read != 0;
        *write = 0;
        fields[count] = trim(fields[count]);
        ++count;
        if (!more) return count;
        line = read + 1;
    }
}

static bool map_from_fields(char **fields, unsigned count, int map[FIELD_COUNT])
{
    bool has_name = false;
    for (unsigned j = 0; j < count; ++j) {
        char tag[32];
        normalize_tag(fields[j], tag);
        if (!strcmp(tag, "name") || !strcmp(tag, "gamename")) has_name = true;
    }
    unsigned matched = 0;
    for (unsigned i = 0; i < FIELD_COUNT; ++i) map[i] = -1;
    for (unsigned j = 0; j < count; ++j) {
        const int index = tag_index(fields[j], has_name);
        if (index >= 0 && map[index] < 0) { map[index] = (int)j; ++matched; }
    }
    return matched >= 2 && (map[NAME] >= 0 || map[ID] >= 0);
}

/* Le dbformat.txt de forma tolerante: BOM, espacos, rotulos alternativos
   e formatos sem contentid (o PKGi aceita e gera id ficticio; nos
   aproveitamos TITLE ID quando houver). */
static bool read_dbformat(const char *directory, Format *format)
{
    char path[256], line[512], definition[1024];
    snprintf(path, sizeof path, "%s/dbformat.txt", directory);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool read = fgets(line, sizeof line, f) != NULL &&
                fgets(definition, sizeof definition, f) != NULL;
    fclose(f);
    if (!read) return false;
    char *start = line;
    if ((unsigned char)start[0] == 0xEF && (unsigned char)start[1] == 0xBB &&
        (unsigned char)start[2] == 0xBF) start += 3;
    start = trim(start);
    if (strlen(start) != 1 || (!ispunct((unsigned char)start[0]) && start[0] != '\t'))
        return false;
    definition[strcspn(definition, "\r\n")] = 0;
    char *fields[MAX_FIELDS];
    const unsigned count = split(definition, start[0], fields);
    if (!count || !map_from_fields(fields, count, format->map)) return false;
    format->separator = start[0];
    format->defined = true;
    return true;
}

static bool is_content_id(const char *id)
{
    if (strlen(id) != 36 || id[6] != '-' || id[16] != '_') return false;
    for (unsigned i = 0; i < 36; ++i) {
        if (i == 6 || i == 16 || i == 19) continue;
        if (!isalnum((unsigned char)id[i])) return false;
    }
    return id[19] == '-';
}

static bool is_title_id(const char *id)
{
    if (strlen(id) != 9) return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!isalpha((unsigned char)id[i])) return false;
    for (unsigned i = 4; i < 9; ++i)
        if (!isdigit((unsigned char)id[i])) return false;
    return true;
}

static const char *field(char **fields, unsigned count, int index)
{
    return index >= 0 && (unsigned)index < count ? fields[index] : "";
}

enum TypeClass { TYPE_GAME, TYPE_UNKNOWN, TYPE_OTHER };

static enum TypeClass classify_type(const char *type)
{
    if (!*type || !strcmp(type, "0") || !strcasecmp(type, "unknown"))
        return TYPE_UNKNOWN;
    if (!strcmp(type, "1") || !strcasecmp(type, "game") ||
        !strcasecmp(type, "games") || !strcasecmp(type, "jogo") ||
        !strcasecmp(type, "jogos")) return TYPE_GAME;
    return TYPE_OTHER;
}


/* --- Vitrine: so jogo de PS3 que funciona ------------------------- */
/* Normaliza para comparacao: minusculas, pontuacao vira espaco. */
static void normalize_words(const char *in, char *out, size_t capacity)
{
    size_t used = 0;
    bool gap = true;
    for (const unsigned char *p = (const unsigned char *)in; *p && used + 1 < capacity; ++p) {
        if (isalnum(*p)) {
            if (gap && used) out[used++] = ' ';
            gap = false;
            if (used + 1 < capacity) out[used++] = (char)tolower(*p);
        } else gap = true;
    }
    out[used] = 0;
}

static bool has_word(const char *normalized, const char *word)
{
    const size_t n = strlen(word);
    for (const char *p = normalized; (p = strstr(p, word)); ++p)
        if ((p == normalized || p[-1] == ' ') &&
            (p[n] == 0 || p[n] == ' ')) return true;
    return false;
}

unsigned pkgi_language(const char *name, const char *region)
{
    char norm[160];
    normalize_words(name ? name : "", norm, sizeof norm);
    static const char *const pt[] = {
        "portugues", "portuguese", "brazil", "brasil", "dublado",
        "legendado", "pt br", "ptbr", "portugues brasil"
    };
    for (unsigned i = 0; i < sizeof pt / sizeof *pt; ++i)
        if (has_word(norm, pt[i]) || strstr(norm, pt[i])) return PKGI_LANG_PT;
    static const char *const other[] = {
        "espanol", "spanish", "castellano", "francais", "french",
        "deutsch", "german", "italiano", "italian", "japanese",
        "japones", "korean", "coreano", "chinese", "chines",
        "russian", "russo", "nederlands", "polski", "turkce"
    };
    for (unsigned i = 0; i < sizeof other / sizeof *other; ++i)
        if (has_word(norm, other[i])) return PKGI_LANG_OTHER;
    if (region && (!strcmp(region, "JPN") || !strcmp(region, "ASI")))
        return PKGI_LANG_OTHER;
    return PKGI_LANG_EN;
}

static bool non_game_name(const char *name)
{
    char norm[128];
    normalize_words(name, norm, sizeof norm);
    static const char *const words[] = {
        "demo", "trial", "psp", "dlc", "theme",
        "tema", "avatar", "update", "addon", "add on", "season pass",
        "beta", "teaser",
        "trailer", "wallpaper", "soundtrack", "manual"
    };
    for (unsigned i = 0; i < sizeof words / sizeof *words; ++i)
        if (has_word(norm, words[i])) return true;
    return false;
}

/* Marcadores explícitos; na falta deles, usa categoria digital documentada. */
static unsigned platform_marker(const char *name)
{
    char norm[160];
    normalize_words(name, norm, sizeof norm);
    unsigned mask = 0;
    if (has_word(norm, "ps1") || has_word(norm, "psx") ||
        has_word(norm, "psone") || has_word(norm, "ps one") ||
        has_word(norm, "playstation 1")) mask |= 1;
    if (has_word(norm, "ps2") || has_word(norm, "playstation 2")) mask |= 2;
    if (has_word(norm, "ps3") || has_word(norm, "playstation 3")) mask |= 4;
    return mask == 1 ? PKGI_PS1 : mask == 2 ? PKGI_PS2 : mask == 4 ? PKGI_PS3 : mask ? 255 : 0;
}

bool pkgi_name_excluded(const char *name)
{
    const unsigned p = platform_marker(name);
    return non_game_name(name) || (p && p != PKGI_PS3);
}

int pkgi_highlight_rank(const char *name)
{
    char norm[128];
    normalize_words(name, norm, sizeof norm);
    if (pkgi_name_excluded(name)) return -1;
    /* Ordem pedida pelo usuario na pagina inicial: GTA IV, Far Cry 3,
       Assassin's Creed Black Flag, GTA V; Blood Dragon so depois dos
       pedidos (antes ele casava o prefixo "far cry 3" e tomava o lugar
       do Black Flag na foto fisica da 0.5.1). Variantes de nome reais
       de catalogo: com/sem apostrofo, IV ou 4. */
    static const struct { const char *pattern; int rank; } highlights[] = {
        { "far cry 3 blood dragon", 4 }, { "far cry blood dragon", 4 },
        { "grand theft auto iv", 0 }, { "grand theft auto 4", 0 },
        { "far cry 3", 1 },
        { "assassin s creed iv black flag", 2 },
        { "assassin s creed 4 black flag", 2 },
        { "assassins creed iv black flag", 2 },
        { "assassins creed 4 black flag", 2 },
        { "assassin creed iv black flag", 2 },
        { "assassin s creed black flag", 2 },
        { "assassins creed black flag", 2 },
        { "ac iv black flag", 2 }, { "ac 4 black flag", 2 },
        { "grand theft auto v", 3 }, { "grand theft auto 5", 3 },
        { "far cry 4", 5 }, { "far cry 2", 6 }, { "far cry", 7 },
        { "red dead redemption", 8 }, { "the last of us", 9 },
        { "uncharted 3", 10 }, { "uncharted 2", 11 }, { "uncharted", 12 },
        { "god of war iii", 13 }, { "god of war ascension", 14 },
        { "god of war", 15 },
        { "assassin s creed iv", 16 }, { "assassin s creed iii", 17 },
        { "assassin s creed ii", 18 }, { "assassin s creed", 19 },
        { "assassins creed", 19 },
        { "call of duty black ops ii", 20 }, { "call of duty black ops", 21 },
        { "minecraft", 22 }, { "fifa 14", 23 },
        { "gran turismo 6", 24 }, { "gran turismo 5", 25 },
        { "metal gear solid v", 26 }, { "metal gear solid 4", 27 },
        { "resident evil 6", 28 }, { "resident evil 5", 29 },
        { "batman arkham city", 30 }, { "skyrim", 31 },
        { "the elder scrolls v", 32 }, { "need for speed", 33 },
        { "mortal kombat", 34 }, { "injustice", 35 },
        { "tomb raider", 36 }, { "bioshock infinite", 37 },
        { "portal 2", 38 }
    };
    for (unsigned i = 0; i < sizeof highlights / sizeof *highlights; ++i) {
        const size_t n = strlen(highlights[i].pattern);
        if (!strncmp(norm, highlights[i].pattern, n) &&
            (norm[n] == 0 || norm[n] == ' ')) return highlights[i].rank;
    }
    return -1;
}

static bool looks_like_url(const char *text)
{
    return !strncasecmp(text, "http://", 7) || !strncasecmp(text, "https://", 8);
}

static bool looks_like_hex(const char *text, size_t length)
{
    if (strlen(text) != length) return false;
    for (size_t i = 0; i < length; ++i)
        if (!isxdigit((unsigned char)text[i])) return false;
    return true;
}

static bool game_row(char **fields, unsigned count, const Format *format,
                     bool game_file, bool accept_unknown, unsigned file_platform,
                     PkgiGame *game, Stats *stats)
{
    if (count < 2) { ++stats->rej_format; return false; }

    /* Tipo: coluna mapeada ou, sem mapa, qualquer campo reconhecivel. */
    const char *type = field(fields, count, format->map[TYPE]);
    enum TypeClass kind;
    if (format->map[TYPE] >= 0) {
        kind = classify_type(type);
    } else {
        kind = TYPE_UNKNOWN;
        for (unsigned i = 0; i < count; ++i) {
            const char *value = fields[i];
            if ((strlen(value) == 1 && value[0] >= '0' && value[0] <= '9') ||
                !strcasecmp(value, "game") || !strcasecmp(value, "games") ||
                !strcasecmp(value, "dlc") || !strcasecmp(value, "theme") ||
                !strcasecmp(value, "demo") || !strcasecmp(value, "update")) {
                kind = classify_type(value);
                if (!strcasecmp(value, "dlc") || !strcasecmp(value, "theme") ||
                    !strcasecmp(value, "demo") || !strcasecmp(value, "update"))
                    kind = TYPE_OTHER;
                break;
            }
        }
    }
    if (kind == TYPE_OTHER || (kind == TYPE_UNKNOWN && !game_file && !accept_unknown)) {
        if (kind == TYPE_UNKNOWN) ++stats->unknown_candidates;
        ++stats->rej_type;
        return false;
    }

    /* Identidade: contentid completo, ou TITLE ID, em qualquer coluna. */
    const char *id = field(fields, count, format->map[ID]);
    char title_id[10] = "";
    char region[4] = "ALL";
    if (is_content_id(id)) {
        memcpy(title_id, id + 7, 9);
        if (!strncasecmp(id, "UP", 2)) strcpy(region, "USA");
        else if (!strncasecmp(id, "EP", 2)) strcpy(region, "EUR");
        else if (!strncasecmp(id, "JP", 2)) strcpy(region, "JPN");
    } else if (is_title_id(id)) {
        strcpy(title_id, id);
    } else {
        for (unsigned i = 0; i < count && !*title_id; ++i)
            if (is_content_id(fields[i])) {
                memcpy(title_id, fields[i] + 7, 9);
                if (!strncasecmp(fields[i], "UP", 2)) strcpy(region, "USA");
                else if (!strncasecmp(fields[i], "EP", 2)) strcpy(region, "EUR");
                else if (!strncasecmp(fields[i], "JP", 2)) strcpy(region, "JPN");
            }
        for (unsigned i = 0; i < count && !*title_id; ++i)
            if (is_title_id(fields[i])) strcpy(title_id, fields[i]);
    }
    if (!*title_id) { ++stats->rej_id; return false; }
    for (unsigned i = 0; i < 9; ++i)
        title_id[i] = (char)toupper((unsigned char)title_id[i]);
    if (!strcmp(title_id, "BOLD00001")) { ++stats->rej_id; return false; }
    /* TITLE ID de demo PSN: NPxB9xxxx/NPxA9xxxx (ex.: NPEB90016). */
    if (title_id[0] == 'N' && title_id[1] == 'P' && title_id[4] == '9') {
        ++stats->rej_filtered; return false;
    }
    if (!strcmp(region, "ALL")) {
        if (!strncmp(title_id, "NPU", 3) || !strncmp(title_id, "BLUS", 4) ||
            !strncmp(title_id, "BCUS", 4) || !strncmp(title_id, "NPUB", 4))
            strcpy(region, "USA");
        else if (!strncmp(title_id, "NPE", 3) || !strncmp(title_id, "BLES", 4) ||
                 !strncmp(title_id, "BCES", 4)) strcpy(region, "EUR");
        else if (!strncmp(title_id, "NPJ", 3) || !strncmp(title_id, "BLJM", 4) ||
                 !strncmp(title_id, "BLJS", 4) || !strncmp(title_id, "BCJS", 4))
            strcpy(region, "JPN");
        else if (!strncmp(title_id, "NPH", 3) || !strncmp(title_id, "BLAS", 4))
            strcpy(region, "ASI");
    }

    /* Nome: coluna mapeada ou campo de texto mais plausivel. */
    const char *name = field(fields, count, format->map[NAME]);
    if (!*name || is_content_id(name) || is_title_id(name) || looks_like_url(name)) {
        name = "";
        size_t best = 0;
        for (unsigned i = 0; i < count; ++i) {
            const char *value = fields[i];
            const size_t n = strlen(value);
            if (n < 2 || n > 99 || n <= best) continue;
            if (is_content_id(value) || is_title_id(value) || looks_like_url(value) ||
                looks_like_hex(value, 32) || looks_like_hex(value, 64)) continue;
            bool letter = false, digit_only = true;
            for (size_t j = 0; j < n; ++j) {
                if (isalpha((unsigned char)value[j])) letter = true;
                if (!isdigit((unsigned char)value[j])) digit_only = false;
            }
            if (!letter || digit_only) continue;
            if (classify_type(value) == TYPE_GAME && n <= 5) continue;
            name = value;
            best = n;
        }
    }
    if (!*name) { ++stats->rej_name; return false; }
    if (non_game_name(name)) { ++stats->rej_filtered; return false; }
    const char *platform_field = field(fields, count, format->map[PLATFORM]);
    unsigned platform = platform_marker(platform_field);
    if (!strcmp(platform_field, "1")) platform = PKGI_PS1;
    if (!strcmp(platform_field, "2")) platform = PKGI_PS2;
    if (!strcmp(platform_field, "3")) platform = PKGI_PS3;
    const unsigned named_platform = platform_marker(name);
    if ((*platform_field && !platform) || platform == 255 || named_platform == 255 ||
        (platform && named_platform && platform != named_platform) ||
        (file_platform && ((platform && platform != file_platform) ||
                           (named_platform && named_platform != file_platform)))) {
        ++stats->rej_filtered; return false;
    }
    /* NP?C/NP?D são clássicos PS2; NP?E/F/I/J são clássicos PS1.
       O identificador só classifica a plataforma, nunca comprova instalação.
       Fonte: PS3 Developer Wiki, TITLE ID for Digital Media. */
    unsigned id_platform = 0;
    if (title_id[0] == 'N' && title_id[1] == 'P' && strchr("AEHJKU", title_id[2])) {
        if (strchr("CD", title_id[3])) id_platform = PKGI_PS2;
        else if (strchr("EFIJ", title_id[3])) id_platform = PKGI_PS1;
    }
    platform = file_platform ? file_platform : platform ? platform :
               named_platform ? named_platform : id_platform ? id_platform : PKGI_PS3;

    *game = (PkgiGame){0};
    game->platform = (unsigned char)platform;
    strcpy(game->id, title_id);
    snprintf(game->name, sizeof game->name, "%.99s", name);
    {
        /* Sufixos de estado que algumas listas embutem no nome. */
        static const char *const state[] = {
            " - Missing RAP?", " - Missing RAP", " - RAP not Required",
            " - RAP Not Required", " (Missing RAP)"
        };
        for (unsigned i = 0; i < sizeof state / sizeof *state; ++i) {
            const size_t total_len = strlen(game->name), n = strlen(state[i]);
            if (total_len > n && !strcasecmp(game->name + total_len - n, state[i])) {
                /* A ausencia do RAP por si so nao prova que o jogo seja livre.
                   So aceitamos a indicacao explicita e sem campo contraditorio. */
                if (!strcasecmp(state[i], " - RAP not Required") &&
                    format->map[LICENSE] >= 0 &&
                    (unsigned)format->map[LICENSE] < count &&
                    !*field(fields, count, format->map[LICENSE]))
                    game->no_rap_declared = true;
                game->name[total_len - n] = 0;
                break;
            }
        }
    }
    strcpy(game->region, region);
    game->lang = (unsigned char)pkgi_language(game->name, region);
    memcpy(game->local_id, "pkgi-", 5);
    for (unsigned i = 0; i < 9; ++i)
        game->local_id[i + 5] = (char)tolower((unsigned char)game->id[i]);

    const char *url = field(fields, count, format->map[URL]);
    if (!looks_like_url(url)) {
        url = "";
        for (unsigned i = 0; i < count; ++i)
            if (looks_like_url(fields[i])) { url = fields[i]; break; }
    }
    /* O catálogo informa onde o pacote está. A transferência do PKG
       não lê, importa nem gera arquivos de ativação. */
    if (library_https(url) || library_psn_http(url))
        strcpy(game->url, url);
    {
        /* Tamanho/checksum sao exibicao: valem mesmo sem fila. */
        const char *size = field(fields, count, format->map[SIZE]);
        char digits[24];
        size_t used = 0;
        for (const char *p = size; *p && used < sizeof digits - 1; ++p)
            if (isdigit((unsigned char)*p)) digits[used++] = *p;
        digits[used] = 0;
        if (used) {
            errno = 0;
            const uint64_t value = strtoull(digits, NULL, 10);
            if (!errno && value >= 128 && value <= PKG_SIZE_LIMIT) game->bytes = value;
        }
        const char *digest = field(fields, count, format->map[CHECKSUM]);
        if (looks_like_hex(digest, 64)) {
            for (unsigned i = 0; i < 64; ++i)
                game->sha256[i] = (char)tolower((unsigned char)digest[i]);
        }
    }

    size_t length = strlen(game->name);
    /* Sufixos de regiao/idioma fora da chave: versoes do mesmo jogo
       agrupam para a tela de versoes PT/EN (0.5.4). */
    const char *suffixes[] = {" (USA)", " (EUR)", " (EUROPE)", " (US)", " (JPN)", " (JAPAN)",
                              " [USA]", " [EUR]", " [JPN]", " (BRAZIL)",
                              " (PORTUGUES)", " (PORTUGUESE)", " (ESPANOL)",
                              " (SPANISH)", " (FRANCAIS)", " (DEUTSCH)",
                              " (ITALIANO)", " ESPANOL", " PORTUGUES",
                              " LEGENDADO", " DUBLADO", " (PT-BR)", " PT-BR",
                              " (PS1)", " (PSX)", " (PS2)", " (PS3)", " (PSONE)",
                              " [PS1]", " [PSX]", " [PS2]", " [PS3]"};
    for (bool again = true; again;) {
        again = false;
        for (unsigned i = 0; i < sizeof suffixes / sizeof *suffixes; ++i) {
            const size_t n = strlen(suffixes[i]);
            if (length > n && !strncasecmp(game->name + length - n, suffixes[i], n)) {
                length -= n;
                again = true;
                break;
            }
        }
    }
    size_t used = 0;
    bool gap = false;
    for (size_t i = 0; i < length && used < sizeof game->key - 1; ++i) {
        const unsigned char c = (unsigned char)game->name[i];
        if (isspace(c)) { gap = used != 0; continue; }
        if (gap) game->key[used++] = ' ';
        gap = false;
        game->key[used++] = (char)tolower(c);
    }
    game->key[used] = 0;
    if (!used) { ++stats->rej_name; return false; }
    ++stats->accepted;
    return true;
}

/* Mascara URL e hex longo (RAP/checksum) de uma linha de exemplo. */
static void masked_sample(const char *line, char out[110])
{
    size_t used = 0;
    const char *p = line;
    while (*p && used < 100) {
        if (!strncasecmp(p, "http://", 7) || !strncasecmp(p, "https://", 8)) {
            const char *mask = "https://...";
            while (*mask && used < 100) out[used++] = *mask++;
            while (*p && !isspace((unsigned char)*p) && *p != ',' && *p != ';' &&
                   *p != '|' && *p != '\t') ++p;
            continue;
        }
        if (isxdigit((unsigned char)*p)) {
            const char *q = p;
            while (isxdigit((unsigned char)*q)) ++q;
            if (q - p >= 16) {
                const char *mask = "[hex]";
                while (*mask && used < 100) out[used++] = *mask++;
                p = q;
                continue;
            }
        }
        if (*p != '\r' && *p != '\n') out[used++] = *p;
        ++p;
    }
    out[used] = 0;
}

static bool is_header(char **fields, unsigned count)
{
    unsigned matched = 0;
    for (unsigned i = 0; i < count; ++i)
        if (tag_index(fields[i], true) >= 0) ++matched;
    return matched >= 2;
}

/* Analisa uma copia mutavel do arquivo inteiro. */
static unsigned parse_copy(char *copy, const Format *base, bool game_file,
                           bool accept_unknown, unsigned file_platform, PkgiGame *games, unsigned room,
                           Stats *stats, unsigned *rows, char sample[110])
{
    Format format = *base;
    unsigned total = 0;
    bool first = true;
    char *cursor = copy;
    if ((unsigned char)cursor[0] == 0xEF && (unsigned char)cursor[1] == 0xBB &&
        (unsigned char)cursor[2] == 0xBF) cursor += 3;
    while (*cursor) {
        char *line = cursor;
        char *newline = strchr(cursor, '\n');
        if (newline) { *newline = 0; cursor = newline + 1; }
        else cursor += strlen(cursor);
        const size_t n = strlen(line);
        if (n && line[n - 1] == '\r') line[n - 1] = 0;
        if (!*trim(line)) continue;
        if (rows) ++*rows;
        char raw[256];
        snprintf(raw, sizeof raw, "%s", line);
        char *fields[MAX_FIELDS];
        const unsigned count = split(line, format.separator, fields);
        if (first) {
            first = false;
            if (count && is_header(fields, count)) {
                if (!format.defined) {
                    int map[FIELD_COUNT];
                    if (map_from_fields(fields, count, map)) {
                        memcpy(format.map, map, sizeof map);
                        format.defined = true;
                    }
                }
                continue;
            }
        }
        if (sample && !*sample) masked_sample(raw, sample);
        if (total >= room) break;
        if (count && game_row(fields, count, &format, game_file, accept_unknown, file_platform,
                              &games[total], stats)) ++total;
        else if (!count) ++stats->rej_format;
    }
    return total;
}

static int detect_separator(const char *content)
{
    const int candidates[] = {',', ';', '|', '\t'};
    int best = ',';
    unsigned best_score = 0;
    for (unsigned c = 0; c < sizeof candidates / sizeof *candidates; ++c) {
        unsigned score = 0, lines = 0;
        bool quoted = false;
        unsigned in_line = 0;
        for (const char *p = content; *p && lines < 60; ++p) {
            if (*p == '"') quoted = !quoted;
            else if (*p == '\n') {
                if (in_line >= 2) ++score;
                in_line = 0;
                ++lines;
            } else if (!quoted && *p == candidates[c]) ++in_line;
        }
        if (score > best_score) { best_score = score; best = candidates[c]; }
    }
    return best;
}

static char *read_whole(const char *path, unsigned long *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END)) { fclose(file); return NULL; }
    const long length = ftell(file);
    if (length <= 0 || length > MAX_DATABASE || fseek(file, 0, SEEK_SET)) {
        fclose(file);
        return NULL;
    }
    char *content = malloc((size_t)length + 1);
    if (!content) { fclose(file); return NULL; }
    const size_t got = fread(content, 1, (size_t)length, file);
    fclose(file);
    content[got] = 0;
    if (size) *size = (unsigned long)got;
    return content;
}

static int preference(const PkgiGame *a, const PkgiGame *b)
{
    /* Melhor versao: instalavel em portugues, instalavel em ingles,
       portugues (exige licenca), ingles, outra lingua por ultimo. */
    if (pkgi_no_rap_candidate(a) != pkgi_no_rap_candidate(b))
        return pkgi_no_rap_candidate(a) ? -1 : 1;
    const int rank_a = *a->url ? (a->lang == PKGI_LANG_PT ? 0 :
                                  a->lang == PKGI_LANG_EN ? 1 : 2)
                               : (a->lang == PKGI_LANG_PT ? 3 :
                                  a->lang == PKGI_LANG_EN ? 4 : 5);
    const int rank_b = *b->url ? (b->lang == PKGI_LANG_PT ? 0 :
                                  b->lang == PKGI_LANG_EN ? 1 : 2)
                               : (b->lang == PKGI_LANG_PT ? 3 :
                                  b->lang == PKGI_LANG_EN ? 4 : 5);
    if (rank_a != rank_b) return rank_a < rank_b ? -1 : 1;
    if (!!*a->sha256 != !!*b->sha256) return *a->sha256 ? -1 : 1;
    if (!strcmp(a->region, "USA") != !strcmp(b->region, "USA"))
        return !strcmp(a->region, "USA") ? -1 : 1;
    const int id = strcmp(a->id, b->id);
    if (id) return id;
    const int name = strcmp(a->name, b->name);
    return name ? name : strcmp(a->url, b->url);
}

static int by_id(const void *left, const void *right)
{
    const PkgiGame *a = left, *b = right;
    const int order = strcmp(a->id, b->id);
    return order ? order : preference(a, b);
}

static int by_name(const void *left, const void *right)
{
    const PkgiGame *a = left, *b = right;
    const int order = a->platform != b->platform ? (int)a->platform - b->platform : strcmp(a->key, b->key);
    return order ? order : preference(a, b);
}

static PkgiGame *variant_store;
static unsigned variant_total;

unsigned pkgi_variant_count(void) { return variant_total; }
const PkgiGame *pkgi_variant(unsigned index)
{
    return index < variant_total ? &variant_store[index] : NULL;
}

unsigned pkgi_read(const char *directory, PkgiGame games[PKGI_LIMIT], bool *truncated)
{
    return pkgi_read_diag(directory, games, truncated, NULL);
}

unsigned pkgi_read_diag(const char *directory, PkgiGame games[PKGI_LIMIT],
                        bool *truncated, PkgiDiag *diag)
{
    *truncated = false;
    if (diag) *diag = (PkgiDiag){0};
    Format dbformat = {0};
    const bool have_dbformat = read_dbformat(directory, &dbformat);
    if (diag) diag->format_ok = true;
    Stats total_stats = {0};
    unsigned total = 0;

    static const char *const filenames[] = {"pkgi_games.txt", "pkgi.txt", "pkgi_ps1.txt", "pkgi_ps2.txt", "pkgi_ps3.txt"};
    for (unsigned source = 0; source < sizeof filenames / sizeof *filenames; ++source) {
        char path[256];
        snprintf(path, sizeof path, "%s/%s", directory,
                 filenames[source]);
        unsigned long size = 0;
        char *content = read_whole(path, &size);
        if (!content) continue;
        if (diag) {
            diag->files |= 1u << source;
            diag->bytes += size;
        }
        /* Tentativas em ordem: dbformat, delimitador detectado, demais
           delimitadores; por ultimo, aceitar type 0/desconhecido quando
           nenhum jogo tipo 1 existe no arquivo. */
        const int detected = detect_separator(content);
        const int all[] = {',', ';', '|', '\t'};
        Format attempts[6];
        unsigned attempt_count = 0;
        if (have_dbformat) attempts[attempt_count++] = dbformat;
        {
            Format detected_format = {detected, {0}, false};
            default_map(detected_format.map);
            if (!have_dbformat || dbformat.separator != detected)
                attempts[attempt_count++] = detected_format;
        }
        for (unsigned i = 0; i < sizeof all / sizeof *all; ++i) {
            if (all[i] == detected) continue;
            if (have_dbformat && dbformat.separator == all[i]) continue;
            Format extra = {all[i], {0}, false};
            default_map(extra.map);
            attempts[attempt_count++] = extra;
        }

        unsigned accepted = 0;
        Stats best_stats = {0};
        unsigned best_rows = 0;
        char best_sample[110] = "";
        for (unsigned pass = 0; pass < 2 && !accepted; ++pass) {
            for (unsigned a = 0; a < attempt_count && !accepted; ++a) {
                char *copy = malloc(strlen(content) + 1);
                if (!copy) break;
                strcpy(copy, content);
                Stats stats = {0};
                unsigned rows = 0;
                char sample[110] = "";
                const unsigned room = PKGI_LIMIT - total;
                accepted = parse_copy(copy, &attempts[a], source != 1,
                                      pass == 1, source >= 2 ? source - 1 : 0, games + total, room,
                                      &stats, &rows, sample);
                free(copy);
                if (accepted || a == 0) {
                    best_stats = stats;
                    best_rows = rows;
                    strcpy(best_sample, sample);
                }
                if (accepted && pass == 1 && diag) diag->unknown_accepted = true;
            }
        }
        if (diag) {
            diag->rows += best_rows;
            if (!*diag->sample && *best_sample) strcpy(diag->sample, best_sample);
        }
        total_stats.rej_format += best_stats.rej_format;
        total_stats.rej_type += best_stats.rej_type;
        total_stats.rej_id += best_stats.rej_id;
        total_stats.rej_name += best_stats.rej_name;
        total_stats.rej_filtered += best_stats.rej_filtered;
        total += accepted;
        if (total >= PKGI_LIMIT) *truncated = true;
        free(content);
        if (total >= PKGI_LIMIT) break;
    }

    if (diag) {
        diag->before_dedup = total;
        diag->rej_format = total_stats.rej_format;
        diag->rej_type = total_stats.rej_type;
        diag->rej_id = total_stats.rej_id;
        diag->rej_name = total_stats.rej_name;
        diag->rej_filtered = total_stats.rej_filtered;
        if (!total && diag->rows) {
            const char *reason = "formato nao reconhecido";
            unsigned dominant = total_stats.rej_format;
            if (total_stats.rej_type > dominant) {
                dominant = total_stats.rej_type;
                reason = "tipo nao e jogo (type diferente de 1)";
            }
            if (total_stats.rej_id > dominant) {
                dominant = total_stats.rej_id;
                reason = "sem contentid/TITLE ID valido";
            }
            if (total_stats.rej_name > dominant)
                reason = "sem nome de jogo";
            snprintf(diag->reason, sizeof diag->reason,
                     "%u linhas, 0 aceitas: %s", diag->rows, reason);
        }
    }
    /* Retem todas as variantes (antes da dedup) para a tela do jogo. */
    free(variant_store);
    variant_store = NULL;
    variant_total = 0;
    if (total) {
        variant_store = malloc(total * sizeof *variant_store);
        if (variant_store) {
            memcpy(variant_store, games, total * sizeof *variant_store);
            variant_total = total;
        }
    }
    qsort(games, total, sizeof *games, by_id);
    unsigned kept = 0;
    for (unsigned i = 0; i < total; ++i)
        if (!i || strcmp(games[i - 1].id, games[i].id)) games[kept++] = games[i];
    qsort(games, kept, sizeof *games, by_name);
    total = 0;
    for (unsigned i = 0; i < kept; ++i)
        if (!i || games[i - 1].platform != games[i].platform || strcmp(games[i - 1].key, games[i].key)) games[total++] = games[i];
    if (diag) {
        diag->installable = 0;
        for (unsigned i = 0; i < total; ++i)
            if (*games[i].url) ++diag->installable;
    }
    return total;
}
