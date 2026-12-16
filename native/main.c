#include "transfer.h"
#include "library.h"
#include "pkgi.h"
#include "artwork.h"
#include "boot_progress.h"
#include <cell/sysutil_oskdialog.h>
#include <sys/memory.h>
#include <tiny3d.h>
#include <libfont.h>
#include <io/pad.h>
#include <cell/sysutil.h>
#include <sys/process.h>
#include <sys/stat.h>
#include <ctype.h>
#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <stdarg.h>
#include <unistd.h>

/* 1 MiB de stack para a thread principal: as telas usam buffers locais
   grandes e a inicialização roda nela, em etapas, sem thread auxiliar. */
SYS_PROCESS_PARAM(1001, 0x100000);

static const Game bundled[] = {
#include "catalog.h"
};
static const struct { const char *id, *name; } commercial[] = {
#include "commercial.h"
};
#define COMMERCIAL_COUNT (sizeof commercial / sizeof commercial[0])
static unsigned char bitmap[] = {
#include "font.h"
};
#define BUNDLED_COUNT (sizeof bundled / sizeof bundled[0])
#define SOURCE_COUNT 11
#define PKGI_FIRST (BUNDLED_COUNT + (SOURCE_COUNT - 1) * LIBRARY_LIMIT)
#define GAME_COUNT (PKGI_FIRST + PKGI_LIMIT)
#define QUEUE_LIMIT 24
#define LIST_LIMIT 256
#define WHITE 0xf2f4ffff
#define MUTED 0xaab7d4ff
#define CYAN 0x57ebffff
#define PANEL 0x141d37ff
#define LAVENDER 0xa6a3ffff
#define WARNING 0xffac81ff

static const uint32_t palette[] = {0x9153f8ff, 0x087f90ff, 0x5456d9ff};
typedef enum { HOME, LIBRARY, SEARCH, FAVORITES, DOWNLOADS, INSTALLED, STORAGE,
               CLEANUP, SOURCES, PKGI, COMMERCIAL, HELP, DIAG, PAGE_COUNT } Page;
static const char *tabs[] = {
    "Início", "Todos os jogos", "Pesquisar", "Favoritos", "Downloads", "Meus jogos",
    "Armazenamento", "Limpeza", "Bibliotecas", "Jogos do PKGi", "Catálogo PS3", "Tutorial", "Meu PS3"
};
static char library_names[SOURCE_COUNT][48] = {
    "Todos os jogos", "Brewology", "PS3 World", "Fonte pessoal 1", "Fonte pessoal 2"
};
static char source_urls[SOURCE_COUNT][LIBRARY_URL] = {"",
    "https://ps3boladao.netlify.app/bibliotecas/brewology.json",
    "https://ps3boladao.netlify.app/bibliotecas/ps3-world.json"
};
static Library sources[SOURCE_COUNT - 1], incoming;
static char personal_ids[SOURCE_COUNT - 3][LIBRARY_LIMIT][48];
static Game catalog[GAME_COUNT];
static bool duplicate[GAME_COUNT];
static PkgiGame *pkgi_games;
static unsigned pkgi_count;
static bool pkgi_truncated, pkgi_present;
static time_t source_updated[SOURCE_COUNT];
static bool source_failed[SOURCE_COUNT];
static unsigned importing, source_selection, region_filter, compatibility_filter;
static unsigned osk_source;
static sys_memory_container_t osk_memory;
static uint16_t osk_result[CELL_OSKDIALOG_STRING_SIZE], osk_initial[CELL_OSKDIALOG_STRING_SIZE];
static CellOskDialogCallbackReturnParam osk_return;
static unsigned library_filter;

static unsigned game_library(const Game *game)
{
    const size_t i = (size_t)(game - catalog);
    if (i >= PKGI_FIRST) return SOURCE_COUNT;
    if (i >= BUNDLED_COUNT) return 1 + (i - BUNDLED_COUNT) / LIBRARY_LIMIT;
    if (strstr(game->source, "https://store.brewology.com/") == game->source) return 1;
    if (strstr(game->source, "https://ps3.world/") == game->source) return 2;
    return 0;
}
typedef struct { char id[10], title[96], version[12]; } Installed;
static Installed installed[LIST_LIMIT];
static Game installed_art[LIST_LIMIT];
static unsigned installed_count, selection, tab, previous_tab;
static unsigned download_return_page, download_return_selection, download_return_library;
static bool download_return;
static int selected_game = -1, active_game = -1, cleanup = -1;
static unsigned pending[QUEUE_LIMIT], pending_count;
static bool favorites[GAME_COUNT], installed_readable, quit, loaded_storage, exit_confirm;
static bool font_ready, pad_ready, callback_ready;
static FILE *boot_log_file;
static void boot_log(const char *format, ...);
/* Avisos nao fatais da abertura, mostrados na tela de erro ao chegar em
   100% (e sempre gravados no boot.log com codigo e etapa). */
#define BOOT_WARNINGS_MAX 6
typedef struct { unsigned code, stage; char title[64], message[160]; } BootWarning;
static BootWarning boot_warnings[BOOT_WARNINGS_MAX];
static unsigned boot_warning_count;
static bool boot_progress_to(unsigned stage, unsigned done, unsigned total,
                             const char *detail);
static void boot_warn(unsigned code, unsigned stage, const char *title,
                      const char *message);
static char search[13], notice[128];
static unsigned letter, frame;
static uint64_t free_bytes;
static unsigned char *cover_memory;
static const Game *cover_game[3];
static bool cover_valid[3];
static int online_requested = -1, online_ready = -1, online_attempted = -1;
static unsigned char online_cover[COVER_BYTES];
static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";

static void source_path(char *path, size_t capacity, unsigned source, const char *extension)
{
    snprintf(path, capacity, "%s/library-%u.%s", APP_DATA, source, extension);
}

static void mark_duplicates(void)
{
    memset(duplicate, 0, sizeof duplicate);
    for (size_t i = BUNDLED_COUNT + 2 * LIBRARY_LIMIT; i < PKGI_FIRST; ++i) {
        if (!catalog[i].id) continue;
        for (size_t j = 0; j < i; ++j)
            if (catalog[j].id && !strcmp(catalog[i].title_id, catalog[j].title_id)) {
                duplicate[i] = true;
                break;
            }
    }
}

static void mount_source(unsigned source, const Library *library)
{
    memset(cover_valid, 0, sizeof cover_valid);
    if (library != &sources[source - 1]) sources[source - 1] = *library;
    Library *mounted = &sources[source - 1];
    snprintf(library_names[source], sizeof library_names[source], "%s", mounted->name);
    for (unsigned i = 0; i < LIBRARY_LIMIT; ++i) {
        Game *game = &catalog[BUNDLED_COUNT + (source - 1) * LIBRARY_LIMIT + i];
        *game = (Game){0};
        if (i >= mounted->count) continue;
        const LibraryItem *item = &mounted->items[i];
        *game = (Game){.id = item->id, .title_id = item->title, .name = item->name,
            .author = library_names[source], .category = "Biblioteca", .description = "",
            .version = "", .url = item->url, .source = "", .notice = "",
            .expected_size = item->size, .region = item->region, .sha256 = item->sha256};
        if (source >= 3) {
            char *id = personal_ids[source - 3][i];
            snprintf(id, 48, "s%u-%s", source, item->id);
            game->id = id;
        }
    }
}

static void load_library_sources(void)
{
    memcpy(catalog, bundled, sizeof bundled);
    for (unsigned source = 1; source < SOURCE_COUNT; ++source) {
        char detail[64];
        snprintf(detail, sizeof detail, "Fonte %u de %u", source, SOURCE_COUNT - 1);
        if (!boot_progress_to(4, source - 1, SOURCE_COUNT - 1, detail)) return;
        char path[128];
        if (source >= 3) {
            source_path(path, sizeof path, source, "url");
            FILE *file = fopen(path, "rb");
            if (file) {
                if (fgets(source_urls[source], LIBRARY_URL, file)) {
                    char *end = strchr(source_urls[source], '\n');
                    if (end) *end = 0;
                    if (!end || !library_https(source_urls[source])) *source_urls[source] = 0;
                }
                fclose(file);
            }
        }
        source_path(path, sizeof path, source, "tsv");
        struct stat info;
        const bool exists = !stat(path, &info);
        if (exists && library_read(path, &incoming)) {
            mount_source(source, &incoming);
            source_updated[source] = info.st_mtim.tv_sec;
            boot_log("biblioteca %u: %u titulos", source, sources[source - 1].count);
        } else {
            boot_log("biblioteca %u: sem copia local valida", source);
            if (exists) {
                char message[160];
                snprintf(message, sizeof message,
                         "A copia local da biblioteca %u esta corrompida e foi "
                         "ignorada. Importe a fonte de novo em Bibliotecas.", source);
                boot_warn(BOL_BOOT_LIBRARY, 4, "Biblioteca local ignorada", message);
            }
        }
    }
    mark_duplicates();
}

static void load_pkgi(void)
{
    struct stat info;
    pkgi_present = !stat("/dev_hdd0/game/NP00PKGI3/USRDIR/pkgi_games.txt", &info) ||
                   !stat("/dev_hdd0/game/NP00PKGI3/USRDIR/pkgi.txt", &info);
    pkgi_games = calloc(PKGI_LIMIT, sizeof *pkgi_games);
    if (!pkgi_games) {
        boot_log("pkgi: sem memoria para o catalogo; seguindo sem ele");
        boot_warn(BOL_BOOT_PKGI_MEMORY, 5, "Catalogo PKGi indisponivel",
                  "Nao houve memoria para o catalogo do PKGi. O app abre sem "
                  "ele; reinicie o console e tente de novo.");
        return;
    }
    pkgi_count = pkgi_read("/dev_hdd0/game/NP00PKGI3/USRDIR", pkgi_games, &pkgi_truncated);
    for (unsigned i = 0; i < pkgi_count; ++i) {
        PkgiGame *item = &pkgi_games[i];
        catalog[PKGI_FIRST + i] = (Game){.id = item->local_id, .title_id = item->id,
            .name = item->name, .author = "PKGi PS3", .category = "Jogo PS3", .description = "",
            .version = "", .url = item->url, .source = "", .notice = "",
            .expected_size = item->bytes, .region = item->region, .sha256 = item->sha256};
    }
    boot_log("pkgi: %u jogos%s", pkgi_count, pkgi_truncated ? " (limite atingido)" : "");
}

static void panel(float x, float y, float w, float h, uint32_t top, uint32_t bottom)
{
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x, y, 10); tiny3d_VertexColor(top);
    tiny3d_VertexPos(x + w, y, 10); tiny3d_VertexColor(top);
    tiny3d_VertexPos(x + w, y + h, 10); tiny3d_VertexColor(bottom);
    tiny3d_VertexPos(x, y + h, 10); tiny3d_VertexColor(bottom);
    tiny3d_End();
}

static bool cover(const Game *game, unsigned slot, float x, float y, float w, float h)
{
    if (!cover_memory || !*game->title_id) return false;
    unsigned char *tile = cover_memory + slot * COVER_BYTES;
    if (cover_game[slot] != game) {
        cover_game[slot] = game;
        char name[128];
        snprintf(name, sizeof name, "%s/covers/%s.argb", APP_DATA, game->title_id);
        FILE *file = fopen(name, "rb");
        cover_valid[slot] = file && fread(tile, 1, COVER_BYTES, file) == COVER_BYTES;
        if (file) fclose(file);
        if (!cover_valid[slot]) {
            snprintf(name, sizeof name, "/dev_hdd0/game/%s/ICON0.PNG", game->title_id);
            cover_valid[slot] = artwork_png(name, tile);
        }
        if (!cover_valid[slot] && online_ready >= 0 && game == &catalog[online_ready]) {
            memcpy(tile, online_cover, COVER_BYTES);
            cover_valid[slot] = true;
        }
    }
    if (!cover_valid[slot]) return false;
    tiny3d_SetTexture(0, tiny3d_TextureOffset(tile), COVER_WIDTH, COVER_HEIGHT,
                      COVER_WIDTH * 4, TINY3D_TEX_FORMAT_A8R8G8B8, 1);
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x,y,9); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(0,0);
    tiny3d_VertexPos(x+w,y,9); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(1,0);
    tiny3d_VertexPos(x+w,y+h,9); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(1,1);
    tiny3d_VertexPos(x,y+h,9); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(0,1);
    tiny3d_End();
    return true;
}

static void label(int x, int y, int size, uint32_t color, const char *utf8)
{
    if (!font_ready) return;
    char display[180];
    size_t n = 0;
    const unsigned char *src = (const unsigned char *)utf8;
    while (*src && n + 1 < sizeof display) {
        unsigned ch = *src++;
        if ((ch == 0xc2 || ch == 0xc3) && *src >= 0x80 && *src <= 0xbf) {
            ch = ((ch & 3) << 6) | (*src++ & 63);
        } else if (ch >= 0x80) {
            while ((*src & 0xc0) == 0x80) ++src;
            ch = '?';
        }
        display[n++] = ch >= 32 ? (char)ch : ' ';
    }
    display[n] = '\0';
    SetFontSize(size * 5 / 8, size);
    SetFontColor(color, 0);
    DrawString(x, y, display);
}

/* tiny3d_Clear desliga alpha test e blend a cada frame; o sample oficial
   do tiny3d reativa os dois logo depois de cada Clear. Sem isso os glifos
   da fonte viram retangulos opacos e as capas perdem a transparencia. */
static void frame_begin(uint32_t clear_argb)
{
    tiny3d_Clear(clear_argb, TINY3D_CLEAR_ALL);
    tiny3d_AlphaTest(1, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);
    tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA |
                     TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
                     TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA |
                     TINY3D_BLEND_FUNC_DST_ALPHA_ZERO,
                     TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
    tiny3d_Project2D();
}

/* Log de inicializacao: somente dentro da pasta do proprio app.
   Cada linha e gravada e sincronizada na hora, para sobreviver a um
   travamento na etapa seguinte. */
static void boot_log(const char *format, ...)
{
    if (!boot_log_file) return;
    va_list args;
    va_start(args, format);
    vfprintf(boot_log_file, format, args);
    va_end(args);
    fputc('\n', boot_log_file);
    fflush(boot_log_file);
    fsync(fileno(boot_log_file));
}

/* Tinta de fundo por etapa (ARGB): evolui sutilmente durante a abertura,
   mantendo o diagnostico por foto da 0.4.2 sem o visual cru dela. */
static const uint32_t boot_tints[BOOT_STAGES] = {
    0xff160f33, 0xff0a1e3d, 0xff0a2a33, 0xff0d1b3d,
    0xff1b0f3d, 0xff260f38, 0xff0a2a2e, 0xff0b1023
};
static const char *const boot_names[BOOT_STAGES] = {
    "Vídeo", "Fonte e capas", "Controle", "Lendo jogos instalados",
    "Carregando bibliotecas", "Lendo catálogo PKGi", "Favoritos e fila",
    "Preparando o menu"
};

static unsigned boot_shown;       /* porcentagem exibida agora (0..100) */
static unsigned boot_anim_frame;  /* relogio deterministico das particulas */
static bool boot_abort;
static void wrap(int x, int y, int size, unsigned columns, const char *value);

static void quad4(float x1, float y1, float x2, float y2,
                  float x3, float y3, float x4, float y4, uint32_t color)
{
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x1, y1, 10); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x2, y2, 10); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x3, y3, 10); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x4, y4, 10); tiny3d_VertexColor(color);
    tiny3d_End();
}

static void tri(float x1, float y1, float x2, float y2, float x3, float y3,
                uint32_t color)
{
    tiny3d_SetPolygon(TINY3D_TRIANGLES);
    tiny3d_VertexPos(x1, y1, 10); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x2, y2, 10); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x3, y3, 10); tiny3d_VertexColor(color);
    tiny3d_End();
}

static uint32_t mix_color(uint32_t a, uint32_t b, unsigned percent)
{
    uint32_t out = 0;
    for (int shift = 24; shift >= 0; shift -= 8) {
        const unsigned ca = (a >> shift) & 0xff, cb = (b >> shift) & 0xff;
        out |= (ca + (cb > ca ? (cb - ca) * percent / 100
                              : -((ca - cb) * percent / 100))) << shift;
    }
    return out;
}

static unsigned text_width_est(int size, const char *utf8)
{
    unsigned chars = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; ++p)
        if ((*p & 0xc0) != 0x80) ++chars;
    return chars * (unsigned)(size * 5 / 8);
}

static void label_center(int center_x, int y, int size, uint32_t color,
                         const char *text)
{
    label(center_x - (int)text_width_est(size, text) / 2, y, size, color, text);
}

/* Fundo futurista: gradiente azul-noite/violeta, feixes diagonais, grade,
   particulas deterministicas e scanlines suaves. So quads tiny3d. */
static void boot_background(unsigned stage, bool alert)
{
    frame_begin(alert ? 0xff1d0a24 : boot_tints[stage < BOOT_STAGES ? stage : 7]);
    panel(0, 0, 848, 512, alert ? 0x180a26ff : 0x070b24ff, 0x1a0b38ff);
    quad4(0, 512, 340, 0, 560, 0, 220, 512, alert ? 0xff3d5a14 : 0x57ebff14);
    quad4(848, 512, 848, 120, 640, 0, 430, 512, 0x9153f81c);
    quad4(0, 90, 848, 0, 848, 26, 0, 130, 0x57ebff0d);
    for (int x = 53; x < 848; x += 53)
        panel(x, 0, 1, 512, 0x57ebff12, 0x57ebff12);
    for (int y = 64; y < 512; y += 64)
        panel(0, y, 848, 1, 0x9153f812, 0x9153f812);
    for (unsigned i = 0; i < 56; ++i) {
        const unsigned speed = 1 + i % 3;
        const int x = (int)((i * 149 + boot_anim_frame * speed) % 848);
        const int y = (int)((i * 83 + (boot_anim_frame / 2) * (i % 2 ? 1 : 0)) % 512);
        const uint32_t color = i % 3 ? 0x57ebff66 : 0xb574ff66;
        const float size = i % 5 ? 2.0f : 3.5f;
        panel(x, y, size, size, color, color);
    }
    for (int y = 4; y < 512; y += 8)
        panel(0, y, 848, 1, 0x00000022, 0x00000022);
    panel(0, 0, 848, 3, CYAN, 0x9153f8ff);
    panel(0, 509, 848, 3, 0x9153f8ff, CYAN);
}

static void glow_panel(float x, float y, float w, float h, uint32_t border,
                       uint32_t top, uint32_t bottom)
{
    panel(x - 6, y - 6, w + 12, h + 12, (border & 0xffffff00) | 0x22,
          (border & 0xffffff00) | 0x22);
    panel(x - 3, y - 3, w + 6, h + 6, (border & 0xffffff00) | 0x55,
          (border & 0xffffff00) | 0x55);
    panel(x, y, w, h, border, border);
    panel(x + 2, y + 2, w - 4, h - 4, top, bottom);
    /* Cantos cortados estilo HUD. */
    tri(x, y, x + 18, y, x, y + 18, 0x070b24ff);
    tri(x + w, y + h, x + w - 18, y + h, x + w, y + h - 18, 0x160b38ff);
}

/* Digitos 7 segmentos neon: a porcentagem aparece mesmo sem a fonte. */
static void seg_digit(float x, float y, float w, float h, unsigned digit,
                      uint32_t color)
{
    static const unsigned char segments[10] = {
        0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f
    };
    const float t = w / 5.5f, mid = y + h / 2;
    const struct { float x, y, w, h; } parts[7] = {
        {x + t, y, w - 2 * t, t},                 /* a */
        {x + w - t, y + t, t, h / 2 - t},         /* b */
        {x + w - t, mid, t, h / 2 - t},           /* c */
        {x + t, y + h - t, w - 2 * t, t},         /* d */
        {x, mid, t, h / 2 - t},                   /* e */
        {x, y + t, t, h / 2 - t},                 /* f */
        {x + t, mid - t / 2, w - 2 * t, t}        /* g */
    };
    for (unsigned i = 0; i < 7; ++i) {
        const bool on = segments[digit % 10] & (1u << i);
        const uint32_t c = on ? color : 0x57ebff14;
        if (on)
            panel(parts[i].x - 3, parts[i].y - 3, parts[i].w + 6,
                  parts[i].h + 6, (color & 0xffffff00) | 0x30,
                  (color & 0xffffff00) | 0x30);
        panel(parts[i].x, parts[i].y, parts[i].w, parts[i].h, c, c);
    }
}

static void seg_percent(float x, float y, float w, float h, uint32_t color)
{
    const float r = w * 0.30f;
    panel(x, y, r, r, color, color);
    panel(x + w - r, y + h - r, r, r, color, color);
    quad4(x + w * 0.72f, y, x + w, y, x + w * 0.28f, y + h, x, y + h, color);
}

static void draw_percent(unsigned percent, float center_x, float y)
{
    char digits[4];
    snprintf(digits, sizeof digits, "%u", percent > 100 ? 100 : percent);
    const unsigned count = (unsigned)strlen(digits);
    const float w = 50, h = 86, gap = 14, pw = 38;
    const float total = count * w + (count - 1) * gap + gap + pw;
    float x = center_x - total / 2;
    for (unsigned i = 0; i < count; ++i) {
        seg_digit(x, y, w, h, (unsigned)(digits[i] - '0'), 0x8ff4ffff);
        x += w + gap;
    }
    seg_percent(x, y + 6, pw, h - 12, 0xb574ffff);
}

static void boot_header(void)
{
    label_center(424, 52, 54, WHITE, "PS3 BOLADÃO");
    label_center(424, 118, 18, LAVENDER, "Seu PS3. Um novo nível.");
    label(764, 26, 14, CYAN, "0.4.3");
    panel(314, 146, 220, 2, CYAN, 0x9153f8ff);
}

static void draw_boot_screen(unsigned stage, unsigned percent, const char *detail)
{
    if (stage >= BOOT_STAGES) stage = BOOT_STAGES - 1;
    boot_background(stage, false);
    boot_header();
    glow_panel(104, 164, 640, 252, 0x57ebffaa, 0x0d1738e8, 0x140f36e8);
    label_center(424, 182, 21, CYAN, boot_names[stage]);
    draw_percent(percent, 424, 214);
    if (detail && *detail) label_center(424, 312, 16, MUTED, detail);
    /* Barra larga com gradiente ciano -> violeta e brilho na ponta. */
    const float bar_x = 144, bar_y = 344, bar_w = 560, bar_h = 22;
    panel(bar_x - 2, bar_y - 2, bar_w + 4, bar_h + 4, 0x57ebff66, 0x9153f866);
    panel(bar_x, bar_y, bar_w, bar_h, 0x101a38ff, 0x0a1028ff);
    const float filled = bar_w * (percent > 100 ? 100 : percent) / 100.0f;
    for (unsigned slice = 0; slice < 40; ++slice) {
        const float sx = bar_x + bar_w * slice / 40.0f;
        if (sx >= bar_x + filled) break;
        float sw = bar_w / 40.0f + 1;
        if (sx + sw > bar_x + filled) sw = bar_x + filled - sx;
        const uint32_t color = mix_color(0x2fd8ffff, 0x9153f8ff, slice * 100 / 39);
        panel(sx, bar_y, sw, bar_h, color, mix_color(color, 0x2a0b5aff, 45));
    }
    if (filled > 0) {
        const float tip = bar_x + filled;
        panel(tip - 8, bar_y - 5, 16, bar_h + 10, 0xffffff33, 0xffffff33);
        panel(tip - 2, bar_y - 2, 4, bar_h + 4, 0xffffffff, 0xffffffff);
    }
    /* Marcas das etapas na barra + blocos acendendo (diagnostico visual). */
    for (unsigned i = 0; i < BOOT_STAGES; ++i) {
        const float tick = bar_x + bar_w * boot_stage_end[i] / 100.0f;
        panel(tick - 1, bar_y - 4, 2, bar_h + 8, 0xf2f4ffaa, 0xf2f4ffaa);
        const bool lit = percent >= boot_stage_end[i];
        const bool current = i == stage && !lit;
        uint32_t color = lit ? mix_color(0x2fd8ffff, 0x9153f8ff, i * 100 / 7)
                             : current ? ((boot_anim_frame / 12) % 2 ? CYAN : 0x2a4a6aff)
                                       : 0x232f52ff;
        panel(144 + 70 * (int)i, 380, 62, 10, color, color);
    }
    char line[64];
    snprintf(line, sizeof line, "Etapa %u de %u", stage + 1, BOOT_STAGES);
    label(144, 438, 15, LAVENDER, line);
    label_center(424, 462, 15, MUTED,
                 "X  Pular animação    Start ou Círculo  Voltar ao XMB");
    ++boot_anim_frame;
    tiny3d_Flip();
}

/* 0 = nada, 1 = sair (Start/Circulo/PS), 2 = pular (X). */
static int boot_poll(void)
{
    cellSysutilCheckCallback();
    if (quit) return 1;
    if (!pad_ready) return 0;
    padData input = {0};
    if (ioPadGetData(0, &input) != 0 || input.len <= PAD_BUTTON_OFFSET_DIGITAL2)
        return 0;
    if ((input.button[PAD_BUTTON_OFFSET_DIGITAL1] & PAD_CTRL_START) ||
        (input.button[PAD_BUTTON_OFFSET_DIGITAL2] & PAD_CTRL_CIRCLE))
        return 1;
    if (input.button[PAD_BUTTON_OFFSET_DIGITAL2] & PAD_CTRL_CROSS) return 2;
    return 0;
}

static bool boot_exit_requested(void)
{
    return boot_abort || boot_poll() == 1;
}

/* Anima a porcentagem exibida ate o alvo ja alcancado pela etapa real.
   Retorna false se o usuario pediu para sair. */
static bool boot_progress_to(unsigned stage, unsigned done, unsigned total,
                             const char *detail)
{
    unsigned target = boot_percent(stage, done, total);
    if (target < boot_shown) target = boot_shown;
    for (;;) {
        draw_boot_screen(stage, boot_shown, detail);
        if (boot_shown >= target) return true;
        const int action = boot_poll();
        if (action == 1) { boot_abort = true; return false; }
        if (action == 2) {
            boot_shown = target;
            draw_boot_screen(stage, boot_shown, detail);
            return true;
        }
        unsigned step = (target - boot_shown + 2) / 3;
        if (!step) step = 1;
        boot_shown += step;
        if (boot_shown > target) boot_shown = target;
    }
}

static bool boot_hold_100(void)
{
    for (unsigned i = 0; i < 24; ++i) {
        draw_boot_screen(BOOT_STAGES - 1, 100, "Tudo pronto");
        const int action = boot_poll();
        if (action == 1) { boot_abort = true; return false; }
        if (action == 2) return true;
    }
    return true;
}

static void boot_warn(unsigned code, unsigned stage, const char *title,
                      const char *message)
{
    char code_text[16];
    boot_error_code(code_text, sizeof code_text, code);
    boot_log("aviso %s etapa %u: %s - %s", code_text, stage, title, message);
    if (boot_warning_count >= BOOT_WARNINGS_MAX) return;
    BootWarning *warning = &boot_warnings[boot_warning_count++];
    warning->code = code;
    warning->stage = stage;
    snprintf(warning->title, sizeof warning->title, "%s", title);
    snprintf(warning->message, sizeof warning->message, "%s", message);
}

static void draw_error_screen(bool fatal)
{
    boot_background(BOOT_STAGES - 1, true);
    boot_header();
    glow_panel(84, 164, 680, 268, 0xff4d6daa, 0x1c1030e8, 0x120c2ee8);
    /* Icone de alerta: triangulo neon com exclamacao em quads. */
    tri(150, 190, 196, 268, 104, 268, 0xff4d6dff);
    tri(150, 206, 182, 258, 118, 258, 0x1c1030ff);
    panel(146, 222, 8, 22, 0xffd166ff, 0xffd166ff);
    panel(146, 250, 8, 8, 0xffd166ff, 0xffd166ff);
    label(216, 184, 30, WHITE, fatal ? "Algo deu errado" : "Aviso na inicialização");
    label(216, 224, 16, MUTED, fatal
          ? "A abertura parou. Nenhum jogo ou save foi alterado."
          : "O app abre mesmo assim. Nenhum jogo ou save foi alterado.");
    const unsigned shown = boot_warning_count > 3 ? 3 : boot_warning_count;
    for (unsigned i = 0; i < shown; ++i) {
        const BootWarning *warning = &boot_warnings[i];
        const int y = 248 + 58 * (int)i;
        char code_text[16], line[96];
        boot_error_code(code_text, sizeof code_text, warning->code);
        panel(216, y, 118, 24, 0xff4d6d33, 0xff4d6d33);
        label(224, y + 3, 15, 0xff8fa8ff, code_text);
        snprintf(line, sizeof line, "%s (etapa %u de %u)", warning->title,
                 warning->stage + 1, BOOT_STAGES);
        label(346, y + 3, 16, WHITE, line);
        wrap(216, y + 27, 14, 66, warning->message);
    }
    if (boot_warning_count > shown) {
        char line[64];
        snprintf(line, sizeof line, "+%u aviso(s) no boot.log",
                 boot_warning_count - shown);
        label(216, 248 + 58 * (int)shown, 14, WARNING, line);
    }
    /* Sem fonte, ao menos o numero do primeiro codigo aparece em neon. */
    if (!font_ready && boot_warning_count) {
        seg_digit(120, 292, 26, 44, boot_warnings[0].code / 10, 0xff8fa8ff);
        seg_digit(154, 292, 26, 44, boot_warnings[0].code % 10, 0xff8fa8ff);
    }
    label(104, 446, 14, MUTED, "Detalhes: /dev_hdd0/game/BOLD00001/USRDIR/boot.log");
    label_center(424, 472, 16, CYAN, fatal
                 ? "Círculo ou Start  Voltar ao XMB"
                 : "X  Continuar para o menu    Círculo ou Start  Voltar ao XMB");
    ++boot_anim_frame;
    tiny3d_Flip();
}

/* Mostra os avisos coletados. X continua, Circulo/Start sai. Sem controle,
   mostra por alguns segundos e continua (o botao PS segue valendo). */
static bool boot_error_screen(bool fatal)
{
    if (!boot_warning_count) return true;
    bool released = false;
    for (unsigned frame_count = 0;; ++frame_count) {
        draw_error_screen(fatal);
        const int action = boot_poll();
        if (action == 1) { boot_abort = true; return false; }
        if (!action) released = true;
        if (released && action == 2 && !fatal) return true;
        if (!pad_ready && frame_count > 240 && !fatal) return true;
    }
}


static void wrap(int x, int y, int size, unsigned columns, const char *value)
{
    char line[128];
    while (*value) {
        const char *end = value, *space = NULL;
        unsigned count = 0;
        while (*end && count < columns && (size_t)(end - value) < sizeof line - 4) {
            if (*end == ' ') space = end;
            ++end;
            while (((unsigned char)*end & 0xc0) == 0x80) ++end;
            ++count;
        }
        if (*end && *end != ' ' && space) end = space;
        size_t used = (size_t)(end - value);
        memcpy(line, value, used);
        line[used] = '\0';
        label(x, y, size, MUTED, line);
        y += size + 3;
        value = end;
        while (*value == ' ') ++value;
    }
}

static uint16_t get16(const unsigned char *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void read_sfo(Installed *item)
{
    unsigned char data[8192];
    char path[72];
    snprintf(path, sizeof path, "/dev_hdd0/game/%s/PARAM.SFO", item->id);
    FILE *file = fopen(path, "rb");
    if (!file) return;
    const size_t size = fread(data, 1, sizeof data, file);
    fclose(file);
    if (size < 20 || memcmp(data, "\0PSF", 4)) return;
    size_t keys = get32(data + 8), values = get32(data + 12), entries = get32(data + 16);
    if (keys >= values || values > size || entries > (size - 20) / 16) return;
    for (size_t i = 0; i < entries; ++i) {
        const unsigned char *row = data + 20 + i * 16;
        unsigned key = get16(row), length = get32(row + 4), offset = get32(row + 12);
        if (key >= values - keys || offset > size - values ||
            length > size - values - offset || get16(row + 2) != 0x0204)
            continue;
        const char *name = (const char *)data + keys + key;
        if (!memchr(name, 0, values - keys - key)) continue;
        const char *value = (const char *)data + values + offset;
        if (!memchr(value, 0, length)) continue;
        if (!strcmp(name, "TITLE")) snprintf(item->title, sizeof item->title, "%.90s", value);
        if (!strcmp(name, "APP_VER")) snprintf(item->version, sizeof item->version, "%.10s", value);
    }
}

static void refresh_installed(void)
{
    installed_count = 0;
    memset(cover_game, 0, sizeof cover_game);
    DIR *dir = opendir("/dev_hdd0/game");
    installed_readable = dir != NULL;
    if (!dir) return;
    struct dirent *entry;
    while (installed_count < LIST_LIMIT && (entry = readdir(dir))) {
        if (strlen(entry->d_name) != 9) continue;
        size_t i = 0;
        while (i < 9 && isalnum((unsigned char)entry->d_name[i])) ++i;
        if (i != 9) continue;
        Installed item = {0};
        char boot_path[72];
        memcpy(item.id, entry->d_name, 9);
        snprintf(boot_path, sizeof boot_path, "/dev_hdd0/game/%s/USRDIR/EBOOT.BIN", item.id);
        struct stat info;
        if (stat(boot_path, &info) != 0 || !S_ISREG(info.st_mode)) continue;
        read_sfo(&item);
        if (!*item.title) memcpy(item.title, item.id, sizeof item.id);
        installed[installed_count] = item;
        installed_art[installed_count].title_id = installed[installed_count].id;
        ++installed_count;
    }
    closedir(dir);
}

static bool game_installed(const Game *game)
{
    if (!*game->title_id) return false;
    for (unsigned i = 0; i < installed_count; ++i)
        if (!strcmp(installed[i].id, game->title_id)) return true;
    return false;
}

static void favorites_io(bool write)
{
    const char *file = APP_DATA "/favorites.bin";
    const char *temporary = APP_DATA "/favorites.tmp";
    FILE *stream = fopen(write ? temporary : file, write ? "wb" : "rb");
    if (!stream) {
        if (write) snprintf(notice, sizeof notice, "BOL-010  Falha ao salvar favoritos.");
        return;
    }
    uint8_t bytes[BUNDLED_COUNT] = {0};
    if (write) {
        for (unsigned i = 0; i < BUNDLED_COUNT; ++i) bytes[i] = favorites[i];
        const bool wrote = fwrite(bytes, 1, sizeof bytes, stream) == sizeof bytes;
        const int closed = fclose(stream);
        if (!wrote || closed || rename(temporary, file))
            snprintf(notice, sizeof notice, "BOL-010  Falha ao salvar favoritos.");
    } else {
        size_t count = fread(bytes, 1, sizeof bytes, stream);
        for (size_t i = 0; i < count; ++i) favorites[i] = bytes[i] == 1;
        fclose(stream);
    }
}

static unsigned game_list(unsigned *indices)
{
    unsigned count = 0;
    const unsigned start = tab == PKGI ? PKGI_FIRST : 0;
    const unsigned limit = tab == PKGI ? PKGI_FIRST + pkgi_count : PKGI_FIRST;
    for (unsigned i = start; i < limit; ++i) {
        const Game *game = &catalog[i];
        if (!game->id) continue;
        const unsigned source = game_library(game);
        if ((tab == LIBRARY || tab == SEARCH) && library_filter) {
            if (source != library_filter || (i < BUNDLED_COUNT && sources[source - 1].count)) continue;
        } else if (i >= BUNDLED_COUNT && (source < 3 || duplicate[i])) continue;
        if (tab == FAVORITES && !favorites[i]) continue;
        if ((tab == LIBRARY || tab == SEARCH) && region_filter &&
            strcmp(game->region ? game->region : "ALL",
                   (const char *[]){"", "ALL", "USA", "EUR", "JPN"}[region_filter])) continue;
        if ((tab == LIBRARY || tab == SEARCH) && compatibility_filter &&
            (compatibility_filter == 1 ? !game_installed(game) : game_installed(game))) continue;
        if ((tab == SEARCH || tab == PKGI || (tab == LIBRARY && library_filter)) && *search) {
            size_t length = strlen(search);
            const char *match = game->name;
            while (*match && strncasecmp(match, search, length)) ++match;
            if (!*match) continue;
        }
        indices[count++] = i;
    }
    return count;
}

static unsigned commercial_list(unsigned *indices)
{
    unsigned count = 0;
    const size_t length = strlen(search);
    for (unsigned i = 0; i < COMMERCIAL_COUNT; ++i) {
        const char *name = commercial[i].name;
        while (*name && length && strncasecmp(name, search, length)) ++name;
        if (*name) indices[count++] = i;
    }
    return count;
}

static void search_input(unsigned primary, unsigned buttons)
{
    size_t length = strlen(search);
    if (primary & PAD_CTRL_UP) letter = (letter + sizeof alphabet - 2) % (sizeof alphabet - 1);
    if (primary & PAD_CTRL_DOWN) letter = (letter + 1) % (sizeof alphabet - 1);
    if ((buttons & PAD_CTRL_SQUARE) && length < sizeof search - 1) {
        search[length] = alphabet[letter]; search[length + 1] = 0; selection = 0;
    }
    if ((buttons & PAD_CTRL_TRIANGLE) && length) { search[length - 1] = 0; selection = 0; }
}

static void format_size(char *out, size_t size, uint64_t bytes)
{
    if (bytes >= (1ULL << 30)) snprintf(out, size, "%.2f GB", (double)bytes / (1ULL << 30));
    else if (bytes >= (1ULL << 20)) snprintf(out, size, "%.1f MB", (double)bytes / (1ULL << 20));
    else if (bytes >= 1024) snprintf(out, size, "%.1f KB", (double)bytes / 1024);
    else snprintf(out, size, "%" PRIu64 " B", bytes);
}

static void nav(void)
{
    panel(31, 26, 786, 74, 0x202347ff, 0x141a34ff);
    panel(31, 26, 5, 74, CYAN, 0x8b5cffff);
    label(48, 33, 33, WHITE, "PS3 BOLADÃO");
    label(50, 70, 15, LAVENDER, "Seu PS3. Um novo nível.");
    label(404, 36, 23, WHITE, tabs[tab]);
    char storage[70], size[32];
    if (loaded_storage) {
        format_size(size, sizeof size, free_bytes);
        snprintf(storage, sizeof storage, "%s livres no PS3", size);
    } else snprintf(storage, sizeof storage, "Armazenamento indisponível");
    label(404, 67, 16, loaded_storage && free_bytes < 1073741824 ? WARNING : CYAN, storage);
    label(744, 69, 13, LAVENDER, "0.4.3");
}

static bool busy(Transfer state);

static void queue_save(bool completed)
{
    FILE *file = fopen(APP_DATA "/queue.tmp", "wb");
    if (!file) return;
    bool ok = true;
    if (active_game >= 0 && !completed)
        ok = fprintf(file, "%u %s\n", game_library(&catalog[active_game]), catalog[active_game].id) > 0;
    for (unsigned i = 0; ok && i < pending_count; ++i)
        ok = fprintf(file, "%u %s\n", game_library(&catalog[pending[i]]), catalog[pending[i]].id) > 0;
    if (!fclose(file) && ok) rename(APP_DATA "/queue.tmp", APP_DATA "/queue.txt");
}

static void queue_load(void)
{
    FILE *file = fopen(APP_DATA "/queue.txt", "rb");
    if (!file) return;
    char row[80], id[48];
    unsigned source;
    while (pending_count < QUEUE_LIMIT && fgets(row, sizeof row, file)) {
        if (sscanf(row, "%u %47s", &source, id) != 2) continue;
        for (unsigned i = 0; i < GAME_COUNT; ++i)
            if (catalog[i].id && game_library(&catalog[i]) == source &&
                !strcmp(catalog[i].id, id)) {
                pending[pending_count++] = i;
                break;
            }
    }
    fclose(file);
}

static void card(const Game *game, unsigned index, int x, bool focus)
{
    panel(x, 171, 246, 223, focus ? CYAN : 0x34426aff, focus ? 0xb574ffff : 0x253254ff);
    panel(x + 3, 174, 240, 217, 0x141b36ff, 0x101730ff);
    panel(x + 12, 184, 222, 96, palette[index % 3], 0x121a38ff);
    if (!cover(game, (unsigned)(x - 42) / 259, x + 36, 184, 174.55f, 96)) {
        label(x + 23, 214, 22, WHITE, game->category);
        label(x + 22, 251, 13, WHITE, game->author);
    }
    char name[29];
    snprintf(name, sizeof name, "%.28s", game->name);
    label(x + 12, 289, 15, WHITE, name);
    label(x + 12, 336, 14, MUTED, index >= PKGI_FIRST ?
          (game_installed(game) ? "Instalado" : *game->url ? "PKG HTTPS" : "Consultar no PKGi") :
          favorites[index] ? "Favorito" :
          !strcmp(game->category, "Port") ? "Exige arquivos próprios" : "Jogo independente");
    label(x + 12, 354, 15, focus ? CYAN : LAVENDER, focus ? "X  Ver jogo" : game->version);
}

static void details(void)
{
    const Game *game = &catalog[selected_game];
    panel(40, 125, 225, 286, palette[selected_game % 3], 0x131932ff);
    cover(game, 0, 48, 147, 208, 114.4f);
    label(54, 280, 22, WHITE, game->category);
    label(54, 315, 17, WHITE, game->author);
    char title[39];
    snprintf(title, sizeof title, "%.38s", game->name);
    label(282, 132, 22, WHITE, title);
    wrap(282, 179, 17, 48, game->description);
    char line[100], size[32];
    snprintf(line, sizeof line, "Versão %s  |  PS3 desbloqueado", game->version);
    label(282, 253, 16, LAVENDER, line);
    if (*game->notice) wrap(282, 279, 15, 52, game->notice);
    else label(282, 279, 16, MUTED, "Sem teste em console.");
    const uint64_t bytes = package_bytes(game, false);
    if (game->expected_size) format_size(size, sizeof size, game->expected_size);
    else snprintf(size, sizeof size, "a consultar");
    snprintf(line, sizeof line, "PKG: %s | Região: %s | Pasta do Boladão",
             size, game->region ? game->region : "ALL");
    label(282, 306, 14, MUTED, line);
    if (game_installed(game)) label(282, 337, 18, CYAN, "Instalado | X: Voltar ao menu do PS3");
    else if (bytes) {
        format_size(size, sizeof size, bytes);
        snprintf(line, sizeof line, "PKG conferido (%s) | X: Preparar no XMB", size);
        label(282, 337, 18, CYAN, line);
    } else if (!*game->url) label(282, 337, 17, MUTED, "Consulte a disponibilidade no PKGi.");
    else if (busy(transfer_snapshot())) {
        bool queued = active_game == selected_game;
        for (unsigned i = 0; i < pending_count; ++i)
            queued = queued || pending[i] == (unsigned)selected_game;
        label(282, 337, 18, CYAN, queued ? "X  Acompanhar download" : "X  Adicionar à fila");
    } else label(282, 337, 18, CYAN, "X  Baixar jogo");
    label(282, 369, 16, LAVENDER, "Instalação: Gerenciador de Pacotes do XMB");
    if ((unsigned)selected_game < BUNDLED_COUNT)
        label(282, 391, 14, LAVENDER, favorites[selected_game] ?
              "Triângulo  Remover dos favoritos" : "Triângulo  Adicionar aos favoritos");
}

static bool busy(Transfer state)
{
    return state.state == CONNECTING || state.state == DOWNLOADING || state.state == EXPORTING;
}

static const char *problem(int code)
{
    switch (code) {
    case 1: return "Confira a internet e a data do console.";
    case 2: return "O servidor recusou o download. Tente mais tarde.";
    case 4: return "Libere espaço no painel Limpeza.";
    case 5: return "Arquivo incompleto. Tente baixar de novo.";
    case 10: return "Confira o armazenamento do PS3.";
    case 12: return "A validação do certificado falhou.";
    case 17: return "O servidor não retornou um PKG válido.";
    case 18: return "Feche o aplicativo e tente novamente.";
    case 19: return "O servidor mudou o arquivo. A próxima tentativa começa do início.";
    case 20: return "O identificador já está em uso ou não pôde ser verificado.";
    case 21: return "O link expirou ou foi removido. Atualize a biblioteca.";
    case 22: return "Já existe um arquivo com esse nome no XMB. Nenhum arquivo foi substituído.";
    case 23: return "O SHA-256 do pacote não confere com a fonte.";
    default: return "Confira a biblioteca e tente novamente.";
    }
}

static void downloads(Transfer state)
{
    char line[130], received[28], total[28], speed[28];
    if (active_game < 0) {
        if (pending_count) {
            snprintf(line, sizeof line, "Fila salva: %u | %.60s", pending_count, catalog[pending[0]].name);
            label(42, 141, 20, CYAN, line);
            label(42, 182, 17, MUTED, "X  Continuar fila   Quadrado  Remover primeiro");
        } else label(42, 141, 20, MUTED, "Escolha um título na biblioteca.");
        return;
    }
    panel(40, 128, 768, 273, PANEL, 0x101630ff);
    label(60, 143, 27, WHITE, catalog[active_game].name);
    if (state.state == CONNECTING) label(60, 201, 20, CYAN, "Conectando ao servidor...");
    if (state.state == DOWNLOADING || state.state == EXPORTING) {
        format_size(received, sizeof received, state.received);
        format_size(total, sizeof total, state.total);
        format_size(speed, sizeof speed, state.speed);
        if (state.total) {
            unsigned percent = (unsigned)(100 * state.received / state.total);
            if (percent > 100) percent = 100;
            snprintf(line, sizeof line, "%s%s de %s | %u%%",
                     state.state == EXPORTING ? "Preparando no XMB: " : "", received, total, percent);
            panel(60, 238, 690, 12, 0x303d61ff, 0x303d61ff);
            if (percent) panel(60, 238, 6.9f * percent, 12, CYAN, 0x8265ffff);
        } else {
            snprintf(line, sizeof line, "%s baixados | Total desconhecido", received);
            panel(60, 238, 690, 12, 0x303d61ff, 0x303d61ff);
            panel(60 + (frame * 2u) % 615u, 238, 75, 12, CYAN, 0x8265ffff);
        }
        label(60, 201, 19, CYAN, line);
        if (state.total > state.received && state.speed)
            snprintf(line, sizeof line, "%s/s | ~%" PRIu64 " s restantes",
                     speed, (state.total - state.received) / state.speed);
        else snprintf(line, sizeof line, "%s/s", speed);
        label(60, 271, 17, WHITE, line);
    }
    if (busy(state)) {
        label(60, 319, 17, WARNING, "Mantenha o PS3 BOLADÃO aberto durante o download.");
        label(60, 354, 15, MUTED, "Triângulo  Interromper");
    }
    if (state.state == FAILED) {
        snprintf(line, sizeof line, "BOL-%03d | Detalhe %08X", state.code, (unsigned)state.detail);
        label(60, 192, 21, WARNING, line);
        wrap(60, 230, 16, 64, problem(state.code));
        if (state.missing) {
            format_size(received, sizeof received, state.missing);
            snprintf(line, sizeof line, "Libere pelo menos %s (estimativa).", received);
            label(60, 265, 17, WHITE, line);
        }
        label(60, 326, 16, CYAN, "X  Tentar novamente    Triângulo  Abrir limpeza");
        label(60, 354, 15, MUTED, "Quadrado  Remover da fila");
    }
    if (state.state == PAUSED) {
        label(60, 201, 20, WARNING, "Download interrompido");
        label(60, 244, 17, MUTED, "A retomada depende do servidor.");
        label(60, 326, 16, CYAN, "X  Tentar novamente    Triângulo  Abrir limpeza");
        label(60, 354, 15, MUTED, "Quadrado  Remover da fila");
    }
    if (state.state == COMPLETE) {
        label(60, 201, 20, CYAN, catalog[active_game].sha256 && *catalog[active_game].sha256 ?
              "PKG salvo | SHA-256 conferido" : "PKG salvo | Cabeçalho conferido");
        wrap(60, 241, 16, 64, "X prepara uma cópia identificada no Gerenciador de Pacotes. A instalação é confirmada no XMB.");
    }
    if (state.state == EXPORTED) {
        label(60, 201, 20, CYAN, "PKG preparado | X  Voltar ao XMB");
        export_path(line, sizeof line, &catalog[active_game]);
        wrap(60, 240, 14, 66, line);
        label(60, 302, 16, MUTED, "Jogo > Gerenciador de Pacotes > Armazenamento interno");
    }
    if (pending_count) {
        snprintf(line, sizeof line, "Fila: %u | Próximo: %s",
                 pending_count, catalog[pending[0]].name);
        label(42, 417, 15, CYAN, line);
    }
}

static void content(Transfer state)
{
    if (selected_game >= 0) { details(); return; }
    if (tab <= FAVORITES || tab == PKGI) {
        static unsigned indices[GAME_COUNT];
        const unsigned count = game_list(indices);
        if (tab == PKGI) {
            char line[86];
            snprintf(line, sizeof line, "PKGi | %u jogos%s | [%s] + %c | %u/%u", count,
                pkgi_truncated ? " (limite)" : "", search, alphabet[letter],
                count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(42, 116, 18, CYAN, line);
            label(42, 141, 14, MUTED, "Cima/Baixo: letra  Quadrado: inserir  Triângulo: apagar");
        } else if (tab == SEARCH || (tab == LIBRARY && library_filter)) {
            char line[78];
            snprintf(line, sizeof line, "%.27s | %u | [%s] + %c | %u/%u",
                     library_names[library_filter], count, search, alphabet[letter],
                     count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(42, 116, 18, CYAN, line);
            label(42, 141, 14, MUTED, "Cima/Baixo: letra   Quadrado: inserir   Triângulo: apagar");
        } else if (tab == LIBRARY) {
            char title[92];
            snprintf(title, sizeof title, "%.29s | %u conteúdos | Página %u/%u",
                     library_names[library_filter], count, count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(42, 121, 18, WHITE, title);
        } else label(42, 121, 18, WHITE, tab == FAVORITES ? "Seus favoritos" : "Jogos independentes");
        if (!count) label(42, 182, 19, MUTED, tab == PKGI && !pkgi_count ?
                          "Atualize a lista de jogos no PKGi e reabra o Boladão." : "Nenhum jogo encontrado.");
        if (tab == LIBRARY || tab == SEARCH) {
            char filters[96];
            snprintf(filters, sizeof filters, "Select  Região: %s     R2  Instalação: %s",
                     (const char *[]){"Todas", "Global", "USA", "EUR", "JPN"}[region_filter],
                     (const char *[]){"Todos", "Detectada", "Não detectada"}[compatibility_filter]);
            label(42, 405, 14, LAVENDER, filters);
        }
        const unsigned first = selection / 3 * 3;
        for (unsigned i = first; i < first + 3 && i < count; ++i)
            card(&catalog[indices[i]], indices[i], 42 + 259 * (int)(i - first), i == selection);
        return;
    }
    if (tab == DOWNLOADS) { downloads(state); return; }
    if (tab == INSTALLED) {
        char line[76];
        snprintf(line, sizeof line, "%u títulos identificados | Quadrado: atualizar", installed_count);
        label(42, 116, 17, CYAN, installed_readable ? line : "Acesso à lista de jogos indisponível.");
        const unsigned first = selection / 3 * 3;
        for (unsigned i = first; i < first + 3 && i < installed_count; ++i) {
            int y = 155 + 80 * (int)(i - first);
            panel(42, y, 765, 70, i == selection ? 0x30466aff : PANEL, PANEL);
            cover(&installed_art[i], i - first, 52, y + 4, 112, 61);
            snprintf(line, sizeof line, "%.50s", installed[i].title);
            label(172, y + 12, 17, WHITE, line);
            snprintf(line, sizeof line, "%s  %s", installed[i].id, installed[i].version);
            label(643, y + 7, 13, LAVENDER, line);
        }
        if (!installed_count && installed_readable) label(42, 166, 18, MUTED, "Nenhum título identificado.");
        return;
    }
    if (tab == STORAGE) {
        label(43, 131, 24, WHITE, "Disco interno");
        label(43, 176, 18, MUTED, "Espaço livre atualizado no painel superior.");
        label(43, 208, 18, MUTED, "A instalação pode precisar de espaço além do PKG.");
        label(43, 262, 18, CYAN, "X  Abrir limpeza");
        return;
    }
    if (tab == CLEANUP) {
        label(42, 117, 17, MUTED, "Remova arquivos parciais gerados pelo PS3 BOLADÃO.");
        static unsigned indices[GAME_COUNT];
        unsigned count = 0;
        for (unsigned j = 0; j < GAME_COUNT; ++j)
            if (catalog[j].id) indices[count++] = j;
        for (unsigned i = 0; i < 5 && selection / 5 * 5 + i < count; ++i) {
            const unsigned index = indices[selection / 5 * 5 + i];
            int y = 151 + 43 * (int)i;
            char size[32];
            format_size(size, sizeof size, package_bytes(&catalog[index], true));
            panel(42, y, 765, 38, selection / 5 * 5 + i == selection ? 0x30466aff : PANEL, PANEL);
            label(52, y + 7, 16, WHITE, catalog[index].name);
            label(653, y + 7, 16, CYAN, size);
        }
        label(42, 380, 15, LAVENDER, "Para remover um jogo instalado: XMB > Jogo > Triângulo > Excluir.");
        return;
    }
    if (tab == SOURCES) {
        label(42, 120, 18, WHITE, "Escolha uma biblioteca");
        const unsigned first = selection / 5 * 5;
        for (unsigned i = first; i < first + 5 && i < SOURCE_COUNT; ++i) {
            unsigned count = 0;
            for (unsigned j = 0; j < BUNDLED_COUNT; ++j)
                if (!i || game_library(&catalog[j]) == i) ++count;
            if (!i)
                for (unsigned j = 2; j < SOURCE_COUNT - 1; ++j) count += sources[j].count;
            if (i && sources[i - 1].count) count = sources[i - 1].count;
            char row[88], stamp[32] = "";
            if (source_updated[i]) {
                struct tm *date = gmtime(&source_updated[i]);
                if (date) strftime(stamp, sizeof stamp, "%d/%m/%Y UTC", date);
            }
            const char *status = i && importing == i ? "Importando..." :
                source_failed[i] ? "Falhou | cópia local preservada" :
                *stamp ? stamp : i >= 3 && !*source_urls[i] ? "X  Cadastrar URL" : "Local";
            const char *name = *library_names[i] ? library_names[i] : "Adicionar fonte pessoal";
            snprintf(row, sizeof row, "%.29s   |   %u títulos   |   %.30s", name, count, status);
            int y = 151 + 46 * (int)(i - first);
            panel(42, y, 765, 40, i == selection ? CYAN : PANEL, PANEL);
            panel(48, y + 6, 33, 28, palette[i % 3], PANEL);
            label(56, y + 10, 14, WHITE, i < 3 ? "PS" : "+");
            label(94, y + 8, 16, i == selection ? CYAN : WHITE, row);
        }
        label(42, 389, 15, CYAN, "X  Importar    Quadrado  Abrir local    Triângulo  Editar URL pessoal");
        char page[32];
        snprintf(page, sizeof page, "Página %u/%u", first / 5 + 1, (SOURCE_COUNT + 4) / 5);
        label(42, 410, 14, MUTED, page);
        return;
    }
    if (tab == COMMERCIAL) {
        static unsigned indices[COMMERCIAL_COUNT];
        const unsigned count = commercial_list(indices);
        char line[100];
        snprintf(line, sizeof line, "[%s] + %c  |  %u fichas  |  Página %u/%u",
                 search, alphabet[letter], count, count ? selection / 5 + 1 : 0, (count + 4) / 5);
        label(42, 119, 17, CYAN, line);
        label(42, 143, 14, MUTED, "Consulta | Cima/Baixo: letra  Quadrado: inserir  Triângulo: apagar");
        const unsigned first = selection / 5 * 5;
        for (unsigned i = first; i < first + 5 && i < count; ++i) {
            const int y = 172 + 46 * (int)(i - first);
            const unsigned item = indices[i];
            panel(42, y, 765, 40, i == selection ? CYAN : PANEL, PANEL);
            snprintf(line, sizeof line, "%.58s", commercial[item].name);
            label(54, y + 9, 17, WHITE, line);
            label(696, y + 9, 14, MUTED, commercial[item].id);
        }
        label(42, 409, 15, MUTED, "Dados Wikidata | Downloads autorizados ficam em Bibliotecas.");
        return;
    }
    if (tab == HELP) {
        const char *steps[] = {
            "1. L1 e R1 trocam de seção. X confirma. Círculo volta.",
            "2. Abra Biblioteca e escolha um jogo.",
            "3. Pressione X para baixar e acompanhe em Downloads.",
            "4. Mantenha o aplicativo aberto durante o download.",
            "5. Instale pelo Gerenciador de Pacotes no XMB.",
            "6. Em Limpeza, apague arquivos parciais se faltar espaço."
        };
        for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i)
            label(42, 133 + 34 * (int)i, 17, i % 2 ? MUTED : WHITE, steps[i]);
        return;
    }
    label(42, 131, 21, WHITE, "Diagnóstico local");
    label(42, 156, 15, MUTED, "Modelo, firmware e HEN/CFW: não identificados.");
    label(42, 180, 17, loaded_storage ? CYAN : WARNING,
          loaded_storage ? "Disco interno acessível" : "BOL-010  Disco interno indisponível");
    label(42, 222, 16, MUTED, "Teste de rede disponível ao baixar um título.");
    if (state.code) {
        char line[78];
        snprintf(line, sizeof line, "Último erro: BOL-%03d | Detalhe %08X", state.code, (unsigned)state.detail);
        label(42, 267, 17, WARNING, line);
    }
}

static void change_page(unsigned page)
{
    previous_tab = tab;
    tab = page;
    selection = page == SOURCES ? source_selection : 0;
    if (page == LIBRARY || page == SEARCH || page == COMMERCIAL || page == PKGI) {
        library_filter = region_filter = compatibility_filter = 0;
        *search = 0;
    }
    selected_game = -1;
    *notice = 0;
    if (page == INSTALLED) refresh_installed();
}

static unsigned dequeue(unsigned position)
{
    const unsigned index = pending[position];
    --pending_count;
    memmove(pending + position, pending + position + 1,
            (pending_count - position) * sizeof pending[0]);
    return index;
}

static void next_download(void)
{
    while (pending_count) {
        const unsigned index = dequeue(0);
        if (!*catalog[index].url || game_installed(&catalog[index]) || package_bytes(&catalog[index], false)) continue;
        active_game = (int)index;
        queue_save(false);
        transfer_start(&catalog[index]);
        return;
    }
    queue_save(true);
}

static void open_library(unsigned source)
{
    change_page(LIBRARY);
    library_filter = source;
}

static bool can_import(void)
{
    const Transfer state = transfer_snapshot();
    if (!importing && online_requested < 0 && !pending_count &&
        (active_game < 0 || state.state == COMPLETE || state.state == EXPORTED) && !busy(state)) return true;
    snprintf(notice, sizeof notice, "Conclua ou remova a fila antes de atualizar.");
    return false;
}

static void update_online_cover(Transfer state)
{
    if (online_requested >= 0 && !busy(state)) {
        if (state.state == COMPLETE &&
            artwork_jpeg(APP_DATA "/cover.incoming.jpg", online_cover)) {
            online_ready = online_requested;
            memset(cover_game, 0, sizeof cover_game);
        }
        remove(APP_DATA "/cover.incoming.jpg");
        online_attempted = online_requested;
        online_requested = -1;
    }
    if (selected_game < (int)PKGI_FIRST || online_attempted == selected_game ||
        online_ready == selected_game || online_requested >= 0 || importing ||
        active_game >= 0 || pending_count || busy(state)) return;
    const Game *game = &catalog[selected_game];
    if (game_installed(game)) return;
    const char *language = !strcmp(game->region, "USA") ? "US" :
        !strcmp(game->region, "JPN") ? "JA" : "EN";
    char url[128];
    snprintf(url, sizeof url, "https://art.gametdb.com/ps3/cover/%s/%s.jpg", language, game->title_id);
    if (transfer_cover(url)) online_requested = selected_game;
}

static void import_source(unsigned source, const char *url)
{
    if (!can_import()) return;
    if (!transfer_library(url)) {
        snprintf(notice, sizeof notice, "Não foi possível iniciar a importação.");
        return;
    }
    active_game = -1;
    importing = source;
    source_failed[source] = false;
}

static void finish_import(Transfer state)
{
    const unsigned source = importing;
    if (!source || busy(state)) return;
    importing = 0;
    char path[128];
    source_path(path, sizeof path, source, "tsv");
    const char *temp = APP_DATA "/library.incoming";
    if (state.state == COMPLETE && library_read(temp, &incoming) && !rename(temp, path)) {
        mount_source(source, &incoming);
        mark_duplicates();
        source_updated[source] = time(NULL);
        if (tab == SOURCES && selection == source) open_library(source);
    } else {
        source_failed[source] = true;
        remove(temp);
        snprintf(notice, sizeof notice, "Falha na importação. Abra a cópia local com Quadrado.");
    }
}

static bool save_url(unsigned source, const char *url)
{
    char path[128], temp[128];
    source_path(path, sizeof path, source, "url");
    source_path(temp, sizeof temp, source, "tmp");
    FILE *file = fopen(temp, "wb");
    if (!file) return false;
    const bool ok = fprintf(file, "%s\n", url) > 0;
    return !fclose(file) && ok && !rename(temp, path);
}

static void edit_source(unsigned source)
{
    if (!can_import()) return;
    static uint16_t prompt[] = {'U','R','L',' ','d','a',' ','b','i','b','l','i','o','t','e','c','a',0};
    memset(osk_initial, 0, sizeof osk_initial);
    const unsigned limit = sizeof osk_initial / sizeof osk_initial[0] - 1;
    for (unsigned i = 0; i < limit && source_urls[source][i]; ++i)
        osk_initial[i] = (unsigned char)source_urls[source][i];
    if (sysMemContainerCreate(&osk_memory, 2 * 1024 * 1024)) {
        snprintf(notice, sizeof notice, "Memória indisponível para abrir o teclado.");
        return;
    }
    CellOskDialogParam param = {.allowOskPanelFlg = CELL_OSKDIALOG_PANELMODE_URL,
        .firstViewPanel = CELL_OSKDIALOG_PANELMODE_URL, .prohibitFlgs = CELL_OSKDIALOG_NO_RETURN};
    CellOskDialogInputFieldInfo input = {.message = prompt, .init_text = osk_initial, .limit_length = limit};
    memset(osk_result, 0, sizeof osk_result);
    if (cellOskDialogLoadAsync(osk_memory, &param, &input)) {
        sysMemContainerDestroy(osk_memory);
        snprintf(notice, sizeof notice, "Não foi possível abrir o teclado.");
        return;
    }
    osk_source = source;
}

static void on_input(unsigned primary, unsigned buttons)
{
    if (osk_source) return;
    const Transfer state = transfer_snapshot();
    if (exit_confirm || cleanup >= 0) {
        if (buttons & PAD_CTRL_CROSS) {
            if (exit_confirm) quit = true;
            else if (!busy(state)) {
                int result = remove_partial(&catalog[cleanup]);
                snprintf(notice, sizeof notice, "%s", result == 0 ?
                         "Arquivo parcial removido." : "BOL-016  Falha ao remover arquivo parcial.");
                loaded_storage = storage_free(&free_bytes);
            }
        }
        if (buttons & (PAD_CTRL_CROSS | PAD_CTRL_CIRCLE)) {
            exit_confirm = false;
            cleanup = -1;
        }
        return;
    }
    if (primary & PAD_CTRL_START) { exit_confirm = true; return; }
    if (buttons & PAD_CTRL_L1) { change_page((tab + PAGE_COUNT - 1) % PAGE_COUNT); return; }
    if (buttons & PAD_CTRL_R1) { change_page((tab + 1) % PAGE_COUNT); return; }
    if (buttons & PAD_CTRL_CIRCLE) {
        if (selected_game >= 0) selected_game = -1;
        else if (tab == DOWNLOADS && download_return) {
            tab = download_return_page;
            selection = download_return_selection;
            library_filter = download_return_library;
            download_return = false;
        }
        else if (tab != HOME) change_page(previous_tab == tab ? HOME : previous_tab);
        else exit_confirm = true;
        return;
    }
    if (selected_game >= 0) {
        const Game *game = &catalog[selected_game];
        if ((buttons & PAD_CTRL_CROSS) && game_installed(game)) {
            if (busy(state)) snprintf(notice, sizeof notice, "Conclua o download atual antes de voltar ao XMB.");
            else exit_confirm = true;
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && package_bytes(game, false)) {
            if (busy(state) || importing || pending_count)
                snprintf(notice, sizeof notice, "Conclua a fila antes de preparar o PKG.");
            else if (state.state == EXPORTED && active_game == selected_game) exit_confirm = true;
            else {
                active_game = selected_game;
                if (transfer_export(game)) change_page(DOWNLOADS);
            }
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && !*game->url) {
            snprintf(notice, sizeof notice, "Esta entrada está disponível para consulta.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && online_requested >= 0) {
            transfer_pause();
            snprintf(notice, sizeof notice, "Aguarde a capa parar. Pressione X novamente para baixar.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && !installation_slot_free(game)) {
            snprintf(notice, sizeof notice, "Identificador ocupado ou não verificável. Download bloqueado.");
            return;
        }
        if ((buttons & PAD_CTRL_TRIANGLE) && (unsigned)selected_game < BUNDLED_COUNT) {
            favorites[selected_game] = !favorites[selected_game];
            favorites_io(true);
        }
        if ((buttons & PAD_CTRL_CROSS) && !game_installed(game) && !package_bytes(game, false)) {
            if (importing) {
                snprintf(notice, sizeof notice, "Aguarde a importação da biblioteca.");
                return;
            }
            if (!busy(state)) {
                const int previous = active_game;
                if (previous >= 0 && previous != selected_game && state.state != COMPLETE &&
                    state.state != EXPORTED && !package_bytes(&catalog[previous], false)) {
                    if (pending_count == QUEUE_LIMIT) return;
                    pending[pending_count++] = (unsigned)previous;
                }
                active_game = selected_game;
                for (unsigned i = 0; i < pending_count; ++i) {
                    if (pending[i] == (unsigned)selected_game) { dequeue(i); break; }
                }
                queue_save(false);
                transfer_start(game);
            } else if (active_game != selected_game) {
                bool queued = false;
                for (unsigned i = 0; i < pending_count; ++i)
                    queued = queued || pending[i] == (unsigned)selected_game;
                if (!queued && pending_count < QUEUE_LIMIT)
                    pending[pending_count++] = (unsigned)selected_game;
                queue_save(false);
            }
            download_return_page = tab;
            download_return_selection = selection;
            download_return_library = library_filter;
            download_return = true;
            change_page(DOWNLOADS);
        }
        return;
    }
    if (tab == SOURCES) {
        if ((primary & PAD_CTRL_UP) && selection) --selection;
        if ((primary & PAD_CTRL_DOWN) && selection + 1 < SOURCE_COUNT)
            ++selection;
        source_selection = selection;
        if (buttons & PAD_CTRL_CROSS) {
            if (!selection) open_library(0);
            else if (!*source_urls[selection]) edit_source(selection);
            else import_source(selection, source_urls[selection]);
        } else if (buttons & PAD_CTRL_SQUARE) open_library(selection);
        else if ((buttons & PAD_CTRL_TRIANGLE) && selection >= 3) edit_source(selection);
    } else if (tab == COMMERCIAL) {
        search_input(primary, buttons);
        static unsigned indices[COMMERCIAL_COUNT];
        const unsigned count = commercial_list(indices);
        if ((primary & PAD_CTRL_LEFT) && selection) --selection;
        if ((primary & PAD_CTRL_RIGHT) && selection + 1 < count) ++selection;
    } else if (tab <= FAVORITES || tab == PKGI) {
        static unsigned indices[GAME_COUNT];
        if (tab == SEARCH || tab == PKGI || (tab == LIBRARY && library_filter)) search_input(primary, buttons);
        if (tab == SEARCH || tab == LIBRARY) {
            if (primary & PAD_CTRL_SELECT) { region_filter = (region_filter + 1) % 5; selection = 0; }
            if (buttons & PAD_CTRL_R2) { compatibility_filter = (compatibility_filter + 1) % 3; selection = 0; }
        }
        unsigned count = game_list(indices);
        if ((primary & PAD_CTRL_LEFT) && selection) --selection;
        if ((primary & PAD_CTRL_RIGHT) && selection + 1 < count) ++selection;
        if ((buttons & PAD_CTRL_CROSS) && selection < count) selected_game = (int)indices[selection];
    } else if (tab == DOWNLOADS && !importing) {
        if ((buttons & PAD_CTRL_SQUARE) && !busy(state)) {
            if (active_game >= 0 && state.state != COMPLETE && state.state != EXPORTED) active_game = -1;
            else if (pending_count) dequeue(0);
            queue_save(state.state == COMPLETE || state.state == EXPORTED);
        }
        if (buttons & PAD_CTRL_TRIANGLE) {
            if (busy(state)) transfer_pause();
            else change_page(CLEANUP);
        } else if (buttons & PAD_CTRL_CROSS) {
            if (active_game < 0) next_download();
            else if (state.state == EXPORTED || (state.code == 22 && package_bytes(&catalog[active_game], false)))
                exit_confirm = true;
            else if (state.state == COMPLETE || (state.state == FAILED && package_bytes(&catalog[active_game], false)))
                transfer_export(&catalog[active_game]);
            else if (state.state == FAILED || state.state == PAUSED) transfer_start(&catalog[active_game]);
        }
    } else if (tab == STORAGE && buttons & PAD_CTRL_CROSS) change_page(CLEANUP);
    else if (tab == INSTALLED || tab == CLEANUP) {
        if (tab == INSTALLED && (buttons & PAD_CTRL_SQUARE)) refresh_installed();
        static unsigned indices[GAME_COUNT];
        unsigned count = installed_count;
        if (tab == CLEANUP) {
            count = 0;
            for (unsigned i = 0; i < GAME_COUNT; ++i)
                if (catalog[i].id) indices[count++] = i;
        }
        if (selection >= count) selection = 0;
        if ((primary & PAD_CTRL_UP) && selection) --selection;
        if ((primary & PAD_CTRL_DOWN) && selection + 1 < count) ++selection;
        if (tab == CLEANUP && selection < count && (buttons & PAD_CTRL_CROSS) && !busy(state) &&
            package_bytes(&catalog[indices[selection]], true))
            cleanup = (int)indices[selection];
    }
}

static void system_callback(uint64_t status, uint64_t param, void *context)
{
    (void)param; (void)context;
    if (status == CELL_SYSUTIL_REQUEST_EXITGAME) quit = true;
    if (!osk_source) return;
    if (status == CELL_SYSUTIL_OSKDIALOG_FINISHED) {
        memset(&osk_return, 0, sizeof osk_return);
        osk_return.numCharsResultString = sizeof osk_result / sizeof osk_result[0] - 1;
        osk_return.pResultString = osk_result;
        if (cellOskDialogUnloadAsync(&osk_return))
            snprintf(notice, sizeof notice, "Falha ao fechar o teclado.");
    } else if (status == CELL_SYSUTIL_OSKDIALOG_UNLOADED) {
        const unsigned source = osk_source;
        osk_source = 0;
        sysMemContainerDestroy(osk_memory);
        if (osk_return.result != CELL_OSKDIALOG_INPUT_FIELD_RESULT_OK) return;
        char url[LIBRARY_URL] = "";
        size_t n = 0;
        while (n + 1 < sizeof url && n < sizeof osk_result / sizeof osk_result[0] && osk_result[n]) {
            if (osk_result[n] > 127) break;
            url[n] = (char)osk_result[n];
            ++n;
        }
        if (n == sizeof osk_result / sizeof osk_result[0] || osk_result[n] ||
            !library_https(url) || !save_url(source, url)) {
            snprintf(notice, sizeof notice, "Informe uma URL HTTPS válida de biblioteca.");
            return;
        }
        memcpy(source_urls[source], url, n + 1);
        import_source(source, url);
    }
}

int main(void)
{
    /* Etapa 0: video. Primeira tela (0%) antes de qualquer leitura de
       catalogo ou rede. Se o video falhar nao ha como desenhar a tela de
       erro: registra BOL-BOOT-01 no log, se possivel, e sai com codigo 1. */
    bool first_run = false;
    bool startup_complete = false;
    FILE *welcome = NULL;
    const int video = tiny3d_Init(1024 * 1024);
    if (video < 0) {
        FILE *log = fopen(APP_DATA "/boot.log", "wb");
        if (log) {
            fprintf(log, "PS3 BOLADAO 0.4.3-preview boot\n");
            fprintf(log, "erro BOL-BOOT-01 etapa 0: tiny3d_Init=%d\n", video);
            fflush(log);
            fsync(fileno(log));
            fclose(log);
        }
        return 1;
    }
    boot_log_file = fopen(APP_DATA "/boot.log", "wb");
    boot_log("PS3 BOLADAO 0.4.3-preview boot");
    boot_log("etapa 0 video: tiny3d_Init=%d", video);
    /* Se o log nao abrir, o app continua: a tela de loading vale. */
    if (!boot_progress_to(0, 0, 1, "Ligando o vídeo")) goto shutdown;
    if (!boot_progress_to(0, 1, 1, "Vídeo pronto")) goto shutdown;

    /* Etapa 1: fonte. A textura da fonte usa 229504 bytes; 512 KiB basta.
       A porcentagem e desenhada em digitos neon, sem depender da fonte. */
    if (!boot_progress_to(1, 0, 1, "Preparando fonte e capas")) goto shutdown;
    boot_log("etapa 1 fonte: inicio");
    unsigned char *texture = tiny3d_AllocTexture(512 * 1024);
    if (texture) {
        ResetFont();
        unsigned char *next = AddFontFromBitmapArray(bitmap, texture, 32, 255,
                                                     16, 32, 8, BIT7_FIRST_PIXEL);
        SetCurrentFont(0);
        SetFontZ(0.0f);
        font_ready = true;
        boot_log("etapa 1 fonte: ok, textura usada=%ld bytes",
                 (long)(next - texture));
    } else {
        boot_warn(BOL_BOOT_FONT, 1, "Fonte indisponível",
                  "A memória de vídeo da fonte não foi alocada. Os textos "
                  "podem não aparecer; a porcentagem e a barra funcionam.");
    }
    cover_memory = tiny3d_AllocTexture(3 * COVER_BYTES);
    boot_log("etapa 1 capas: %s", cover_memory ? "ok" : "sem memoria RSX");
    if (!cover_memory)
        boot_warn(BOL_BOOT_COVERS, 1, "Capas indisponíveis",
                  "A memória de vídeo das capas não foi alocada. Os jogos "
                  "aparecem sem capa nesta sessão.");
    if (!boot_progress_to(1, 1, 1, font_ready ? "Fonte pronta" : "Seguindo sem fonte"))
        goto shutdown;

    /* Etapa 2: controle e callback do sistema (slot 0; o tiny3d usa o 3). */
    if (!boot_progress_to(2, 0, 1, "Preparando o controle")) goto shutdown;
    boot_log("etapa 2 controle: inicio");
    const int pad = ioPadInit(7);
    pad_ready = pad == 0;
    const int callback = cellSysutilRegisterCallback(0, system_callback, NULL);
    callback_ready = callback == 0;
    boot_log("etapa 2 controle: ioPadInit=%d callback=%d", pad, callback);
    if (!pad_ready) {
        snprintf(notice, sizeof notice, "Controle indisponivel. Use o botao PS para sair.");
        boot_warn(BOL_BOOT_PAD, 2, "Controle indisponível",
                  "O controle não respondeu na abertura. Confira a conexão "
                  "dele; o botão PS volta ao XMB.");
    }
    if (!callback_ready)
        boot_warn(BOL_BOOT_CALLBACK, 2, "Botão PS sem confirmação",
                  "O aviso de saída do sistema não foi registrado. Use "
                  "Start ou Círculo dentro do app para voltar ao XMB.");
    if (!boot_progress_to(2, 1, 1, pad_ready ? "Controle pronto" : "Sem controle"))
        goto shutdown;

    /* Etapas 3 a 6: leitura local limitada, na thread principal, com a
       porcentagem avancando so pelo trabalho ja feito. Sem thread de
       startup: se algo travar, a tela e a ultima linha do boot.log
       identificam a etapa. Start/Circulo/PS sai entre etapas. */
    if (!boot_progress_to(3, 0, 1, "Procurando jogos no console")) goto shutdown;
    boot_log("etapa 3 instalados: inicio");
    refresh_installed();
    boot_log("etapa 3 instalados: %u titulos, leitura %s", installed_count,
             installed_readable ? "ok" : "indisponivel");
    if (!installed_readable)
        boot_warn(BOL_BOOT_INSTALLED, 3, "Jogos instalados ilegíveis",
                  "Não foi possível ler a lista de jogos instalados. "
                  "Nada foi alterado; o menu abre sem essa lista.");
    {
        char detail[64];
        snprintf(detail, sizeof detail, "%u título(s) instalado(s)", installed_count);
        if (!boot_progress_to(3, 1, 1, detail)) goto shutdown;
    }

    if (!boot_progress_to(4, 0, SOURCE_COUNT - 1, "Lendo cópias locais"))
        goto shutdown;
    boot_log("etapa 4 bibliotecas: inicio");
    load_library_sources();
    boot_log("etapa 4 bibliotecas: ok");
    if (boot_exit_requested()) goto shutdown;
    if (!boot_progress_to(4, SOURCE_COUNT - 1, SOURCE_COUNT - 1,
                          "Bibliotecas prontas"))
        goto shutdown;

    if (!boot_progress_to(5, 0, 1, "Lendo o catálogo local do PKGi"))
        goto shutdown;
    boot_log("etapa 5 pkgi: inicio");
    load_pkgi();
    boot_log("etapa 5 pkgi: ok");
    {
        char detail[80];
        if (pkgi_count)
            snprintf(detail, sizeof detail, "%u jogo(s) no catálogo PKGi%s",
                     pkgi_count, pkgi_truncated ? " (limite atingido)" : "");
        else
            snprintf(detail, sizeof detail, "%s", pkgi_present
                     ? "Catálogo PKGi vazio" : "PKGi não encontrado (opcional)");
        if (!boot_progress_to(5, 1, 1, detail)) goto shutdown;
    }

    if (!boot_progress_to(6, 0, 1, "Lendo favoritos e fila")) goto shutdown;
    boot_log("etapa 6 favoritos e fila: inicio");
    favorites_io(false);
    queue_load();
    boot_log("etapa 6 favoritos e fila: %u na fila", pending_count);
    startup_complete = true;
    {
        char detail[64];
        snprintf(detail, sizeof detail, "%u download(s) na fila", pending_count);
        if (!boot_progress_to(6, 1, 1, detail)) goto shutdown;
    }

    /* Etapa 7: menu. Abre mesmo sem rede, sem catalogo ou sem PKGi. */
    if (!boot_progress_to(7, 0, 1, "Conferindo o armazenamento")) goto shutdown;
    tab = pkgi_count ? PKGI : HOME;
    welcome = fopen(APP_DATA "/welcome", "rb");
    first_run = welcome == NULL;
    if (welcome) fclose(welcome);
    if (first_run) tab = HELP;
    loaded_storage = storage_free(&free_bytes);
    if (!loaded_storage)
        boot_warn(BOL_BOOT_STORAGE, 7, "Armazenamento não identificado",
                  "Não foi possível medir o espaço livre do disco interno. "
                  "Downloads conferem o espaço de novo antes de começar.");
    boot_log("etapa 7 menu: aba=%u primeira_execucao=%d avisos=%u", tab,
             first_run, boot_warning_count);
    if (!boot_progress_to(7, 1, 1, "Tudo pronto")) goto shutdown;
    if (!boot_hold_100()) goto shutdown;
    if (boot_warning_count && !boot_error_screen(false)) goto shutdown;
    boot_log("abertura concluida: 100%%, avisos=%u", boot_warning_count);

    unsigned last_primary = 0, last_buttons = 0;
    while (!quit) {
        cellSysutilCheckCallback();
        if (frame % 60 == 0) loaded_storage = storage_free(&free_bytes);
        padData data = {0};
        if (ioPadGetData(0, &data) == 0 && data.len > 0) {
            unsigned primary = data.button[PAD_BUTTON_OFFSET_DIGITAL1];
            const unsigned buttons = data.button[PAD_BUTTON_OFFSET_DIGITAL2];
            if (data.len > PAD_BUTTON_OFFSET_ANALOG_LEFT_Y) {
                unsigned x = data.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_X];
                unsigned y = data.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_Y];
                if (x && x < 65) primary |= PAD_CTRL_LEFT;
                if (x > 191) primary |= PAD_CTRL_RIGHT;
                if (y && y < 65) primary |= PAD_CTRL_UP;
                if (y > 191) primary |= PAD_CTRL_DOWN;
            }
            on_input(primary & ~last_primary, buttons & ~last_buttons);
            last_primary = primary; last_buttons = buttons;
        }
        Transfer state = transfer_snapshot();
        update_online_cover(state);
        if (importing) finish_import(state);
        else if (active_game >= 0 && state.state == COMPLETE) {
            static int saved_completed = -1;
            if (pending_count) { next_download(); state = transfer_snapshot(); }
            else if (saved_completed != active_game) { queue_save(true); saved_completed = active_game; }
        }
        frame_begin(boot_tints[7]);
        panel(0, 0, 848, 512, 0x0a1023ff, 0x161335ff);
        nav();
        content(state);
        if (*notice) label(42, 427, 14, WARNING, notice);
        panel(32, 456, 785, 28, PANEL, PANEL);
        label(44, 461, 15, LAVENDER, "L1/R1  Seções    X  Confirmar    Círculo  Voltar    Start  Sair");
        if (exit_confirm || cleanup >= 0) {
            panel(108, 158, 632, 170, CYAN, 0x855bfaff);
            panel(112, 162, 624, 162, 0x141f3aff, 0x10172eff);
            label(132, 182, 23, WHITE, cleanup >= 0 ? "Remover arquivo parcial?" : "Sair do aplicativo?");
            label(132, 226, 16, MUTED, cleanup >= 0 ? catalog[cleanup].name :
                  busy(state) ? "Sair interrompe o download atual." : "Você voltará ao menu do PS3.");
            label(132, 270, 17, CYAN, "X  Confirmar    Círculo  Cancelar");
        }
        tiny3d_Flip();
        ++frame;
    }
shutdown:
    boot_log("encerrando: quit=%d", quit);
    transfer_shutdown();
    if (startup_complete)
        queue_save(active_game >= 0 && package_bytes(&catalog[active_game], false));
    free(pkgi_games);
    if (first_run) {
        welcome = fopen(APP_DATA "/welcome", "wb");
        if (welcome) fclose(welcome);
    }
    if (callback_ready) cellSysutilUnregisterCallback(0);
    if (pad_ready) ioPadEnd();
    if (boot_log_file) fclose(boot_log_file);
    return 0;
}
