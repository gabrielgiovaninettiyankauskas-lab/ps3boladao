#include "transfer.h"
#include "game_flow.h"
#include "diagnostic.h"
#include "library.h"
#include "pkgi.h"
#include "artwork.h"
#include "boot_progress.h"
#include "text_encoding.h"
#include "search_suggest.h"
#include "search_mode.h"
#include "cover_url.h"
#include <cell/sysutil_oskdialog.h>
#include <sys/memory.h>
#include <tiny3d.h>
#include <libfont.h>
#include <io/pad.h>
#include <cell/sysutil.h>
#include <sys/process.h>
#include <sys/lv2_syscall.h>
#include <sys/stat.h>
#include <ctype.h>
#include <math.h>
#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <stdarg.h>
#include <stddef.h>
#include <unistd.h>

/* 1 MiB de stack para a thread principal: as telas usam buffers locais
   grandes e a inicialização roda nela, em etapas, sem thread auxiliar. */
SYS_PROCESS_PARAM(1001, 0x100000);

/* 0.5.3: os 7 jogos iniciais embutidos sairam do app a pedido do
   usuario ("so jogo bom"). Nenhum titulo embutido e compilado,
   empacotado com capa, contado ou mostrado; a vitrine/busca e o
   catalogo lido no console (PKGi) e Meus jogos sao os instalados.
   O placeholder zerado so mantem os indices das fontes importadas. */
static const Game bundled[1] = {{0}};
static const struct { const char *id, *name; unsigned platform; } commercial[] = {
#include "commercial.h"
};
#define COMMERCIAL_COUNT (sizeof commercial / sizeof commercial[0])
static const struct { const char *key, *us, *eu; } cover_map[] = {
#include "cover-map.h"
};
static unsigned char bitmap[] = {
#include "font.h"
};
#define BUNDLED_COUNT 0
#define SOURCE_COUNT 11
#define PKGI_FIRST (BUNDLED_COUNT + (SOURCE_COUNT - 1) * LIBRARY_LIMIT)
#define GAME_COUNT (PKGI_FIRST + PKGI_LIMIT)
#define QUEUE_LIMIT 24
#define LIST_LIMIT 256
#define WHITE 0xf2f4ffff
#define MUTED 0x9fb0c3ff
#define CYAN 0x6fd3e7ff
#define PANEL 0x162033ff
#define LAVENDER 0xb8c4d6ff
#define WARNING 0xe8b48cff

static const uint32_t palette[] = {0x5b6ee1ff, 0x2e7f8fff, 0x6b5b95ff};
typedef enum { HOME, LIBRARY, SEARCH, FAVORITES, DOWNLOADS, INSTALLED, STORAGE,
               CLEANUP, SOURCES, PKGI, COMMERCIAL, HELP, DIAG, PAGE_COUNT } Page;
static const char *tabs[] = {
    "Biblioteca", "Fontes importadas", "Pesquisar", "Favoritos", "Downloads", "Meus jogos",
    "Armazenamento", "Limpeza", "Bibliotecas", "Jogos do PKGi", "Referência", "Tutorial", "Meu PS3"
};
static char library_names[SOURCE_COUNT][48] = {
    "Todos os jogos", "Brewology", "PS3 World", "Fonte pessoal 1", "Fonte pessoal 2"
};
static char source_urls[SOURCE_COUNT][LIBRARY_URL] = {"",
    "https://ps3boladao.netlify.app/bibliotecas/brewology-v2.json",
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
    return 1 + (i - BUNDLED_COUNT) / LIBRARY_LIMIT;
}
typedef struct { char id[10], title[96], version[12]; } Installed;
static Installed installed[LIST_LIMIT];
static Game installed_art[LIST_LIMIT];
static unsigned installed_count, selection, tab, previous_tab;
static unsigned download_return_page, download_return_selection, download_return_library;
static bool download_return;
static int selected_game = -1, active_game = -1, cleanup = -1;
static unsigned variant_selection;
static int variant_for = -1;
static unsigned pending[QUEUE_LIMIT + 1], pending_count;
static bool cancel_active, start_after_cover;
static int deferred_game = -1, auto_install_prompt = -1;
static bool edition_hint[PKGI_LIMIT];
static void on_input(unsigned primary, unsigned buttons);
static bool favorites[GAME_COUNT], installed_readable, quit, loaded_storage, exit_confirm;
static bool font_ready, pad_ready, callback_ready;
static FILE *boot_log_file;
static void boot_log(const char *format, ...);
static void queue_save(bool completed);
static void use_variant(unsigned index, const PkgiGame *variant);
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
static char search[41], notice[128];
static bool search_results;       /* lista vertical de resultados aberta */
static bool search_focus;         /* caixa Pesquisar selecionada */
static bool search_editing;       /* teclado aberto (modo proprio) */
static char search_before[sizeof search]; /* termo p/ cancelar */
static bool search_results_before;
static unsigned keyboard_selection;
static unsigned suggestion_selection; /* sugestao em foco (top10) */
static bool suggestion_focus;         /* X abre a sugestao direto */
static unsigned frame;
static uint64_t free_bytes;
#define COVER_SLOTS 10 /* sugestoes top10 e lista vertical, tudo com capa */
static unsigned char *cover_memory;
static const Game *cover_game[COVER_SLOTS];
static char cover_slot_id[COVER_SLOTS][10];
static char cover_request_id[10], cover_ready_id[10];
static bool cover_valid[COVER_SLOTS];
static int online_requested = -1, online_ready = -1, online_attempted = -1;
static unsigned char online_cover[COVER_BYTES];
static int cover_target = -1;          /* jogo PKGi em foco (vitrine/catalogo) */
static unsigned cover_target_frame;    /* debounce da busca de capa online */
static int visible_covers[COVER_SLOTS] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
static unsigned visible_covers_frame;
static unsigned cover_retry_frame[GAME_COUNT];
static bool cover_attempted[GAME_COUNT];     /* nao repetir rede por jogo */
static int cover_cancelled = -1;  /* busca cancelada ao trocar de pagina */
static unsigned cover_stage;      /* 0 leve, 1 original, 2 por nome */
static int cover_stage_game = -1; /* jogo da cadeia de fontes atual */
static unsigned cover_next_frame; /* respiro entre buscas de capa */
/* Desempenho (lag fisico 0.5.1): rank de destaque pre-calculado uma
   vez e lista de jogos em cache; antes game_list() rodava a cada frame
   normalizando ~3 mil nomes x 64 ranks. */
static signed char highlight_cache[GAME_COUNT];
static unsigned list_generation = 1;
static unsigned platform_filter = PKGI_PS3;
static unsigned platform_counts[4], pkgi_platform_total[4];
static bool platform_focus, available_only = true;
static const char *installed_variant_id[PKGI_LIMIT];
static void index_installed_variants(void);
static int installed_after_handoff = -1;
static bool xmb_wait_system;
static int xmb_reason; /* 1: instalar, 2: jogar clássico */
static int xmb_game = -1;
static char xmb_pkg_path[160];
static unsigned public_counts[4];
static unsigned pkgi_installable;            /* itens com endereço de pacote compatível */
static char pkgi_found_dir[128];       /* onde o catalogo PKGi foi achado */
static unsigned pkgi_searched;         /* pastas candidatas verificadas */
static PkgiDiag pkgi_diag;
static int cpu_temp = -1, rsx_temp = -1; /* graus C, -1 = indisponivel */
static unsigned temp_frame;

/* Temperatura CPU/RSX igual ao PKGi: syscall LV2 383
   (sys_game_get_temperature; 0=CPU, 1=RSX, valor no byte alto).
   Somente leitura; em HEN sem permissao retorna erro e a UI mostra
   estado honesto, sem inventar numero. */
static int32_t sys_game_get_temperature(uint32_t device, uint32_t *temp)
{
    lv2syscall2(383, device, (uint64_t)(uintptr_t)temp);
    return_to_user_prog(int32_t);
}
static void update_temperatures(void)
{
    if (frame - temp_frame < 120 && temp_frame) return;
    temp_frame = frame ? frame : 1;
    uint32_t value = 0;
    cpu_temp = sys_game_get_temperature(0, &value) == 0 && value >> 24
               ? (int)(value >> 24) : -1;
    value = 0;
    rsx_temp = sys_game_get_temperature(1, &value) == 0 && value >> 24
               ? (int)(value >> 24) : -1;
}


static void source_path(char *path, size_t capacity, unsigned source, const char *extension)
{
    snprintf(path, capacity, "%s/library-%u.%s", APP_DATA, source, extension);
}

static void mark_duplicates(void)
{
    memset(duplicate, 0, sizeof duplicate);
    for (size_t i = BUNDLED_COUNT; i < PKGI_FIRST; ++i) {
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
    ++list_generation;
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
    (void)bundled; /* sem catalogo embutido na 0.5.3 */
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
                         "A cópia local da biblioteca %u está corrompida e foi "
                         "ignorada. Importe a fonte de novo em Bibliotecas.", source);
                boot_warn(BOL_BOOT_LIBRARY, 4, "Biblioteca local ignorada", message);
            }
        }
    }
    /* Pacotes públicos verificados já vêm com o instalador. Mesclar em RAM,
       sem tocar nas cópias locais nem nas configurações existentes. */
    for (unsigned source = 1; source <= 2; ++source) {
        char path[128];
        snprintf(path, sizeof path, "%s/catalogo-padrao-%u.json", APP_DATA, source);
        if (!library_read(path, &incoming)) continue;
        Library *local = &sources[source - 1];
        if (!local->count) { mount_source(source, &incoming); continue; }
        for (unsigned i = 0; i < incoming.count && local->count < LIBRARY_LIMIT; ++i) {
            bool exists = false;
            for (unsigned j = 0; j < local->count; ++j)
                if (!strcmp(local->items[j].title, incoming.items[i].title) ||
                    !strcmp(local->items[j].id, incoming.items[i].id)) { exists = true; break; }
            if (!exists) local->items[local->count++] = incoming.items[i];
        }
        mount_source(source, local);
        boot_log("biblioteca %u: %u títulos após mesclar padrão", source, local->count);
    }
    mark_duplicates();
}

static bool pkgi_try_dir(const char *directory)
{
    char path[192];
    struct stat info;
    snprintf(path, sizeof path, "%s/pkgi_games.txt", directory);
    bool present = !stat(path, &info);
    snprintf(path, sizeof path, "%s/pkgi.txt", directory);
    present = present || !stat(path, &info);
    for (unsigned platform = 1; platform <= 3; ++platform) {
        snprintf(path, sizeof path, "%s/pkgi_ps%u.txt", directory, platform);
        present = present || !stat(path, &info);
    }
    ++pkgi_searched;
    if (!present) return false;
    bool truncated = false;
    PkgiDiag diag;
    const unsigned count = pkgi_read_diag(directory, pkgi_games, &truncated, &diag);
    boot_log("pkgi: %s arquivos=%u linhas=%u jogos=%u antes_dedup=%u formato=%d "
             "rej formato=%u tipo=%u id=%u nome=%u desconhecido=%d",
             directory, diag.files, diag.rows, count, diag.before_dedup,
             diag.format_ok, diag.rej_format, diag.rej_type, diag.rej_id,
             diag.rej_name, diag.unknown_accepted);
    if (!count && *diag.reason)
        boot_log("pkgi: %s | exemplo mascarado: %s", diag.reason, diag.sample);
    if (!*pkgi_found_dir || count) {
        snprintf(pkgi_found_dir, sizeof pkgi_found_dir, "%s", directory);
        pkgi_diag = diag;
        pkgi_present = true;
    }
    if (!count) return false;
    pkgi_count = count;
    pkgi_truncated = truncated;
    return true;
}

static void load_pkgi(void)
{
    pkgi_games = calloc(PKGI_LIMIT, sizeof *pkgi_games);
    if (!pkgi_games) {
        boot_log("pkgi: sem memoria para o catalogo; seguindo sem ele");
        boot_warn(BOL_BOOT_PKGI_MEMORY, 5, "Catálogo PKGi indisponível",
                  "Não houve memória para o catálogo do PKGi. O app abre sem "
                  "ele; reinicie o console e tente de novo.");
        return;
    }
    /* Caminhos reais de leitura (somente leitura): pasta padrao do PKGi,
       qualquer outra pasta de app com os arquivos do catalogo (instalacoes
       com outro TITLE_ID), a raiz do app PKGi e raizes USB comuns. */
    bool found = pkgi_try_dir("/dev_hdd0/game/NP00PKGI3/USRDIR");
    if (!found) {
        DIR *dir = opendir("/dev_hdd0/game");
        if (dir) {
            struct dirent *entry;
            while (!found && (entry = readdir(dir))) {
                if (strlen(entry->d_name) != 9 ||
                    !strcmp(entry->d_name, "BOLD00001") ||
                    !strcmp(entry->d_name, "NP00PKGI3")) continue;
                char candidate[128];
                snprintf(candidate, sizeof candidate, "/dev_hdd0/game/%s/USRDIR",
                         entry->d_name);
                found = pkgi_try_dir(candidate);
            }
            closedir(dir);
        }
    }
    if (!found) found = pkgi_try_dir("/dev_hdd0/game/NP00PKGI3");
    if (!found) found = pkgi_try_dir("/dev_usb000");
    if (!found) found = pkgi_try_dir("/dev_usb001");
    for (unsigned i = 0; i < pkgi_count; ++i) {
        PkgiGame *item = &pkgi_games[i];
        edition_hint[i] = item->no_rap_declared;
        catalog[PKGI_FIRST + i] = (Game){.id = item->local_id, .title_id = item->id,
            .name = item->name, .author = "PKGi PS3", .category = (const char *[]){"Jogo", "Jogo PS1", "Jogo PS2", "Jogo PS3"}[item->platform], .description = "",
            .version = "", .url = item->url, .source = "", .notice = "",
            .expected_size = item->bytes, .region = item->region, .sha256 = item->sha256};
    }
    for (unsigned i = 0; i < GAME_COUNT; ++i)
        highlight_cache[i] = catalog[i].id
            ? (signed char)pkgi_highlight_rank(catalog[i].name) : -1;
    ++list_generation;
    {
        static const char *const wanted[] = {
            "GTA IV", "Far Cry 3", "Assassin's Creed Black Flag",
            "GTA V", "Far Cry Blood Dragon" };
        for (int rank = 0; rank < 5; ++rank) {
            const char *found = NULL;
            for (unsigned i = PKGI_FIRST; i < PKGI_FIRST + pkgi_count; ++i)
                if (highlight_cache[i] == rank) { found = catalog[i].name; break; }
            boot_log("destaque %d (%s): %s", rank, wanted[rank],
                     found ? found : "NAO esta no catalogo lido no console");
        }
    }
    pkgi_installable = 0;
    memset(platform_counts, 0, sizeof platform_counts);
    memset(pkgi_platform_total, 0, sizeof pkgi_platform_total);
    for (unsigned i = 0; i < pkgi_count; ++i) {
        ++pkgi_platform_total[pkgi_games[i].platform];
        if (*pkgi_games[i].url) {
            ++pkgi_installable;
            ++platform_counts[pkgi_games[i].platform];
        }
    }
    index_installed_variants();
    boot_log("pkgi: %u jogos (%u com URL, %u filtrados demo/nao-jogo)%s "
             "(pastas verificadas=%u, achado em %s)",
             pkgi_count, pkgi_installable, pkgi_diag.rej_filtered,
             pkgi_truncated ? " (limite atingido)" : "",
             pkgi_searched, *pkgi_found_dir ? pkgi_found_dir : "nenhum lugar");
}

/* z=0 constante em todo o 2D (mesmo z da fonte): com o depth test
   LEQUAL do tiny3d, a ordem de desenho vira a ordem de pintura e
   nenhum elemento fica atras de outro por profundidade. */
static void panel(float x, float y, float w, float h, uint32_t top, uint32_t bottom)
{
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x, y, 0); tiny3d_VertexColor(top);
    tiny3d_VertexPos(x + w, y, 0); tiny3d_VertexColor(top);
    tiny3d_VertexPos(x + w, y + h, 0); tiny3d_VertexColor(bottom);
    tiny3d_VertexPos(x, y + h, 0); tiny3d_VertexColor(bottom);
    tiny3d_End();
}

static bool cover(const Game *game, unsigned slot, float x, float y, float w, float h)
{
    if (!cover_memory || slot >= COVER_SLOTS || !*game->title_id) return false;
    unsigned char *tile = cover_memory + slot * COVER_BYTES;
    /* Casamento capa<->jogo por TITLE ID: slot reutilizado nunca
       desenha a capa do jogo anterior (foto 0.5.3). Cache .v056
       invalida o antigo, possivelmente trocado. */
    if (cover_game[slot] != game ||
        strcmp(cover_slot_id[slot], game->title_id)) {
        cover_game[slot] = game;
        snprintf(cover_slot_id[slot], sizeof cover_slot_id[slot], "%s",
                 game->title_id);
        cover_valid[slot] = false;
        char name[128];
        snprintf(name, sizeof name, "%s/covers/%s.v056.argb", APP_DATA, game->title_id);
        FILE *file = fopen(name, "rb");
        cover_valid[slot] = file && fread(tile, 1, COVER_BYTES, file) == COVER_BYTES;
        if (file) fclose(file);
        if (!cover_valid[slot]) {
            snprintf(name, sizeof name, "%s/covers/%s.png", APP_DATA, game->title_id);
            cover_valid[slot] = artwork_png(name, tile);
        }
        if (!cover_valid[slot]) {
            snprintf(name, sizeof name, "/dev_hdd0/game/%s/ICON0.PNG", game->title_id);
            cover_valid[slot] = artwork_png(name, tile);
        }
        if (!cover_valid[slot] && online_ready >= 0 &&
            game == &catalog[online_ready] &&
            !strcmp(cover_ready_id, game->title_id)) {
            memcpy(tile, online_cover, COVER_BYTES);
            cover_valid[slot] = true;
        }
    }
    if (!cover_valid[slot]) return false;
    tiny3d_SetTexture(0, tiny3d_TextureOffset(tile), COVER_WIDTH, COVER_HEIGHT,
                      COVER_WIDTH * 4, TINY3D_TEX_FORMAT_A8R8G8B8, 1);
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x,y,0); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(0,0);
    tiny3d_VertexPos(x+w,y,0); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(1,0);
    tiny3d_VertexPos(x+w,y+h,0); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(1,1);
    tiny3d_VertexPos(x,y+h,0); tiny3d_VertexColor(WHITE); tiny3d_VertexTexture(0,1);
    tiny3d_End();
    return true;
}

static void label(int x, int y, int size, uint32_t color, const char *utf8)
{
    if (!font_ready) return;
    char display[180];
    boladao_utf8_to_latin1(display, sizeof display, utf8);
    /* Proporcao limpa (pedido fisico): glifo mais largo, sem alongar. */
    SetFontSize(size * 2 / 3, size);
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
   0.4.6: o boot NAO depende do log. As linhas ficam num buffer em
   memoria e so sao gravadas quando o arquivo abre na etapa 2
   (depois de video/callback/pad/fonte/capas). Sem
   fsync por linha: fflush basta durante a abertura; fsync uma vez ao
   concluir o boot e ao encerrar. Se fopen/fsync travava no HEN, ele
   saiu do caminho critico. */
static char boot_log_buffer[8192];
static size_t boot_log_buffered;
static void boot_log(const char *format, ...)
{
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (boot_log_file) {
        fputs(line, boot_log_file);
        fputc('\n', boot_log_file);
        fflush(boot_log_file);
        return;
    }
    size_t n = strlen(line);
    if (boot_log_buffered + n + 1 < sizeof boot_log_buffer) {
        memcpy(boot_log_buffer + boot_log_buffered, line, n);
        boot_log_buffered += n;
        boot_log_buffer[boot_log_buffered++] = '\n';
    }
}
static void boot_log_open(void)
{
    mkdir(APP_DATA, 0777); /* tolera ja existir; erro ignorado */
    rename(APP_DATA "/boot.log", APP_DATA "/boot.previous.log");
    boot_log_file = fopen(APP_DATA "/boot.log", "wb");
    if (!boot_log_file) return;
    if (boot_log_buffered)
        fwrite(boot_log_buffer, 1, boot_log_buffered, boot_log_file);
    boot_log_buffered = 0;
    fflush(boot_log_file);
}
static void boot_log_sync(void)
{
    if (!boot_log_file) return;
    fflush(boot_log_file);
    fsync(fileno(boot_log_file));
}

/* Diagnóstico de operações: somente ID, etapa, código e bytes; nunca URLs,
   chaves, contas ou saves. Mantém uma cópia do último evento entre reinícios. */
static char last_diagnostic[128];
static void diagnostic_record(const char *event, const char *id, Transfer state)
{
    char line[sizeof last_diagnostic];
    if (!diagnostic_format(line, sizeof line, event, id, state)) return;
    snprintf(last_diagnostic, sizeof last_diagnostic, "%s", line);
    boot_log("operacao: %s", line);
    FILE *file = fopen(APP_DATA "/last-operation.tmp", "wb");
    if (file) {
        bool ok = fprintf(file, "%s\n", line) > 0;
        if (!fclose(file) && ok)
            rename(APP_DATA "/last-operation.tmp", APP_DATA "/last-operation.txt");
    }
    struct stat info;
    if (!stat(APP_DATA "/operations.log", &info) && info.st_size >= 65536)
        rename(APP_DATA "/operations.log", APP_DATA "/operations.previous.log");
    file = fopen(APP_DATA "/operations.log", "ab");
    if (file) {
        fprintf(file, "%llu %s\n", (unsigned long long)time(NULL), line);
        fclose(file);
    }
}
static void diagnostic_load(void)
{
    FILE *file = fopen(APP_DATA "/last-operation.txt", "rb");
    if (file) {
        if (fgets(last_diagnostic, sizeof last_diagnostic, file))
            last_diagnostic[strcspn(last_diagnostic, "\r\n")] = 0;
        fclose(file);
    }
}
static void diagnostic_transfer(Transfer state)
{
    static char prior_id[10];
    static Transfer prior;
    if (active_game < 0 || online_requested >= 0 || importing) return;
    const char *id = catalog[active_game].title_id;
    if (state.state != FAILED) { state.code = 0; state.detail = 0; }
    if (diagnostic_changed(prior_id, prior, id, state)) {
        diagnostic_record(diagnostic_state(state.state), id, state);
        snprintf(prior_id, sizeof prior_id, "%s", id);
        prior = state;
    }
}
static void diagnostic_handoff(const char *id)
{
    if (!diagnostic_title(id)) return;
    diagnostic_record("XMB_SOLICITADO", id, (Transfer){0});
    FILE *file = fopen(APP_DATA "/xmb-pending.tmp", "wb");
    if (file) {
        bool ok = fprintf(file, "%s\n", id) > 0;
        if (!fclose(file) && ok)
            rename(APP_DATA "/xmb-pending.tmp", APP_DATA "/xmb-pending.txt");
    }
}

/* Tinta de fundo por etapa (ARGB): evolui sutilmente durante a abertura,
   mantendo o diagnostico por foto da 0.4.2 sem o visual cru dela. */
static const uint32_t boot_tints[BOOT_STAGES] = {
    0xff0d1526, 0xff0d1526, 0xff0d1526, 0xff0d1526,
    0xff0d1526, 0xff0d1526, 0xff0d1526, 0xff0d1526
};
static const char *const boot_names[BOOT_STAGES] = {
    "Vídeo", "Controle", "Fonte e capas", "Lendo jogos instalados",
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
    tiny3d_VertexPos(x1, y1, 0); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x2, y2, 0); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x3, y3, 0); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x4, y4, 0); tiny3d_VertexColor(color);
    tiny3d_End();
}

static void tri(float x1, float y1, float x2, float y2, float x3, float y3,
                uint32_t color)
{
    tiny3d_SetPolygon(TINY3D_TRIANGLES);
    tiny3d_VertexPos(x1, y1, 0); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x2, y2, 0); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x3, y3, 0); tiny3d_VertexColor(color);
    tiny3d_End();
}

static unsigned text_width_est(int size, const char *utf8)
{
    unsigned chars = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; ++p)
        if ((*p & 0xc0) != 0x80) ++chars;
    return chars * (unsigned)(size * 2 / 3);
}

static void label_center(int center_x, int y, int size, uint32_t color,
                         const char *text)
{
    label(center_x - (int)text_width_est(size, text) / 2, y, size, color, text);
}


/* ---- Icones reais dos botoes do controle PS3 (0.5.1) ----
   Desenhados com quads no proprio app, sem imagem externa:
   X cruz azul, Circulo vermelho, Triangulo verde, Quadrado rosa,
   L1/R1/L2/R2/Start/Select como pilulas. */
enum ButtonIcon { BTN_X, BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE,
                  BTN_L1, BTN_R1, BTN_L2, BTN_R2, BTN_START, BTN_SELECT };

static void thick_line(float x1, float y1, float x2, float y2, float w,
                       uint32_t color)
{
    const float dx = x2 - x1, dy = y2 - y1;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.01f) return;
    const float px = -dy / len * w / 2, py = dx / len * w / 2;
    quad4(x1 + px, y1 + py, x2 + px, y2 + py, x2 - px, y2 - py,
          x1 - px, y1 - py, color);
}

static void disc(int cx, int cy, int radius, uint32_t color)
{
    for (int dy = -radius; dy <= radius; ++dy) {
        const int half = (int)sqrtf((float)(radius * radius - dy * dy));
        panel(cx - half, cy + dy, half * 2, 1, color, color);
    }
}

/* Desenha o icone com canto superior esquerdo em (x,y); devolve a largura. */
static int button_icon(int x, int y, enum ButtonIcon kind)
{
    static const char *const pills[] = {"L1", "R1", "L2", "R2",
                                        "START", "SELECT"};
    if (kind >= BTN_L1) {
        const char *text = pills[kind - BTN_L1];
        const int w = kind >= BTN_START ? 52 : 32;
        panel(x, y + 2, w, 18, 0x2a3352ff, 0x171f38ff);
        panel(x, y + 2, w, 2, 0x57ebff88, 0x57ebff88);
        label_center(x + w / 2, y + 5, 12, WHITE, text);
        return w;
    }
    const int cx = x + 11, cy = y + 11;
    disc(cx, cy, 11, 0x39466eff);          /* aro */
    disc(cx, cy, 10, 0x141b31ff);          /* corpo do botao */
    switch (kind) {
    case BTN_X:
        thick_line(cx - 5, cy - 5, cx + 5, cy + 5, 3, 0x5aa9ffff);
        thick_line(cx + 5, cy - 5, cx - 5, cy + 5, 3, 0x5aa9ffff);
        break;
    case BTN_CIRCLE:
        disc(cx, cy, 6, 0xff5a6eff);
        disc(cx, cy, 4, 0x141b31ff);
        break;
    case BTN_TRIANGLE:
        thick_line(cx, cy - 6, cx + 6, cy + 5, 2.6f, 0x3fe08cff);
        thick_line(cx + 6, cy + 5, cx - 6, cy + 5, 2.6f, 0x3fe08cff);
        thick_line(cx - 6, cy + 5, cx, cy - 6, 2.6f, 0x3fe08cff);
        break;
    default: /* BTN_SQUARE */
        panel(cx - 6, cy - 6, 12, 3, 0xff7ad9ff, 0xff7ad9ff);
        panel(cx - 6, cy + 3, 12, 3, 0xff7ad9ff, 0xff7ad9ff);
        panel(cx - 6, cy - 6, 3, 12, 0xff7ad9ff, 0xff7ad9ff);
        panel(cx + 3, cy - 6, 3, 12, 0xff7ad9ff, 0xff7ad9ff);
        break;
    }
    return 22;
}

/* Icone + rotulo curto; devolve o x seguinte (com respiro). */
static int hint(int x, int y, enum ButtonIcon kind, const char *text)
{
    const int w = button_icon(x, y, kind);
    label(x + w + 6, y + 3, 14, LAVENDER, text);
    return x + w + 6 + (int)text_width_est(14, text) + 26;
}

/* Design clean 0.5.3: uma familia so de azul-ardosia, acento ciano
   discreto, sem grade/particulas/brilho competindo. Futurista pela
   composicao e pela tipografia, nao pela saturacao. */
static void boot_background(unsigned stage, bool alert)
{
    (void)stage;
    frame_begin(alert ? 0xff171126 : boot_tints[7]);
    panel(0, 0, 848, 512, alert ? 0x171126ff : 0x0d1526ff,
          alert ? 0x1b142cff : 0x111c30ff);
    panel(42, 24, 764, 1, 0x2b3d5cff, 0x2b3d5cff);
}

static void glow_panel(float x, float y, float w, float h, uint32_t border,
                       uint32_t top, uint32_t bottom)
{
    panel(x, y, w, h, border, border);
    panel(x + 1, y + 1, w - 2, h - 2, top, bottom);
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
        const uint32_t c = on ? color : 0x6fd3e714;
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
        seg_digit(x, y, w, h, (unsigned)(digits[i] - '0'), WHITE);
        x += w + gap;
    }
    seg_percent(x, y + 6, pw, h - 12, CYAN);
}

static void boot_header(void)
{
    label_center(424, 58, 46, WHITE, "PS3 BOLADÃO");
    label_center(424, 112, 17, MUTED, "Seu PS3. Um novo nível.");
    label(758, 34, 13, MUTED, "0.6.9");
    panel(374, 140, 100, 2, CYAN, CYAN);
}

static void draw_boot_screen(unsigned stage, unsigned percent, const char *detail)
{
    if (stage >= BOOT_STAGES) stage = BOOT_STAGES - 1;
    boot_background(stage, false);
    boot_header();
    panel(164, 164, 520, 252, 0x223350ff, 0x223350ff);
    panel(165, 165, 518, 250, 0x121e33ff, 0x101a2cff);
    label_center(424, 184, 20, WHITE, boot_names[stage]);
    draw_percent(percent, 424, 216);
    if (detail && *detail) label_center(424, 314, 15, MUTED, detail);
    const float bar_x = 204, bar_y = 350, bar_w = 440, bar_h = 8;
    panel(bar_x, bar_y, bar_w, bar_h, 0x24344fff, 0x24344fff);
    const float filled = bar_w * (percent > 100 ? 100 : percent) / 100.0f;
    if (filled > 0)
        panel(bar_x, bar_y, filled, bar_h, CYAN, 0x4fa8c9ff);
    for (unsigned i = 0; i < BOOT_STAGES; ++i) {
        const bool lit = percent >= boot_stage_end[i];
        const bool current = i == stage && !lit;
        const uint32_t color = lit ? CYAN : current ? WHITE : 0x2b3d5cff;
        panel(204 + 56 * (int)i, 376, 44, 4, color, color);
    }
    char line[64];
    snprintf(line, sizeof line, "Etapa %u de %u", stage + 1, BOOT_STAGES);
    label_center(424, 438, 14, MUTED, line);
    label_center(424, 464, 14, MUTED,
                 "X  Pular animação    Start ou Círculo  Voltar ao XMB");
    ++boot_anim_frame;
    tiny3d_Flip();
}

/* 0 = nada, 1 = sair (Start/Circulo/PS), 2 = pular (X). */
static int boot_poll(void)
{
    cellSysutilCheckCallback();
    if (quit || tiny3d_ExitRequested()) { quit = true; return 1; }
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
    glow_panel(84, 164, 680, 268, 0xe8b48caa, 0x121e33e8, 0x101a2ce8);
    /* Icone de alerta: triangulo neon com exclamacao em quads. */
    tri(150, 190, 196, 268, 104, 268, 0xe8b48cff);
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
        panel(216, y, 118, 24, 0xe8b48c33, 0xe8b48c33);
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

static bool read_sfo(Installed *item)
{
    bool matching_id = false;
    unsigned char data[8192];
    char path[72];
    snprintf(path, sizeof path, "/dev_hdd0/game/%s/PARAM.SFO", item->id);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    const size_t size = fread(data, 1, sizeof data, file);
    fclose(file);
    if (size < 20 || memcmp(data, "\0PSF", 4)) return false;
    size_t keys = get32(data + 8), values = get32(data + 12), entries = get32(data + 16);
    if (keys >= values || values > size || entries > (size - 20) / 16) return false;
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
        if (!strcmp(name, "TITLE_ID")) matching_id = !strcmp(value, item->id);
        if (!strcmp(name, "TITLE")) snprintf(item->title, sizeof item->title, "%.90s", value);
        if (!strcmp(name, "APP_VER")) snprintf(item->version, sizeof item->version, "%.10s", value);
    }
    return matching_id;
}

static void refresh_installed(void)
{
    installed_count = 0;
    memset(cover_game, 0, sizeof cover_game);
    memset(cover_slot_id, 0, sizeof cover_slot_id);
    DIR *dir = opendir("/dev_hdd0/game");
    installed_readable = dir != NULL;
    if (!dir) return;
    struct dirent *entry;
    while (installed_count < LIST_LIMIT && (entry = readdir(dir))) {
        if (strlen(entry->d_name) != 9 || !strcmp(entry->d_name, "BOLD00001") ||
            !strcmp(entry->d_name, "NP00PKGI3")) continue;
        size_t i = 0;
        while (i < 9 && isalnum((unsigned char)entry->d_name[i])) ++i;
        if (i != 9) continue;
        Installed item = {0};
        char boot_path[72];
        memcpy(item.id, entry->d_name, 9);
        snprintf(boot_path, sizeof boot_path, "/dev_hdd0/game/%s/USRDIR/EBOOT.BIN", item.id);
        struct stat info;
        if (stat(boot_path, &info) != 0 || !S_ISREG(info.st_mode) ||
            info.st_size <= 0 || !read_sfo(&item)) continue;
        if (!*item.title) memcpy(item.title, item.id, sizeof item.id);
        installed[installed_count] = item;
        installed_art[installed_count].title_id = installed[installed_count].id;
        ++installed_count;
    }
    closedir(dir);
    index_installed_variants();
}

/* Jogar: substitui o processo pelo EBOOT do jogo instalado
   (mecanismo suportado do LV2, mesmo dos gerenciadores homebrew).
   Se o lancamento falhar e o processo continuar, erro nomeado. */
static void launch_installed(const char *title_id)
{
    char path[96];
    struct stat info;
    if (!title_id || strlen(title_id) != 9 ||
        strspn(title_id, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 ||
        !strcmp(title_id, "BOLD00001")) {
        snprintf(notice, sizeof notice, "BOL-020  Identificador invalido para jogar.");
        return;
    }
    snprintf(path, sizeof path, "/dev_hdd0/game/%s/USRDIR/EBOOT.BIN", title_id);
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) {
        diagnostic_record("EBOOT_AUSENTE", title_id, (Transfer){.code=21});
        snprintf(notice, sizeof notice,
                 "BOL-021  Jogo nao encontrado no disco. Instale pelo XMB e tente de novo.");
        return;
    }
    diagnostic_record("JOGAR_SOLICITADO", title_id, (Transfer){0});
    boot_log("jogando: %s", path);
    boot_log_sync();
    queue_save(false);
    const char *argv[] = { path, NULL };
    const char *envp[] = { NULL };
    sysProcessExitSpawn2(path, argv, envp, NULL, 0, 1001,
                         SYS_PROCESS_SPAWN_STACK_SIZE_1M);
    diagnostic_record("JOGAR_RETORNOU", title_id, (Transfer){.code=22});
    snprintf(notice, sizeof notice,
             "BOL-022  Nao foi possivel abrir o jogo. Abra pelo menu do PS3 (XMB).");
}

static bool title_installed(const char *title_id)
{
    for (unsigned i = 0; i < installed_count; ++i)
        if (!strcmp(installed[i].id, title_id)) return true;
    return false;
}

static void diagnostic_check_handoff(void)
{
    FILE *file = fopen(APP_DATA "/xmb-pending.txt", "rb");
    if (!file) return;
    char id[16] = {0};
    bool ok = fgets(id, sizeof id, file) != NULL;
    fclose(file);
    id[strcspn(id, "\r\n")] = 0;
    if (!ok || !diagnostic_title(id)) return;
    if (!installed_readable) {
        diagnostic_record("XMB_LEITURA_INDISPONIVEL", id, (Transfer){.code=10});
        return;
    }
    diagnostic_record(title_installed(id) ? "INSTALADO_DETECTADO" : "INSTALACAO_NAO_CONFIRMADA",
                      id, (Transfer){0});
    /* Apendice do próprio app, nunca um pacote ou save. */
    if (title_installed(id)) {
        for (unsigned i = 0; i < installed_count; ++i)
            if (!strcmp(installed[i].id, id)) { installed_after_handoff = (int)i; break; }
        remove(APP_DATA "/xmb-pending.txt");
    }
}

static void index_installed_variants(void)
{
    memset(installed_variant_id, 0, sizeof installed_variant_id);
    for (unsigned i = 0; i < pkgi_variant_count(); ++i) {
        const PkgiGame *v = pkgi_variant(i);
        if (!title_installed(v->id)) continue;
        for (unsigned j = 0; j < pkgi_count; ++j)
            if (v->platform == pkgi_games[j].platform && !strcmp(v->key, pkgi_games[j].key))
                installed_variant_id[j] = v->id;
    }
}
static const char *installed_title_for(const Game *game)
{
    if (title_installed(game->title_id)) return game->title_id;
    unsigned i = (unsigned)(game - catalog);
    return i >= PKGI_FIRST && i < PKGI_FIRST + pkgi_count ?
           installed_variant_id[i-PKGI_FIRST] : NULL;
}
static bool game_installed(const Game *game) { return installed_title_for(game) != NULL; }

static bool catalog_cover(const Game *game, unsigned slot, float x, float y, float w, float h)
{
    const char *id = installed_title_for(game);
    if (id && strcmp(id, game->title_id)) {
        for (unsigned i = 0; i < installed_count; ++i)
            if (!strcmp(id, installed[i].id) && cover(&installed_art[i], slot, x, y, w, h)) return true;
    }
    return cover(game, slot, x, y, w, h);
}

static bool known_license_error(const Game *game)
{
    return reported_license_failure(game->title_id);
}
static bool reported_playable(const Game *game)
{
    const char *id = installed_title_for(game);
    return id && !strcmp(id, "NPUB31470");
}
static bool preferred_candidate(unsigned i)
{
    const Game *game = &catalog[i];
    /* A seleção por indicação se aplica ao PS3; não reduz PS1/PS2. */
    return selection_candidate(i >= PKGI_FIRST && pkgi_games[i-PKGI_FIRST].platform == PKGI_PS3,
        i >= PKGI_FIRST && edition_hint[i - PKGI_FIRST], game_installed(game),
        *game->url != 0, protected_game(game), known_license_error(game));
}

static uint64_t ready_bytes(const Game *game)
{
    uint64_t bytes = package_bytes(game, false);
    return bytes ? bytes : exported_bytes(game);
}
static GameFlow display_flow(const Game *game)
{
    /* Cache de estados por item: nenhum acesso a disco a cada frame. */
    static unsigned tick[GAME_COUNT];
    static const char *ids[GAME_COUNT];
    static GameFlow values[GAME_COUNT];
    unsigned i = (unsigned)(game - catalog);
    if (known_license_error(game)) return FLOW_UNAVAILABLE;
    if (game_installed(game)) return FLOW_PLAY;
    if (!tick[i] || frame + 1 - tick[i] >= 60 || ids[i] != game->id) {
        tick[i] = frame + 1;
        ids[i] = game->id;
        values[i] = game_flow(false, ready_bytes(game) != 0, *game->url != 0, protected_game(game));
    }
    return values[i];
}

static void favorites_io(bool write)
{
    /* Favoritos por TITLE ID do catalogo lido (sem jogos embutidos). */
    const char *file = APP_DATA "/favorites.txt";
    const char *temporary = APP_DATA "/favorites.tmp";
    FILE *stream = fopen(write ? temporary : file, write ? "wb" : "rb");
    if (!stream) {
        if (write) snprintf(notice, sizeof notice, "BOL-010  Falha ao salvar favoritos.");
        return;
    }
    if (write) {
        bool ok = true;
        for (unsigned i = PKGI_FIRST; ok && i < PKGI_FIRST + pkgi_count; ++i)
            if (favorites[i])
                ok = fprintf(stream, "%s\n", catalog[i].title_id) > 0;
        const int closed = fclose(stream);
        if (!ok || closed || rename(temporary, file))
            snprintf(notice, sizeof notice, "BOL-010  Falha ao salvar favoritos.");
    } else {
        char row[32];
        while (fgets(row, sizeof row, stream)) {
            row[strcspn(row, "\r\n")] = 0;
            for (unsigned i = PKGI_FIRST; i < PKGI_FIRST + pkgi_count; ++i)
                if (!strcmp(catalog[i].title_id, row)) favorites[i] = true;
        }
        fclose(stream);
    }
}

static bool local_catalog_entry(unsigned i, bool pkgi_only)
{
    const Game *game = &catalog[i];
    if (!game->id || duplicate[i]) return false;
    if (i < PKGI_FIRST) return !pkgi_only;
    if (pkgi_only) return true;
    for (unsigned src = 0; src < SOURCE_COUNT - 1; ++src)
        for (unsigned r = 0; r < sources[src].count; ++r) {
            unsigned j = BUNDLED_COUNT + src * LIBRARY_LIMIT + r;
            if (!duplicate[j] && *catalog[j].url &&
                !strcmp(catalog[j].title_id, game->title_id)) return false;
        }
    return true;
}
static unsigned local_platform(unsigned i)
{
    return i >= PKGI_FIRST ? pkgi_games[i-PKGI_FIRST].platform : PKGI_PS3;
}
static bool local_visible(unsigned i, bool pkgi_only, bool filter)
{
    const Game *game = &catalog[i];
    return local_catalog_entry(i, pkgi_only) && !known_license_error(game) &&
        (!filter || preferred_candidate(i));
}

static unsigned game_list(unsigned *indices)
{
    /* Cache da lista (0.5.2): so recalcula quando aba/busca/filtros/
       catalogo mudam. Antes isto rodava a cada frame (e de novo a cada
       tecla) varrendo ~3 mil jogos e ordenando destaques com
       normalizacao de nome por comparacao: era o lag ao selecionar. */
    static unsigned cached[GAME_COUNT], cached_count;
    static unsigned key_tab, key_library, key_region, key_compat;
    static unsigned key_pkgi, key_generation, key_platform;
    static char key_search[sizeof search];
    static bool key_valid;
    if (key_valid && key_tab == tab && key_library == library_filter &&
        key_region == region_filter && key_compat == compatibility_filter &&
        key_pkgi == pkgi_count && key_generation == list_generation &&
        key_platform == platform_filter &&
        !strcmp(key_search, search)) {
        memcpy(indices, cached, cached_count * sizeof *indices);
        return cached_count;
    }
    unsigned count = 0;
    const bool showcase = tab == HOME || tab == PKGI || tab == SEARCH ||
                          tab == FAVORITES;
    const unsigned start = tab == PKGI ? PKGI_FIRST : BUNDLED_COUNT;
    const unsigned limit = showcase ? PKGI_FIRST + pkgi_count : PKGI_FIRST;
    for (unsigned i = start; i < limit; ++i) {
        const Game *game = &catalog[i];
        if (!game->id || known_license_error(game)) continue;
        const unsigned platform = local_platform(i);
        if (showcase && tab != FAVORITES && platform != platform_filter) continue;
        if (showcase && !local_visible(i, tab == PKGI, available_only && tab != FAVORITES)) continue;
        if (duplicate[i]) continue;
        const unsigned source = game_library(game);
        if (tab == LIBRARY && library_filter) {
            if (source != library_filter) continue;
        } else if (!showcase && duplicate[i]) continue;
        if (tab == FAVORITES && !favorites[i]) continue;
        if (tab == LIBRARY && region_filter &&
            strcmp(game->region ? game->region : "ALL",
                   (const char *[]){"", "ALL", "USA", "EUR", "JPN"}[region_filter])) continue;
        if (tab == LIBRARY && compatibility_filter &&
            (compatibility_filter == 1 ? !game_installed(game) : game_installed(game))) continue;
        if ((showcase || tab == LIBRARY) && *search) {
            if (boladao_search_rank(game->name, search) < 0) continue;
        }
        indices[count++] = i;
    }
    if (showcase && !*search && count > 1) {
        /* Abertura: destaques pedidos (rank pre-calculado), depois
           instalaveis, depois consultar no PKGi; ordem alfabetica
           original dentro de cada grupo. */
        static unsigned ordered[GAME_COUNT];
        unsigned used = 0;
        for (int rank = 0; rank < 40; ++rank)
            for (unsigned i = 0; i < count; ++i)
                if (highlight_cache[indices[i]] == rank)
                    ordered[used++] = indices[i];
        for (unsigned pass = 0; pass < 2; ++pass)
            for (unsigned i = 0; i < count; ++i) {
                const Game *game = &catalog[indices[i]];
                if (highlight_cache[indices[i]] >= 0) continue;
                if ((pass == 0) == (*game->url != 0)) ordered[used++] = indices[i];
            }
        memcpy(indices, ordered, count * sizeof *indices);
    }
    memcpy(cached, indices, count * sizeof *indices);
    cached_count = count;
    key_tab = tab; key_library = library_filter; key_region = region_filter;
    key_compat = compatibility_filter; key_pkgi = pkgi_count;
    key_generation = list_generation; key_platform = platform_filter;
    snprintf(key_search, sizeof key_search, "%s", search);
    key_valid = true;
    return count;
}

static unsigned commercial_list(unsigned *indices)
{
    static unsigned cached[COMMERCIAL_COUNT], cached_count, cached_platform;
    static char cached_search[sizeof search];
    if (cached_platform == platform_filter && !strcmp(cached_search, search)) {
        memcpy(indices, cached, cached_count * sizeof *indices);
        return cached_count;
    }
    unsigned count = 0;
    const size_t length = strlen(search);
    for (unsigned i = 0; i < COMMERCIAL_COUNT; ++i) {
        if (commercial[i].platform != platform_filter) continue;
        const char *name = commercial[i].name;
        while (*name && length && strncasecmp(name, search, length)) ++name;
        if (*name) indices[count++] = i;
    }
    memcpy(cached, indices, count * sizeof *indices);
    cached_count = count; cached_platform = platform_filter;
    snprintf(cached_search, sizeof cached_search, "%s", search);
    return count;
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
    panel(42, 26, 764, 72, 0x18263fff, 0x141f33ff);
    panel(42, 97, 764, 1, 0x2b3d5cff, 0x2b3d5cff);
    label(62, 34, 30, WHITE, "PS3 BOLADÃO");
    label(64, 68, 14, MUTED, "Seu PS3. Um novo nível.");
    label(392, 36, 22, WHITE, tab == HOME && available_only ? "Seleção" : tabs[tab]);
    char storage[70], size[32];
    if (loaded_storage) {
        format_size(size, sizeof size, free_bytes);
        snprintf(storage, sizeof storage, "%s livres", size);
    } else snprintf(storage, sizeof storage, "Armazenamento indisponível");
    label(392, 68, 15, loaded_storage && free_bytes < 1073741824 ? WARNING : MUTED, storage);
    update_temperatures();
    if (cpu_temp >= 0 || rsx_temp >= 0) {
        char temps[48];
        snprintf(temps, sizeof temps, "CPU %d°C   RSX %d°C", cpu_temp, rsx_temp);
        label(624, 42, 15, cpu_temp >= 75 || rsx_temp >= 75 ? WARNING : MUTED, temps);
    } else
        label(624, 42, 13, MUTED, "CPU/RSX: sem leitura");
    label(758, 68, 13, MUTED, "0.6.9");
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
    while (pending_count < QUEUE_LIMIT + 1 && fgets(row, sizeof row, file)) {
        if (sscanf(row, "%u %47s", &source, id) != 2) continue;
        unsigned index = GAME_COUNT;
        const PkgiGame *variant = NULL;
        if (source == SOURCE_COUNT) {
            for (unsigned i = 0; i < pkgi_variant_count(); ++i) {
                const PkgiGame *candidate = pkgi_variant(i);
                if (*candidate->url && !strcmp(candidate->local_id, id)) { variant = candidate; break; }
            }
            for (unsigned i = 0; variant && i < pkgi_count; ++i)
                if (pkgi_games[i].platform == variant->platform && !strcmp(pkgi_games[i].key, variant->key)) {
                    index = PKGI_FIRST + i;
                    break;
                }
        } else {
            for (unsigned i = 0; i < PKGI_FIRST; ++i)
                if (catalog[i].id && game_library(&catalog[i]) == source &&
                    !strcmp(catalog[i].id, id)) { index = i; break; }
        }
        if (index == GAME_COUNT) continue;
        bool queued = false;
        for (unsigned i = 0; i < pending_count; ++i)
            if (pending[i] == index) queued = true;
        if (queued) continue;
        if (variant) use_variant(index, variant);
        pending[pending_count++] = index;
    }
    fclose(file);
}


/* Arte gerada quando nao ha capa: nome do jogo bem composto sobre a
   paleta clean, nunca "buscando capa..." eterno nem iniciais soltas.
   O texto de busca so aparece enquanto uma tentativa real esta ativa. */

/* Nome COMPLETO dentro da caixa (0.5.4): quebra em ate max_lines
   linhas e reduz a fonte ate caber; nunca reticencias. */
static int label_name_full(int x, int y, unsigned box_px, unsigned max_lines,
                           const int *sizes, unsigned count,
                           uint32_t color, const char *name)
{
    char lines[BOLADAO_NAME_LINES][128];
    unsigned used = 0;
    int size = boladao_name_font(name, box_px, max_lines, sizes, count,
                                 lines, &used);
    if (!size) {
        size = sizes[count - 1];
        used = boladao_wrap_name(name, box_px / (unsigned)(size * 2 / 3),
                                 max_lines, lines);
        if (!used) { boladao_fit_text(lines[0], sizeof lines[0], name, box_px / (unsigned)(size * 2 / 3)); used = 1; }
    }
    for (unsigned i = 0; i < used; ++i)
        label(x, y + (int)i * (size + 3), size, color, lines[i]);
    return (int)used * (size + 3);
}

/* Botao de acao dentro da caixa: verde Jogar (instalado), simbolo de
   baixar (seta + bandeja) quando há pacote na fonte. */
static void action_button(int x, int y, int w, const Game *game)
{
    const int h = 26;
    const GameFlow flow = display_flow(game);
    uint32_t color = flow == FLOW_PLAY ? 0x1e9e57ff : flow == FLOW_INSTALL ? 0xc18a3bff : 0x243c58ff;
    const char *action = flow_label(flow);
    if (active_game >= 0 && game == &catalog[active_game] && online_requested < 0 && !importing) {
        const char *actual = diagnostic_action(transfer_snapshot().state);
        if (actual) action = actual;
    }
    panel(x, y, w, h, color, color);
    label_center(x + w/2, y + 5, strlen(action) > 13 ? 11 : 14,
                 flow == FLOW_UNAVAILABLE ? MUTED : WHITE, action);
}

static void generated_cover(const Game *game, unsigned index,
                            int x, int y, int w, int h, bool large)
{
    static const uint32_t tops[] = {0x27355cff, 0x1d4654ff, 0x37315cff};
    static const uint32_t bottoms[] = {0x141f38ff, 0x122b36ff, 0x211d3dff};
    panel(x, y, w, h, tops[index % 3], bottoms[index % 3]);
    panel(x, y, w, 3, CYAN, CYAN);
    panel(x + w - 34, y + h - 5, 34, 5, 0x6fd3e766, 0x6fd3e766);
    if (!large) {
        char initials[4] = {0};
        unsigned used = 0;
        bool word_start = true;
        for (const char *q = game->name; *q && used < 2; ++q) {
            if (*q == ' ' || *q == ':' || *q == '-') { word_start = true; continue; }
            if (word_start && isalnum((unsigned char)*q))
                initials[used++] = (char)toupper((unsigned char)*q);
            word_start = false;
        }
        if (!used) initials[0] = '?';
        label_center(x + w / 2, y + h / 2 - 10, 20, WHITE, initials);
        return;
    }
    {
        static const int sizes[] = {19, 16, 13, 11};
        char lines[BOLADAO_NAME_LINES][128];
        unsigned used = 0;
        int size = boladao_name_font(game->name, (unsigned)(w - 16), 3,
                                     sizes, 4, lines, &used);
        if (!size) { size = 11; used = 1; lines[0][0] = 0; }
        const int total_h = (int)used * (size + 4);
        for (unsigned i = 0; i < used; ++i)
            label_center(x + w / 2, y + (h - total_h) / 2 + (int)i * (size + 4),
                         size, WHITE, lines[i]);
    }
    if (online_requested == (int)index)
        label_center(x + w / 2, y + h - 22, 12, MUTED, "buscando capa...");
    else if (index < GAME_COUNT && cover_attempted[index])
        label_center(x + w / 2, y + h - 22, 12, MUTED, "capa indisponível");
}

static void card(const Game *game, unsigned index, int x, bool focus)
{
    panel(x, 171, 246, 223, focus ? CYAN : 0x2b3d5cff, focus ? 0x2e7f8fff : 0x1b2c49ff);
    panel(x + 3, 174, 240, 217, 0x121e33ff, 0x101a2cff);
    if (!catalog_cover(game, (unsigned)(x - 42) / 259, x + 48, 182, 149.33f, 84))
        generated_cover(game, index, x + 12, 182, 222, 84, true);
    static const int name_sizes[] = {15, 13, 11};
    label_name_full(x + 12, 272, 222, 2, name_sizes, 3, WHITE, game->name);
    {
        char meta[64], size[32];
        if (game->expected_size) format_size(size, sizeof size, game->expected_size);
        else snprintf(size, sizeof size, "tamanho a consultar");
        snprintf(meta, sizeof meta, "%s  |  %s",
                 game->region && *game->region ? game->region : "ALL", size);
        label(x + 12, 314, 13, LAVENDER, meta);
    }
    action_button(x + 12, 336, 112, game);
    if (focus) {
        button_icon(x + 140, 338, BTN_X);
        label(x + 168, 342, 14, CYAN, "Ação");
    }
}


/* Versões com download direto primeiro e preferência por português e inglês. */
#define VARIANT_MAX 5
static unsigned game_variants(const PkgiGame *out[VARIANT_MAX])
{
    if (selected_game < PKGI_FIRST) return 0;
    const unsigned idx = (unsigned)selected_game - PKGI_FIRST;
    if (idx >= pkgi_count) return 0;
    static int cached_game = -1;
    static unsigned cached_count;
    static const PkgiGame *cached[VARIANT_MAX];
    if (cached_game == selected_game) {
        memcpy(out, cached, cached_count * sizeof *out);
        return cached_count;
    }
    const char *key = pkgi_games[idx].key;
    unsigned count = 0;
    if (*pkgi_games[idx].url) out[count++] = &pkgi_games[idx];
    for (unsigned i = 0; i < pkgi_variant_count(); ++i) {
        const PkgiGame *v = pkgi_variant(i);
        if (!v || !*v->url || v->platform != pkgi_games[idx].platform || strcmp(v->key, key)) continue;
        bool dup = false;
        for (unsigned j = 0; j < count; ++j)
            if (!strcmp(out[j]->id, v->id)) dup = true;
        if (!dup && count < VARIANT_MAX) out[count++] = v;
        else if (!dup && !strcmp(v->local_id, catalog[selected_game].id))
            out[count - 1] = v;
    }
    for (unsigned i = 0; i < count; ++i)
        for (unsigned j = i + 1; j < count; ++j) {
            const PkgiGame *a = out[i], *b = out[j];
            const int ra = (*a->url ? 0 : 6) +
                           (a->lang == PKGI_LANG_PT ? 0 : a->lang == PKGI_LANG_EN ? 2 : 4) + (a->no_rap_declared ? 0 : 1);
            const int rb = (*b->url ? 0 : 6) +
                           (b->lang == PKGI_LANG_PT ? 0 : b->lang == PKGI_LANG_EN ? 2 : 4) + (b->no_rap_declared ? 0 : 1);
            if (rb < ra) { out[i] = b; out[j] = a; }
        }
    cached_game = selected_game; cached_count = count;
    memcpy(cached, out, count * sizeof *out);
    return count;
}

static bool variant_locked(void)
{
    if (active_game >= 0 && active_game == selected_game) return true;
    for (unsigned i = 0; i < pending_count; ++i)
        if (pending[i] == (unsigned)selected_game) return true;
    return false;
}

static const PkgiGame *chosen_variant(void)
{
    const PkgiGame *variants[VARIANT_MAX];
    const unsigned count = game_variants(variants);
    if (!count) return NULL;
    if (variant_locked()) {
        for (unsigned i = 0; i < count; ++i)
            if (!strcmp(variants[i]->local_id, catalog[selected_game].id)) {
                variant_selection = i;
                return variants[i];
            }
        return NULL;
    }
    if (variant_for != selected_game) {
        variant_for = selected_game;
        variant_selection = 0;
        for (unsigned i = 0; i < count; ++i)
            if (!strcmp(variants[i]->local_id, catalog[selected_game].id)) { variant_selection = i; break; }
    }
    if (variant_selection >= count) variant_selection = count - 1;
    return variants[variant_selection];
}

static void use_variant(unsigned index, const PkgiGame *v)
{
    Game *game = &catalog[index];
    if (!strcmp(game->id, v->local_id)) return;
    if (index >= PKGI_FIRST) edition_hint[index - PKGI_FIRST] = v->no_rap_declared;
    game->id = v->local_id;
    game->title_id = v->id;
    game->url = v->url;
    game->sha256 = v->sha256;
    game->region = v->region;
    game->expected_size = v->bytes;
    ++list_generation;
    cover_attempted[index] = false;
    cover_retry_frame[index] = 0;
    memset(cover_game, 0, sizeof cover_game);
    memset(cover_slot_id, 0, sizeof cover_slot_id);
}

static void apply_variant(const PkgiGame *variant)
{
    if (!variant_locked()) use_variant((unsigned)selected_game, variant);
}

static void prepare_variant_selection(void)
{
    if (selected_game < (int)PKGI_FIRST) return;
    const Game *game = &catalog[selected_game];
    const PkgiGame *variants[VARIANT_MAX];
    const unsigned vcount = game_variants(variants);
    if (variant_for != selected_game) {
        variant_for = selected_game;
        variant_selection = 0;
        if (!variant_locked()) {
            for (unsigned i = 0; i < vcount; ++i) {
                if (!strcmp(variants[i]->local_id, game->id)) variant_selection = i;
            }
            if (!game_installed(game) && !ready_bytes(game)) {
                for (unsigned i = 0; i < vcount; ++i) {
                    if (reported_license_failure(variants[i]->id)) continue;
                    Game probe = *game;
                    probe.id = variants[i]->local_id; probe.title_id = variants[i]->id;
                    probe.expected_size = variants[i]->bytes;
                    probe.sha256 = variants[i]->sha256;
                    if (ready_bytes(&probe)) {
                        variant_selection = i;
                        apply_variant(variants[i]);
                        break;
                    }
                }
            }
        }
    }
    if (variant_selection >= vcount && vcount) variant_selection = vcount - 1;
}

static void details(void)
{
    prepare_variant_selection();
    const Game *game = &catalog[selected_game];
    panel(40, 125, 225, 286, 0x18263fff, 0x121e33ff);
    if (!catalog_cover(game, 0, 60, 140, 184.89f, 104))
        generated_cover(game, (unsigned)selected_game, 48, 140, 208, 104, true);
    static const int name_sizes[] = {17, 15, 13, 11};
    label_name_full(54, 256, 197, 3, name_sizes, 4, WHITE, game->name);
    {
        char fit[64];
        boladao_fit_text(fit, sizeof fit, game->author, 22);
        label(54, 330, 14, MUTED, fit);
        label(54, 354, 14, LAVENDER, game->category);
    }
    static const int title_sizes[] = {22, 19, 16, 13};
    const int title_h = label_name_full(282, 130, 520, 2, title_sizes, 4,
                                        WHITE, game->name);
    int y = 130 + title_h + 6;
    wrap(282, y, 15, 62, game->description);
    y += selected_game >= (int)PKGI_FIRST ? 6 : 44;
    const PkgiGame *variants[VARIANT_MAX];
    const unsigned vcount = game_variants(variants);
    if (vcount) {
        if (variant_locked()) (void)chosen_variant();
        label(282, y, 15, CYAN, variant_locked() ? "Versão reservada pela fila" : "Versões disponíveis (Cima/Baixo escolhe):");
        y += 24;
        const unsigned first_variant = variant_selection / 2 * 2;
        for (unsigned i = first_variant; i < vcount && i < first_variant + 2; ++i) {
            const PkgiGame *v = variants[i];
            const bool focus = i == variant_selection;
            panel(282, y - 3, 520, 24, focus ? CYAN : 0x2b3d5cff,
                  focus ? 0x2e7f8fff : 0x1b2c49ff);
            panel(284, y - 1, 516, 20, 0x121e33ff, 0x101a2cff);
            char size[32], line[120];
            if (v->bytes) format_size(size, sizeof size, v->bytes);
            else snprintf(size, sizeof size, "tamanho a consultar");
            snprintf(line, sizeof line, "%s  |  %s  |  %s  |  %s",
                     v->lang == PKGI_LANG_PT ? "Português indicado" :
                     v->lang == PKGI_LANG_EN ? "Inglês provável" : "Idioma não informado",
                     v->region, size,
                     reported_license_failure(v->id) ? "Erro relatado" : "Não testado");
            static const int row_sizes[] = {14, 12, 10};
            label_name_full(294, y + 2, 496, 1, row_sizes, 3,
                            focus ? WHITE : LAVENDER, line);
            y += 26;
        }
        y += 4;
    }
    const PkgiGame *chosen = chosen_variant();
    const bool chosen_installed = chosen && title_installed(chosen->id);
    const bool chosen_installable = chosen ? *chosen->url != 0 : *game->url != 0;
    const bool current = active_game == selected_game;
    const Transfer state = transfer_snapshot();
    const bool has_package = !(current && busy(state)) && display_flow(game) == FLOW_INSTALL;
    if (known_license_error(game)) {
        label(282, y + 6, 15, WARNING, "Somente consulta — erro de licença relatado.");
        label(282, y + 26, 14, MUTED, "Use o XMB para verificar a licença da edição.");
    } else if (game_installed(game) || chosen_installed) {
        const bool classic = selected_game >= (int)PKGI_FIRST && pkgi_games[selected_game - PKGI_FIRST].platform != PKGI_PS3;
        panel(282, y, 200, 34, 0x2fbf71ff, 0x1e9e57ff);
        tri(300, y + 10, 300, y + 24, 314, y + 17, WHITE);
        label(324, y + 9, 17, WHITE, "JOGAR");
        label(496, y + 10, 14, MUTED, classic ? "X: instruções no XMB" : "X: abrir jogo");
        label(282, y + 42, 13, MUTED, reported_playable(game) ? "Instalado | Funcionamento relatado no PS3" : known_license_error(game) ? "Instalado | Erro de licença relatado" : "Instalado | Licença/teste não verificados");
    } else if (protected_game(game)) {
        label(282, y + 6, 15, WARNING, "Título protegido. Instalação bloqueada.");
    } else if (has_package) {
        panel(282, y, 200, 34, 0xc18a3bff, 0x8c612aff);
        label_center(382, y + 8, 17, WHITE, "X  INSTALAR");
        label(496, y + 6, 14, MUTED, "PKG localizado; não instalado");
        label(282, y + 42, 13, MUTED, "Próximo passo: Gerenciador de Pacotes do PS3.");
    } else if (!chosen_installable) {
        label(282, y + 3, 15, WARNING, "CONSULTA — sem pacote autorizado confirmado.");
        label(282, y + 22, 14, MUTED, "O jogo permanece no catálogo. Nenhum download iniciado.");
    } else if (current || busy(state)) {
        bool queued = active_game == selected_game;
        for (unsigned i = 0; i < pending_count; ++i)
            queued = queued || pending[i] == (unsigned)selected_game;
        label(282, y + 6, 16, CYAN,
              current && state.state == PAUSED ? "X  Continuar download" :
              current && state.state == FAILED ? "X  Tentar novamente" :
              queued ? "X  Acompanhar download" : "X  Adicionar à fila");
    } else {
        action_button(282, y, 150, game);
        label(446, y + 6, 14, MUTED, "Use apenas conteúdo autorizado");
    }
    if (known_license_error(game)) label(282, 370, 13, WARNING, "Esta edição já apresentou erro de licença.");
    label(282, 391, 14, LAVENDER, favorites[selected_game] ?
          "Triângulo  Remover dos favoritos" : "Triângulo  Adicionar aos favoritos");
}

static bool busy(Transfer state)
{
    return state.state == CONNECTING || state.state == DOWNLOADING ||
           state.state == VERIFYING || state.state == EXPORTING;
}


static void set_cover_target(int index)
{
    if (cover_target != index) {
        cover_target = index;
        cover_target_frame = frame;
    }
}

/* Normaliza nome para casar catalogo comercial x PKGi/instalado/biblioteca:
   minusculas, sem acentos, so letras e numeros. */
static void normalize_name(char *out, size_t capacity, const char *utf8)
{
    size_t used = 0;
    const unsigned char *p = (const unsigned char *)utf8;
    while (*p && used + 1 < capacity) {
        unsigned cp = *p++;
        if (cp >= 0xC0 && cp <= 0xDF && (*p & 0xC0) == 0x80)
            cp = ((cp & 0x1F) << 6) | (*p++ & 0x3F);
        else if (cp >= 0x80) {
            while ((*p & 0xC0) == 0x80) ++p;
            continue;
        }
        if (cp >= 0xC0 && cp <= 0xFF) {
            static const char fold[] = "aaaaaaaceeeeiiiidnoooooxouuuuyts"
                                       "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
            cp = (unsigned char)fold[cp - 0xC0];
        }
        if (cp >= 'A' && cp <= 'Z') cp += 32;
        if ((cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
            out[used++] = (char)cp;
    }
    out[used] = 0;
}

/* Capa de disco da mesma obra, identificada por nome exato normalizado. */
static const char *cover_disc_for(const Game *game)
{
    char key[96]; normalize_name(key, sizeof key, game->name);
    unsigned lo = 0, hi = sizeof cover_map / sizeof cover_map[0];
    while (lo < hi) {
        const unsigned mid = lo + (hi-lo)/2;
        const int cmp = strcmp(key, cover_map[mid].key);
        if (cmp < 0) hi = mid;
        else if (cmp > 0) lo = mid+1;
        else {
            const bool us = game->region && !strcmp(game->region, "USA");
            const char *id = us ? cover_map[mid].us : cover_map[mid].eu;
            if (!*id) id = us ? cover_map[mid].eu : cover_map[mid].us;
            return *id ? id : NULL;
        }
    }
    return NULL;
}

static bool next_cover_url(char *url, size_t size, unsigned *stage, const Game *game)
{
    const char *mapped = cover_disc_for(game);
    return boladao_cover_next_preferred(url, size, stage, game->name,
                                    game->title_id, game->region, mapped);
}

/* Acha o jogo do catalogo comercial no console: instalado (ICON0),
   biblioteca embutida (capa local) ou PKGi (capa online). -2 = instalado,
   >=0 = indice no catalogo, -1 = so ficha de consulta. */
static int commercial_match(unsigned item, int *installed_index)
{
    static unsigned cached_item = (unsigned)-1, cached_generation;
    static int cached_result, cached_installed;
    if (item == cached_item && cached_generation == list_generation) {
        *installed_index = cached_installed;
        return cached_result;
    }
    char wanted[96], candidate[96];
    normalize_name(wanted, sizeof wanted, commercial[item].name);
    cached_result = -1;
    cached_installed = -1;
    for (unsigned i = 0; commercial[item].platform == PKGI_PS3 && i < installed_count && cached_result == -1; ++i) {
        normalize_name(candidate, sizeof candidate, installed[i].title);
        if (*wanted && !strcmp(wanted, candidate)) {
            cached_result = -2;
            cached_installed = (int)i;
        }
    }
    for (unsigned i = BUNDLED_COUNT; commercial[item].platform == PKGI_PS3 &&
         i < PKGI_FIRST && cached_result == -1; ++i) {
        if (!catalog[i].id || !*catalog[i].url || duplicate[i]) continue;
        normalize_name(candidate, sizeof candidate, catalog[i].name);
        if (*wanted && !strcmp(wanted, candidate)) cached_result = (int)i;
    }
    for (unsigned pass = 0; pass < 1 && cached_result == -1; ++pass)
        for (unsigned i = PKGI_FIRST; i < PKGI_FIRST + pkgi_count; ++i) {
            if (!catalog[i].id ||
                pkgi_games[i - PKGI_FIRST].platform != commercial[item].platform) continue;
            normalize_name(candidate, sizeof candidate, catalog[i].name);
            if (*wanted && !strcmp(wanted, candidate)) {
                cached_result = (int)i;
                break;
            }
        }
    cached_item = item; cached_generation = list_generation;
    *installed_index = cached_installed;
    return cached_result;
}

/* Diagnostico visivel do PKGi: onde procurou, o que achou, quantos itens. */
static void pkgi_diag_lines(int x, int y, int size)
{
    char line[192];
    if (pkgi_count) {
        snprintf(line, sizeof line, "PKGi: %u jogos sem duplicados de %s",
                 pkgi_count, pkgi_found_dir);
        label(x, y, size, CYAN, line);
        snprintf(line, sizeof line,
                 "Arquivos: %s%s | %u linhas | %lu KB | pastas verificadas: %u",
                 pkgi_diag.files & 1 ? "pkgi_games.txt " : "",
                 pkgi_diag.files & 2 ? "pkgi.txt" : "",
                 pkgi_diag.rows, pkgi_diag.bytes / 1024, pkgi_searched);
        label(x, y + size + 6, size - 1, MUTED, line);
    } else if (pkgi_present) {
        snprintf(line, sizeof line, "PKGi achado em %s, mas 0 jogos lidos.",
                 pkgi_found_dir);
        label(x, y, size, WARNING, line);
        snprintf(line, sizeof line,
                 "Arquivos: %s%s | %lu KB | %s",
                 pkgi_diag.files & 1 ? "pkgi_games.txt " : "",
                 pkgi_diag.files & 2 ? "pkgi.txt" : "",
                 pkgi_diag.bytes / 1024,
                 *pkgi_diag.reason ? pkgi_diag.reason
                                    : "Atualize a lista no PKGi e reabra.");
        label(x, y + size + 6, size - 1, MUTED, line);
        if (*pkgi_diag.sample) {
            snprintf(line, sizeof line, "Exemplo: %.100s", pkgi_diag.sample);
            label(x, y + 2 * size + 10, size - 2, MUTED, line);
        }
    } else {
        label(x, y, size, WARNING,
              "Catálogo do PKGi não encontrado neste console.");
        snprintf(line, sizeof line,
                 "Procurei em %u pastas (NP00PKGI3/USRDIR, apps e USB). "
                 "Abra o PKGi, atualize a lista e reabra o Boladão.",
                 pkgi_searched);
        label(x, y + size + 6, size - 1, MUTED, line);
    }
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
    case 25: return "PKG local não conferiu. Arquivo preservado; tente preparar novamente.";
    case 24: return "O servidor não retomou este arquivo. Use a limpeza para reiniciar, se desejar.";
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
    panel(40, 128, 768, 273, 0x2b3d5cff, PANEL);
    panel(43, 131, 762, 267, PANEL, 0x101630ff);
    {
        static const int dl_sizes[] = {24, 20, 17, 14};
        label_name_full(60, 140, 720, 1, dl_sizes, 4, WHITE,
                        catalog[active_game].name);
    }
    if (state.state == CONNECTING) {
        draw_percent(0, 424, 190);
        label_center(424, 292, 18, CYAN, "Conectando ao servidor...");
    }
    if (state.state == DOWNLOADING || state.state == EXPORTING) {
        format_size(received, sizeof received, state.received);
        format_size(total, sizeof total, state.total);
        format_size(speed, sizeof speed, state.speed);
        if (state.total) {
            unsigned percent = (unsigned)(100 * state.received / state.total);
            if (percent > 100) percent = 100;
            snprintf(line, sizeof line, "%s%s de %s",
                     state.state == EXPORTING ? "Preparando no XMB: " : "", received, total);
            draw_percent(percent, 424, 182);
            panel(60, 284, 690, 16, 0x303d61ff, 0x303d61ff);
            if (percent) {
                panel(60, 281, 6.9f * percent, 22, 0x57ebff44, 0x6fd3e744);
                panel(60, 284, 6.9f * percent, 16, CYAN, 0x4fa8c9ff);
            }
        } else {
            snprintf(line, sizeof line, "%s baixados | Total desconhecido", received);
            panel(60, 284, 690, 16, 0x303d61ff, 0x303d61ff);
            panel(60 + (frame * 2u) % 615u, 284, 75, 16, CYAN, 0x4fa8c9ff);
        }
        label_center(424, 312, 18, CYAN, line);
        if (state.total > state.received && state.speed &&
            (state.total - state.received) / state.speed <= 4294967295ULL)
            snprintf(line, sizeof line, "%s/s | ~%u s restantes",
                     speed, (unsigned)((state.total - state.received) / state.speed));
        else snprintf(line, sizeof line, "%s/s", speed);
        label_center(424, 338, 16, WHITE, line);
    }
    if (state.state == VERIFYING)
        label_center(424, 240, 19, CYAN, "Verificando pacote...");
    if (state.state == CONNECTING || state.state == DOWNLOADING) {
        label(60, 366, 14, MUTED, cancel_active ? "Cancelando. O parcial será mantido." :
              "Triângulo  Pausar   Quadrado  Cancelar");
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
        label(60, 201, 20, WARNING, "Download pausado");
        format_size(received, sizeof received, state.received);
        snprintf(line, sizeof line, "%s recebidos | X: Continuar", received);
        label(60, 244, 17, CYAN, line);
        label(60, 354, 15, MUTED, "Quadrado  Cancelar da fila   Triângulo  Limpeza");
    }
    if (state.state == COMPLETE) {
        label(60, 201, 20, CYAN, catalog[active_game].sha256 && *catalog[active_game].sha256 ?
              "100% | PKG salvo | SHA-256 conferido" : "100% | PKG salvo | Cabeçalho conferido");
        wrap(60, 241, 16, 64, "X  INSTALAR (preparar pacote)");
        label(60, 295, 15, MUTED, "A instalação começa quando você confirma no menu do PS3.");
    }
    if (state.state == EXPORTED) {
        label(60, 201, 20, CYAN, "PKG preparado | X  Instruções de instalação");
        export_path(line, sizeof line, &catalog[active_game]);
        wrap(60, 240, 14, 66, line);
        label(60, 302, 16, MUTED, "Jogo > Gerenciador de Pacotes > Instalar arquivos PKG");
    }
    if (pending_count) {
        snprintf(line, sizeof line, "Fila: %u | %.55s%s",
                 pending_count, catalog[pending[0]].name,
                 state.state == COMPLETE || state.state == EXPORTED ? " | R2 Próximo" : "");
        label(42, 410, 15, CYAN, line);
    }
}


/* ---- Busca com sugestoes top10 + lista vertical com capas (0.5.1) ---- */

static unsigned suggestions_for(const unsigned *indices, unsigned count,
                                unsigned *out);
static bool searching_now(void)
{
    return search_results && *search && (tab == SEARCH || tab == PKGI ||
                       (tab == HOME && pkgi_count));
}

static bool search_box_available(void)
{
    return tab == HOME || tab == PKGI || tab == SEARCH ||
           tab == LIBRARY || tab == COMMERCIAL;
}

static void open_search_editor(void)
{
    if (!search_box_available() || search_editing) return;
    snprintf(search_before, sizeof search_before, "%s", search);
    search_results_before = search_results;
    search_editing = true;
    search_focus = true;
    keyboard_selection = 0;
    suggestion_selection = 0;
}

static void cancel_search_editor(void)
{
    snprintf(search, sizeof search, "%s", search_before);
    search_results = search_results_before;
    search_editing = false;
    search_focus = true;
    suggestion_selection = 0;
}

static void confirm_search_editor(const unsigned *indices, unsigned count)
{
    search_editing = false;
    search_focus = false;
    if (!*search) {
        search_results = false;
        selection = 0;
        return;
    }
    if (tab == HOME || tab == PKGI || tab == SEARCH) {
        unsigned sugg[10];
        const unsigned n = suggestions_for(indices, count, sugg);
        selection = 0;
        if (n && suggestion_selection < n)
            for (unsigned i = 0; i < count; ++i)
                if (indices[i] == sugg[suggestion_selection]) selection = i;
        search_results = true;
    } else {
        search_results = false;
        selection = 0;
    }
}

static unsigned suggestions_for(const unsigned *indices, unsigned count,
                                unsigned *out)
{
    if (!*search) return 0;
    /* Cache: sugestao so recalcula quando o termo ou a lista muda,
       nao a cada frame desenhado. */
    static unsigned cached[10], cached_n, cached_count, cached_gen;
    static char cached_search[sizeof search];
    if (cached_count == count && cached_gen == list_generation &&
        !strcmp(cached_search, search)) {
        memcpy(out, cached, cached_n * sizeof *out);
        return cached_n;
    }
    cached_n = boladao_suggest(catalog, sizeof(Game), offsetof(Game, name),
                               indices, count, search, cached, 10);
    cached_count = count;
    cached_gen = list_generation;
    snprintf(cached_search, sizeof cached_search, "%s", search);
    memcpy(out, cached, cached_n * sizeof *out);
    return cached_n;
}

static void set_visible_covers(const int *list, unsigned count)
{
    int wanted[COVER_SLOTS];
    for (unsigned i = 0; i < COVER_SLOTS; ++i)
        wanted[i] = i < count ? list[i] : -1;
    if (memcmp(wanted, visible_covers, sizeof wanted)) {
        memcpy(visible_covers, wanted, sizeof wanted);
        visible_covers_frame = frame;
        /* Trocou de pagina/foco: cancela a busca de capa que nao esta
           mais na tela, sem marcar o jogo como "sem capa". */
        if (online_requested >= 0 && online_requested != selected_game) {
            bool still = false;
            for (unsigned i = 0; i < COVER_SLOTS; ++i)
                still = still || visible_covers[i] == online_requested;
            if (!still) {
                cover_cancelled = online_requested;
                transfer_pause();
            }
        }
    }
}

static const char *game_status(const Game *game, unsigned index)
{
    (void)index;
    return display_flow(game) == FLOW_PLAY ? "Instalado" :
           display_flow(game) == FLOW_INSTALL ? "PKG localizado" :
           display_flow(game) == FLOW_DOWNLOAD ? "Candidato" : "Só consulta";
}

/* Miniatura com capa de verdade; sem capa ainda, iniciais do titulo
   sobre o gradiente da marca (nunca rotulo generico). */
static void cover_thumb(const Game *game, unsigned index, unsigned slot,
                        int x, int y, int w, int h, bool allow_cover)
{
    if (allow_cover && catalog_cover(game, slot, x, y, w, h)) return;
    generated_cover(game, index, x, y, w, h, false);
}

/* Uma linha de jogo: capa + nome + regiao/tamanho/status, tudo dentro
   da caixa (QA: nome truncado com reticencias, margens seguras). */
static void game_row(const Game *game, unsigned index, unsigned slot,
                     int x, int y, int w, int h, bool focus, bool allow_cover)
{
    panel(x, y, w, h, focus ? CYAN : 0x2b3d5cff, focus ? 0x2e7f8fff : 0x1b2c49ff);
    panel(x + 2, y + 2, w - 4, h - 4, focus ? 0x1b2c49ff : 0x101a2cff,
          0x0f1730ff);
    const int thumb_w = (h - 8) * 160 / 88;
    cover_thumb(game, index, slot, x + 6, y + 4, thumb_w, h - 8, allow_cover);
    const int text_x = x + 12 + thumb_w;
    const int avail = w - (text_x - x) - 130;
    static const int name_sizes[] = {16, 14, 12, 11};
    label_name_full(text_x, y + 4, (unsigned)avail, 1, name_sizes, 4,
                    WHITE, game->name);
    char meta[80], size[32];
    if (game->expected_size) format_size(size, sizeof size, game->expected_size);
    else snprintf(size, sizeof size, "tamanho a consultar");
    snprintf(meta, sizeof meta, "%s  |  %s  |  %s",
             game->region && *game->region ? game->region : "ALL", size,
             game_status(game, index));
    label(text_x, y + h - 20, 13, focus ? CYAN : LAVENDER, meta);
    action_button(x + w - 122, y + (h - 26) / 2, 112, game);
}

/* Lupinha desenhada com quads + caixa selecionavel. Foco visivel:
   borda ciano e instrucao; sem foco, so o termo/placeholder. */
static void search_box(void)
{
    const bool focused = search_focus && !search_editing;
    panel(42, 136, 500, 32, focused ? CYAN : 0x2b3d5cff,
          focused ? CYAN : 0x2b3d5cff);
    panel(43, 137, 498, 30, 0x101a2cff, 0x101a2cff);
    static const int ring[8][2] = {{0,-7},{5,-5},{7,0},{5,5},
                                   {0,7},{-5,5},{-7,0},{-5,-5}};
    for (unsigned i = 0; i < 8; ++i)
        panel(66 + ring[i][0] - 2, 152 + ring[i][1] - 2, 4, 4, CYAN, CYAN);
    panel(72, 158, 7, 3, CYAN, CYAN);
    char line[80];
    if (*search)
        snprintf(line, sizeof line, "Pesquisar: %s", search);
    else
        snprintf(line, sizeof line, "Pesquisar jogo...");
    label(88, 144, 15, *search || focused ? WHITE : MUTED, line);
    if (focused)
        label(392, 144, 13, CYAN, "X  Escrever");
}

static void platform_tabs(void)
{
    if (!public_counts[PKGI_PS3])
        for (unsigned i = 0; i < COMMERCIAL_COUNT; ++i)
            ++public_counts[commercial[i].platform];
    static unsigned counts[2][2][4], counts_generation;
    if (counts_generation != list_generation) {
        memset(counts, 0, sizeof counts);
        for (unsigned i = BUNDLED_COUNT; i < PKGI_FIRST + pkgi_count; ++i) {
            if (!catalog[i].id) continue;
            unsigned p = local_platform(i);
            for (unsigned mode = 0; mode < 2; ++mode) {
                if (!local_catalog_entry(i, mode != 0) || known_license_error(&catalog[i])) continue;
                ++counts[mode][0][p];
                if (preferred_candidate(i)) ++counts[mode][1][p];
            }
        }
        counts_generation = list_generation;
    }
    for (unsigned p = PKGI_PS1; p <= PKGI_PS3; ++p) {
        const int x = 42 + 259 * (int)(p - 1);
        const bool active = p == platform_filter;
        char title[64];
        if (tab == COMMERCIAL) snprintf(title, sizeof title, "PS%u | %u fichas", p, public_counts[p]);
        else {
            unsigned n = counts[tab == PKGI][available_only][p];
            snprintf(title, sizeof title, "PS%u | %u %s", p, n, available_only ? "candidatos" : "locais");
        }
        panel(x, 109, 246, 25, active ? (platform_focus ? WHITE : CYAN) : 0x2b3d5cff, active ? CYAN : 0x2b3d5cff);
        panel(x + 1, 110, 244, 23, active ? 0x243c58ff : 0x121e33ff, PANEL);
        label_center(x + 123, 113, 15, active ? WHITE : MUTED, title);
    }
}

static void search_header(unsigned count, const char *right)
{
    (void)count;
    platform_tabs();
    search_box();
    label(640, 143, 15, LAVENDER, right);
}

/* Modo de escrita: teclado na tela + sugestoes top10 ao vivo.
   So existe depois de selecionar a caixa Pesquisar; navegar na
   vitrine nunca digita letra (feedback fisico 0.5.2). */
static void draw_search_editor(const unsigned *indices, unsigned count)
{
    label(42, 112, 17, WHITE, "Pesquisar jogo");
    panel(42, 136, 764, 36, CYAN, CYAN);
    panel(43, 137, 762, 34, 0x101a2cff, 0x101a2cff);
    {
        static const int ring[8][2] = {{0,-7},{5,-5},{7,0},{5,5},
                                       {0,7},{-5,5},{-7,0},{-5,-5}};
        for (unsigned i = 0; i < 8; ++i)
            panel(66 + ring[i][0] - 2, 154 + ring[i][1] - 2, 4, 4, CYAN, CYAN);
        panel(72, 160, 7, 3, CYAN, CYAN);
    }
    {
        char line[64];
        snprintf(line, sizeof line, "%s_", *search ? search : "");
        label(88, 145, 17, WHITE, *search ? line : "Digite o nome do jogo_");
        char right[48];
        snprintf(right, sizeof right, "%u resultado(s)", count);
        label(650, 145, 14, MUTED, right);
    }
    /* Teclado a esquerda: caracteres 42px, acoes em linha larga
       propria (texto nunca vaza da caixa). */
    for (unsigned i = 0; i < BOLADAO_KEY_SPACE; ++i) {
        const int x = 42 + 46 * (int)(i % BOLADAO_KEY_COLS);
        const int y = 188 + 44 * (int)(i / BOLADAO_KEY_COLS);
        const bool focus = i == keyboard_selection && !suggestion_focus;
        panel(x, y, 42, 40, focus ? CYAN : 0x2b3d5cff,
              focus ? CYAN : 0x2b3d5cff);
        panel(x + 1, y + 1, 40, 38, focus ? 0x1b2c49ff : 0x121e33ff,
              focus ? 0x1b2c49ff : 0x101a2cff);
        label_center(x + 21, y + 10, 17, focus ? WHITE : LAVENDER,
                     boladao_keys[i]);
    }
    for (unsigned i = BOLADAO_KEY_SPACE; i < BOLADAO_KEY_COUNT; ++i) {
        const int x = 42 + 116 * (int)(i - BOLADAO_KEY_SPACE);
        const int y = 364;
        const bool focus = i == keyboard_selection && !suggestion_focus;
        panel(x, y, 112, 36, focus ? CYAN : 0x2b3d5cff,
              focus ? CYAN : 0x2b3d5cff);
        panel(x + 1, y + 1, 110, 34, focus ? 0x1b2c49ff : 0x121e33ff,
              focus ? 0x1b2c49ff : 0x101a2cff);
        label_center(x + 56, y + 10, 15, focus ? WHITE : LAVENDER,
                     boladao_keys[i]);
    }
    /* Sugestoes top10 a direita, nome completo, sem rede. */
    unsigned sugg[10];
    const unsigned n = tab == COMMERCIAL
        ? (*search ? boladao_suggest(commercial, sizeof commercial[0],
                                      offsetof(typeof(commercial[0]), name),
                                      indices, count, search, sugg, 10) : 0)
        : suggestions_for(indices, count, sugg);
    if (suggestion_selection >= n) suggestion_selection = n ? n - 1 : 0;
    label(518, 188, 14, MUTED, *search ? "Sugestões (L2/R2)" : "Comece a escrever");
    if (*search && !n)
        label(518, 216, 15, MUTED, "Nenhum jogo com esse nome.");
    for (unsigned i = 0; i < n; ++i) {
        const int y = 210 + 24 * (int)i;
        const bool focus = i == suggestion_selection;
        panel(518, y, 288, 22,
              focus && suggestion_focus ? CYAN : 0x2b3d5cff,
              focus && suggestion_focus ? CYAN : 0x2b3d5cff);
        panel(519, y + 1, 286, 20, focus ? 0x1b2c49ff : 0x121e33ff,
              focus ? 0x1b2c49ff : 0x101a2cff);
        static const int sugg_sizes[] = {14, 12, 11, 10};
        label_name_full(528, y + 3, 268, 1, sugg_sizes, 4,
                        focus ? WHITE : LAVENDER,
                        tab == COMMERCIAL ? commercial[sugg[i]].name
                                          : catalog[sugg[i]].name);
    }
    set_visible_covers(NULL, 0);
    set_cover_target(-1);
    /* Ajuda em area propria, so sob o teclado: nunca sobre a lista. */
    {
        int hx = 42;
        if (suggestion_focus) {
            hx = hint(hx, 412, BTN_X, "Abrir jogo");
            hint(hx, 412, BTN_CIRCLE, "Voltar ao teclado");
        } else {
            hx = hint(hx, 412, BTN_X, "Escrever");
            hx = hint(hx, 412, BTN_TRIANGLE, "Apagar");
            hint(hx, 412, BTN_CIRCLE, "Cancelar");
        }
    }
}

/* Lista vertical de resultados: um jogo embaixo do outro, com foto,
   nome, regiao, tamanho e status. 5 visiveis, rola com Cima/Baixo. */
static void draw_results(const unsigned *indices, unsigned count)
{
    char right[48];
    snprintf(right, sizeof right, "Página %u/%u",
             count ? selection / 5 + 1 : 0, (count + 4) / 5);
    search_header(count, right);
    if (selection >= count) selection = count ? count - 1 : 0;
    if (!count) {
        label(42, 196, 19, MUTED, "Nenhum jogo encontrado.");
        set_visible_covers(NULL, 0);
        return;
    }
    const unsigned first = selection / 5 * 5;
    int visible[COVER_SLOTS];
    unsigned shown = 0;
    for (unsigned i = first; i < first + 5 && i < count; ++i, ++shown) {
        const int y = 172 + 47 * (int)(i - first);
        game_row(&catalog[indices[i]], indices[i], i - first,
                 42, y, 765, 45, i == selection, true);
        visible[shown] = indices[i] >= PKGI_FIRST ? (int)indices[i] : -1;
    }
    set_visible_covers(visible, shown);
    set_cover_target(indices[selection] >= PKGI_FIRST
                     ? (int)indices[selection] : -1);
    {
        int hx = 42;
        label(hx, 419, 14, LAVENDER, "Cima/Baixo navegar   Esq/Dir página");
        hx += (int)text_width_est(14, "Cima/Baixo navegar   Esq/Dir página") + 26;
        hx = hint(hx, 416, BTN_X, "Ação");
        hint(hx, 416, BTN_CIRCLE, "Limpar busca");
    }
}

static void content(Transfer state)
{
    if (selected_game >= 0) { details(); return; }
    if (tab <= FAVORITES || tab == PKGI) {
        static unsigned indices[GAME_COUNT];
        const unsigned count = game_list(indices);
        if (selection >= count) selection = count ? count - 1 : 0;
        if (search_editing) { draw_search_editor(indices, count); return; }
        if (searching_now()) { draw_results(indices, count); return; }
        if (tab == PKGI || tab == HOME || (tab == SEARCH && pkgi_count)) {
            char line[150];
            platform_tabs();
            search_box();
            /* Sem sobreposicao (foto fisica 0.5.1): so a pagina aqui;
               Esq/Dir ja esta nas instrucoes do rodape da vitrine. */
            snprintf(line, sizeof line, "Página %u/%u",
                     count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(660, 143, 15, LAVENDER, line);
        } else if (tab == SEARCH || tab == LIBRARY) {
            char line[96];
            snprintf(line, sizeof line, "%.27s | %u jogos | Página %u/%u",
                     library_names[library_filter], count,
                     count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(42, 112, 17, WHITE, line);
            search_box();
            label(660, 144, 14, MUTED, "Cima: Pesquisar");
        } else if (false) {
            char title[92];
            snprintf(title, sizeof title, "%.29s | %u conteúdos | Página %u/%u",
                     library_names[library_filter], count, count ? selection / 3 + 1 : 0, (count + 2) / 3);
            label(42, 121, 18, WHITE, title);
        } else if (tab == HOME) {
            panel(42, 112, 765, 52, 0x2b3d5cff, PANEL);
            pkgi_diag_lines(54, 118, 15);
        } else label(42, 121, 18, WHITE, "Seus favoritos");
        if (!count && (tab == PKGI || tab == HOME || tab == SEARCH) && pkgi_count) {
            panel(42, 172, 765, 76, 0x2b3d5cff, PANEL);
            label(54, 188, 16, MUTED, available_only ? "Nenhum candidato nesta aba ou pesquisa." : "Nenhuma ficha local nesta plataforma ou busca.");
            char refs[128]; snprintf(refs, sizeof refs, "Triângulo: %u fichas de referência (não são downloads).", public_counts[platform_filter]);
            label(54, 218, 14, CYAN, refs);
        } else if (!count && tab == HOME && !pkgi_count) {
            panel(42, 172, 765, 76, 0x2b3d5cff, PANEL);
            pkgi_diag_lines(54, 182, 16);
            label(54, 228, 14, MUTED,
                  "Triângulo abre a referência. Meus jogos mostra os instalados.");
        } else if (!count)
            label(42, 182, 19, MUTED, tab == FAVORITES ?
                  "Nenhum favorito ainda. Triângulo marca um jogo." :
                  "Nenhum jogo encontrado.");
        if (tab == LIBRARY) {
            char filters[96];
            snprintf(filters, sizeof filters, "Região: %s",
                     (const char *[]){"Todas", "Global", "USA", "EUR", "JPN"}[region_filter]);
            int hx = hint(42, 403, BTN_SELECT, filters);
            snprintf(filters, sizeof filters, "Instalação: %s",
                     (const char *[]){"Todos", "Detectada", "Não detectada"}[compatibility_filter]);
            hint(hx, 403, BTN_R2, filters);
        }
        const unsigned first = selection / 3 * 3;
        for (unsigned i = first; i < first + 3 && i < count; ++i)
            card(&catalog[indices[i]], indices[i], 42 + 259 * (int)(i - first), i == selection && !search_focus && !platform_focus);
        if (tab == HOME || tab == PKGI || tab == SEARCH)
            set_cover_target(count && selection < count && indices[selection] >= PKGI_FIRST
                             ? (int)indices[selection] : -1);
        {
            /* Capas dos cards visiveis: fila de busca com debounce. */
            int wanted[3] = {-1, -1, -1};
            if (tab == HOME || tab == PKGI || tab == SEARCH || tab == LIBRARY)
                for (unsigned i = first; i < first + 3 && i < count; ++i)
                    if (indices[i] >= PKGI_FIRST)
                        wanted[i - first] = (int)indices[i];
            set_visible_covers(wanted, 3);
        }
        if (tab == HOME || tab == PKGI || tab == SEARCH) {
            label(42, 402, 13, LAVENDER, "L2/R2: consoles | Quadrado: busca | R3: versões");
            label(42, 419, 13, CYAN, available_only ?
                  "Select: catálogo local | Triângulo: referência" :
                  "Select: seleção sugerida | Triângulo: referência");
        }
        return;
    }
    if (tab == DOWNLOADS) { downloads(state); return; }
    if (tab == INSTALLED) {
        char line[76];
        snprintf(line, sizeof line, "%u títulos identificados | X: Jogar | Quadrado: atualizar", installed_count);
        label(42, 116, 17, CYAN, installed_readable ? line : "Acesso à lista de jogos indisponível.");
        const unsigned first = selection / 3 * 3;
        for (unsigned i = first; i < first + 3 && i < installed_count; ++i) {
            int y = 155 + 80 * (int)(i - first);
            panel(42, y, 765, 70, i == selection ? 0x30466aff : PANEL, PANEL);
            cover(&installed_art[i], i - first, 52, y + 4, 112, 61);
            static const int inst_sizes[] = {17, 15, 13, 11};
            label_name_full(172, y + 10, 420, 2, inst_sizes, 4, WHITE,
                            installed[i].title);
            snprintf(line, sizeof line, "%s  %s", installed[i].id, installed[i].version);
            label(172, y + 48, 13, LAVENDER, line);
            panel(680, y + 20, 112, 30, 0x2fbf71ff, 0x1e9e57ff);
            tri(696, y + 28, 696, y + 42, 708, y + 35, WHITE);
            label(716, y + 27, 15, WHITE, "Jogar");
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
        for (unsigned j = BUNDLED_COUNT; j < GAME_COUNT; ++j)
            if (catalog[j].id && package_bytes(&catalog[j], true))
                indices[count++] = j;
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
            if (!i)
                for (unsigned j = 0; j < SOURCE_COUNT - 1; ++j) count += sources[j].count;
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
        label(42, 385, 15, CYAN, "X  Importar    Quadrado  Abrir local    Triângulo  Editar URL pessoal");
        pkgi_diag_lines(42, 406, 13);
        return;
    }
    if (tab == COMMERCIAL) {
        static unsigned indices[COMMERCIAL_COUNT];
        const unsigned count = commercial_list(indices);
        if (selection >= count) selection = count ? count - 1 : 0;
        if (search_editing) { draw_search_editor(indices, count); return; }
        char line[130];
        snprintf(line, sizeof line, "%u fichas  |  Página %u/%u",
                 count, count ? selection / 5 + 1 : 0, (count + 4) / 5);
        platform_tabs();
        search_box();
        label(570, 144, 14, MUTED, line);
        const unsigned first = selection / 5 * 5;
        for (unsigned i = first; i < first + 5 && i < count; ++i) {
            const int y = 172 + 46 * (int)(i - first);
            const unsigned item = indices[i];
            panel(42, y, 500, 40, i == selection && !platform_focus ? CYAN : PANEL, PANEL);
            char name[128];
            boladao_fit_text(name, sizeof name, commercial[item].name, 40);
            label(54, y + 9, 17, i == selection ? CYAN : WHITE, name);
        }
        if (!count) label(54, 188, 16, MUTED, "Nenhuma ficha encontrada.");
        if (count && selection < count) {
            const unsigned item = indices[selection];
            int installed_index = -1;
            const int match = commercial_match(item, &installed_index);
            panel(558, 172, 249, 224, 0x2b3d5cff, PANEL);
            panel(561, 175, 243, 218, 0x121e33ff, 0x101a2cff);
            bool shown = false;
            if (match == -2 && installed_index >= 0)
                shown = cover(&installed_art[installed_index], 2, 573, 186, 219, 120);
            else if (match >= 0)
                shown = catalog_cover(&catalog[match], 2, 573, 186, 219, 120);
            if (!shown) {
                panel(573, 186, 219, 120, palette[item % 3], 0x121a38ff);
                char initials[4] = {0};
                unsigned used = 0;
                for (const char *p = commercial[item].name; *p && used < 2; ++p)
                    if ((*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))
                        initials[used++] = *p;
                if (!used) initials[0] = '?';
                label_center(682, 228, 34, WHITE, initials);
                label_center(682, 276, 13, MUTED, "capa não localizada");
            }
            char name[128];
            boladao_fit_text(name, sizeof name, commercial[item].name, 22);
            label(573, 316, 16, WHITE, name);
            const char *status = match == -2 ? "Instalado neste PS3" :
                match >= 0 ? (display_flow(&catalog[match]) == FLOW_UNAVAILABLE ? "X: ficha local" : "X: ação") :
                "Somente referência";
            label(573, 340, 13, CYAN, status);
            if (match >= 0) {
                const Game *game = &catalog[match];
                char size[32];
                if (game->expected_size) format_size(size, sizeof size, game->expected_size);
                else snprintf(size, sizeof size, "tamanho a consultar");
                snprintf(line, sizeof line, "Região %s | %s",
                         game->region ? game->region : "ALL", size);
                label(573, 362, 13, MUTED, line);
            } else {
                snprintf(line, sizeof line, "PS%u | somente referência", commercial[item].platform);
                label(573, 362, 13, MUTED, line);
            }
            set_cover_target(match >= (int)PKGI_FIRST ? match : -1);
        }
        label(42, 409, 14, MUTED,
              "L2/R2 consoles | Quadrado busca | Select catálogo local | Esq/Dir página");
        return;
    }
    if (tab == HELP) {
        const char *steps[] = {
            "L1 e R1 trocam de seção. X confirma. Círculo volta.",
            "Na vitrine e em Jogos do PKGi, escolha um jogo com capa.",
            "Pressione X para baixar e acompanhe em Downloads.",
            "Mantenha o aplicativo aberto durante o download.",
            "Instale pelo Gerenciador de Pacotes no XMB.",
            "Em Limpeza, apague arquivos parciais se faltar espaço."
        };
        panel(42, 122, 765, 282, 0x2b3d5cff, PANEL);
        panel(45, 125, 759, 276, 0x121e33ff, 0x101a2cff);
        for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i) {
            const int y = 142 + 44 * (int)i;
            panel(62, y, 34, 30, palette[i % 3], palette[i % 3]);
            char number[4];
            snprintf(number, sizeof number, "%u", i + 1);
            label_center(79, y + 4, 18, WHITE, number);
            label(112, y + 4, 18, WHITE, steps[i]);
        }
        label(42, 416, 14, LAVENDER,
              "Catálogo público: fichas públicas. Baixe somente pacotes autorizados.");
        return;
    }
    label(42, 131, 21, WHITE, "Diagnóstico local");
    label(42, 156, 15, MUTED, "Modelo, firmware e HEN/CFW: não identificados.");
    label(42, 180, 17, loaded_storage ? CYAN : WARNING,
          loaded_storage ? "Disco interno acessível" : "BOL-010  Disco interno indisponível");
    label(42, 222, 16, MUTED, "Teste de rede disponível ao baixar um título.");
    pkgi_diag_lines(42, 256, 15);
    {
        char line[130];
        unsigned library_total = 0;
        for (unsigned i = 1; i < SOURCE_COUNT; ++i)
            library_total += sources[i - 1].count;
        snprintf(line, sizeof line,
                 "Bibliotecas locais: %u título(s) importado(s) | Catálogo público: %u fichas",
                 library_total, (unsigned)COMMERCIAL_COUNT);
        label(42, 306, 14, MUTED, line);
    }
    label(42, 336, 15, CYAN, "Última operação de jogo:");
    if (*last_diagnostic) wrap(42, 358, 14, 73, last_diagnostic);
    else label(42, 358, 14, MUTED, "Nenhuma operação registrada.");
    label(42, 410, 13, MUTED, "Relatório: USRDIR/operations.log");
}

static void change_page(unsigned page)
{
    if (tab == DOWNLOADS && page != DOWNLOADS && active_game >= 0) {
        Transfer state = transfer_snapshot();
        if (state.state == COMPLETE || state.state == EXPORTED) { active_game = -1; queue_save(false); }
    }
    previous_tab = tab;
    tab = page;
    selection = page == SOURCES ? source_selection : 0;
    platform_focus = false;
    if (page == LIBRARY || page == SEARCH || page == COMMERCIAL || page == PKGI)
        library_filter = region_filter = compatibility_filter = 0;
    *search = 0;
    selected_game = -1;
    search_results = false;
    search_editing = false;
    search_focus = page == SEARCH;
    suggestion_selection = 0;
    keyboard_selection = 0;
    *notice = 0;
    if (page == INSTALLED) {
        refresh_installed();
        ++list_generation;
    }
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
        const unsigned index = pending[0];
        if (!*catalog[index].url || game_installed(&catalog[index]) || ready_bytes(&catalog[index]) || !installation_slot_free(&catalog[index])) {
            dequeue(0); continue;
        }
        if (known_license_error(&catalog[index])) {
            diagnostic_record("EDICAO_ERRO_RELATADO", catalog[index].title_id, (Transfer){0});
            dequeue(0);
            continue;
        }
        dequeue(0);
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

/* Cache negativo de capa: covers/<TITLE_ID>.miss064 evita buscar de novo
   o que ja falhou (vale 7 dias; depois tenta outra vez). */
static bool cover_miss_fresh(const Game *game)
{
    char path[128];
    snprintf(path, sizeof path, "%s/covers/%s.miss064", APP_DATA, game->title_id);
    struct stat info;
    const time_t now = time(NULL);
    return !stat(path, &info) && now >= info.st_mtim.tv_sec &&
           now - info.st_mtim.tv_sec < 30 * 60;
}
static void cover_miss_write(const Game *game)
{
    mkdir(APP_DATA "/covers", 0777);
    char path[128];
    snprintf(path, sizeof path, "%s/covers/%s.miss064", APP_DATA, game->title_id);
    FILE *file = fopen(path, "wb");
    if (file) fclose(file);
}

static void update_online_cover(Transfer state)
{
    if (online_requested >= 0 && !busy(state)) {
        const bool cancelled = cover_cancelled == online_requested;
        const bool decoded = !cancelled && state.state == COMPLETE &&
            !strcmp(cover_request_id, catalog[online_requested].title_id) &&
            (artwork_jpeg(APP_DATA "/cover.incoming.jpg", online_cover) ||
             artwork_png(APP_DATA "/cover.incoming.jpg", online_cover));
        if (decoded) {
            online_ready = online_requested;
            memcpy(cover_ready_id, cover_request_id, sizeof cover_ready_id);
            mkdir(APP_DATA "/covers", 0777);
            char path[128];
            snprintf(path, sizeof path, "%s/covers/%s.v056.argb", APP_DATA,
                     catalog[online_requested].title_id);
            char tmp[144];
            snprintf(tmp, sizeof tmp, "%s.tmp", path);
            FILE *cache = fopen(tmp, "wb");
            if (cache) {
                bool ok = fwrite(online_cover, 1, COVER_BYTES, cache) == COVER_BYTES;
                if (!fclose(cache) && ok) rename(tmp, path);
                else remove(tmp);
            }
            snprintf(path, sizeof path, "%s/covers/%s.miss064", APP_DATA,
                     catalog[online_requested].title_id);
            remove(path);
            for (unsigned i = 0; i < COVER_SLOTS; ++i)
                if (!strcmp(cover_slot_id[i], cover_ready_id)) { cover_game[i] = NULL; cover_slot_id[i][0] = 0; }
            cover_attempted[online_requested] = true;
            boot_log("capa ok: %s %s etapa=%u bytes=%llu",
                     catalog[online_requested].title_id,
                     catalog[online_requested].name, cover_stage,
                     (unsigned long long)state.received);
        } else if (!cancelled &&
                   next_cover_url((char[320]){0}, 320, &(unsigned){cover_stage + 1}, &catalog[online_requested])) {
            boot_log("capa falhou: %s %s etapa=%u codigo=%d detalhe=%d estado=%d",
                     catalog[online_requested].title_id,
                     catalog[online_requested].name, cover_stage,
                     state.code, state.detail, state.state);
            ++cover_stage;
            cover_stage_game = online_requested;
            cover_next_frame = frame + 20;
            online_attempted = online_requested;
            online_requested = -1;
            remove(APP_DATA "/cover.incoming.jpg");
            return;
        } else if (!cancelled) {
            cover_attempted[online_requested] = true;
            cover_retry_frame[online_requested] = frame + 108000;
            cover_miss_write(&catalog[online_requested]);
            boot_log("capa indisponivel: %s %s etapa=%u codigo=%d detalhe=%d; arte gerada, sem repetir por 30 minutos",
                     catalog[online_requested].title_id,
                     catalog[online_requested].name, cover_stage,
                     state.code, state.detail);
        }
        remove(APP_DATA "/cover.incoming.jpg");
        online_attempted = online_requested;
        online_requested = -1;
        cover_cancelled = -1;
        cover_stage = 0;
        cover_stage_game = -1;
        cover_next_frame = frame + 20; /* respiro: uma capa de cada vez */
    }
    /* Alvo unico: ficha aberta, item em foco ou um dos 3 cards da
       pagina. Debounce longo (parou de navegar ~1,5 s) para a
       navegacao nunca disputar com rede/disco. */
    if (frame < cover_next_frame || xmb_reason || deferred_game >= 0) return;
    int target = selected_game >= (int)PKGI_FIRST ? selected_game
                 : cover_target;
    if (target >= (int)PKGI_FIRST && cover_retry_frame[target] && frame >= cover_retry_frame[target]) {
        cover_retry_frame[target] = 0;
        cover_attempted[target] = false;
    }
    if (target >= (int)PKGI_FIRST && game_installed(&catalog[target])) cover_attempted[target] = true;
    if ((target < (int)PKGI_FIRST || cover_attempted[target] ||
         pkgi_games[target - PKGI_FIRST].platform != PKGI_PS3) &&
        frame - visible_covers_frame >= 12)
        for (unsigned i = 0; i < COVER_SLOTS; ++i) {
            const int candidate = visible_covers[i];
            if (candidate < (int)PKGI_FIRST || cover_attempted[candidate] ||
                pkgi_games[candidate - PKGI_FIRST].platform != PKGI_PS3 ||
                (online_ready == candidate && !strcmp(cover_ready_id, catalog[candidate].title_id))) continue;
            char path[128];
            snprintf(path, sizeof path, "%s/covers/%s.v056.argb", APP_DATA,
                     catalog[candidate].title_id);
            struct stat info;
            if (!stat(path, &info) && info.st_size == COVER_BYTES) {
                cover_attempted[candidate] = true;
                continue;
            }
            if (cover_miss_fresh(&catalog[candidate])) {
                cover_attempted[candidate] = true;
                cover_retry_frame[candidate] = frame + 108000;
                continue;
            }
            if (game_installed(&catalog[candidate])) continue;
            target = candidate;
            break;
        }
    if (target < (int)PKGI_FIRST || cover_attempted[target] ||
        pkgi_games[target - PKGI_FIRST].platform != PKGI_PS3 ||
        (online_ready == target && !strcmp(cover_ready_id, catalog[target].title_id)) ||
        online_requested >= 0 || importing ||
        active_game >= 0 || pending_count || busy(state)) return;
    if (selected_game < 0 && frame - cover_target_frame < 12 &&
        frame - visible_covers_frame < 12) return;
    const Game *game = &catalog[target];
    if (game_installed(game)) { cover_attempted[target] = true; return; }
    {
        char path[128];
        struct stat info;
        snprintf(path, sizeof path, "%s/covers/%s.v056.argb", APP_DATA,
                 game->title_id);
        if (!stat(path, &info) && info.st_size == COVER_BYTES) {
            cover_attempted[target] = true;
            return;
        }
        if (cover_miss_fresh(game)) {
            cover_attempted[target] = true;
            cover_retry_frame[target] = frame + 108000;
            return;
        }
    }
    if (cover_stage_game != target) { cover_stage = 0; cover_stage_game = target; }
    char url[320];
    if (!next_cover_url(url, sizeof url, &cover_stage, game)) {
        cover_attempted[target] = true;
        cover_retry_frame[target] = frame + 108000;
        cover_miss_write(game);
        boot_log("capa sem etapa valida: %s %s etapa=%u", game->title_id,
                 game->name, cover_stage);
        return;
    }
    boot_log("capa tentando: %s %s etapa=%u %s", game->title_id,
             game->name, cover_stage, url);
    remove(APP_DATA "/cover.incoming.jpg");
    snprintf(cover_request_id, sizeof cover_request_id, "%s", game->title_id);
    if (transfer_cover(url)) online_requested = target;
    else {
        cover_attempted[target] = true;
        cover_retry_frame[target] = frame + 3600;
        boot_log("capa nao iniciou: %s etapa=%u", game->title_id, cover_stage);
    }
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

static void open_xmb_instruction(int reason, int game)
{
    xmb_reason = reason; xmb_game = game; xmb_wait_system = false;
    if (reason == 1 && game >= 0)
        export_path(xmb_pkg_path, sizeof xmb_pkg_path, &catalog[game]);
}

static void on_input(unsigned primary, unsigned buttons)
{
    if (osk_source) return;
    if (deferred_game >= 0) {
        if (buttons & PAD_CTRL_CIRCLE) { deferred_game = -1; *notice = 0; }
        return;
    }
    const Transfer state = transfer_snapshot();
    if (xmb_reason) {
        if (buttons & PAD_CTRL_CIRCLE) { xmb_reason = 0; xmb_game = -1; }
        else if ((buttons & PAD_CTRL_CROSS) || (xmb_reason == 1 && (buttons & PAD_CTRL_SQUARE))) {
            if (xmb_reason == 1 && xmb_game >= 0 &&
                (game_installed(&catalog[xmb_game]) || !installation_slot_free(&catalog[xmb_game]))) {
                snprintf(notice, sizeof notice, "Jogo já instalado ou pasta existente. Nada será reinstalado.");
                xmb_reason = 0; xmb_game = -1;
            } else if (busy(state) || importing || online_requested >= 0) {
                if (online_requested >= 0) transfer_pause();
                snprintf(notice, sizeof notice, "Aguarde a operação atual antes de abrir o XMB.");
            } else if (xmb_reason == 1 && !exported_package(&catalog[xmb_game])) {
                snprintf(notice, sizeof notice, "Pacote não localizado. Volte e prepare novamente.");
                xmb_reason = 0; xmb_game = -1;
            } else {
                if (xmb_reason == 1 && xmb_game >= 0) {
                    const Game *game = &catalog[xmb_game];
                    diagnostic_handoff(game->title_id);
                }
                else if (xmb_game >= 0) diagnostic_record("JOGAR_XMB", catalog[xmb_game].title_id, (Transfer){0});
                /* Use the official PS-button exit flow. Do not run a local
                   webMAN request or force the process to exit from this modal. */
                xmb_wait_system = true;
            }
        }
        return;
    }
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
    if (search_editing) {
        if (buttons & PAD_CTRL_CIRCLE) {
            if (suggestion_focus) suggestion_focus = false;
            else cancel_search_editor();
            return;
        }
        if ((buttons & PAD_CTRL_L2) || (buttons & PAD_CTRL_R2)) {
            if ((buttons & PAD_CTRL_L2) && suggestion_selection)
                --suggestion_selection;
            if (buttons & PAD_CTRL_R2)
                ++suggestion_selection;
            suggestion_focus = true;
            return;
        }
        if (suggestion_focus && (buttons & PAD_CTRL_CROSS)) {
            if (tab == COMMERCIAL) {
                static unsigned public_indices[COMMERCIAL_COUNT];
                unsigned count = commercial_list(public_indices), suggestions[10];
                unsigned n = boladao_suggest(commercial, sizeof commercial[0],
                    offsetof(typeof(commercial[0]), name), public_indices, count, search, suggestions, 10);
                if (suggestion_selection < n) {
                    for (unsigned i = 0; i < count; ++i)
                        if (public_indices[i] == suggestions[suggestion_selection]) { selection = i; break; }
                    search_editing = false; search_focus = false; suggestion_focus = false; search_results = false;
                }
                return;
            }
            /* X na sugestao abre o jogo direto (tela do jogo). */
            static unsigned indices[GAME_COUNT];
            const unsigned count = tab == COMMERCIAL ? 0 : game_list(indices);
            unsigned sugg[10];
            const unsigned n = tab == COMMERCIAL ? 0
                : suggestions_for(indices, count, sugg);
            if (n && suggestion_selection < n) {
                selected_game = (int)sugg[suggestion_selection];
                search_editing = false;
                suggestion_focus = false;
                search_results = true;
            }
            return;
        }
        if (primary & PAD_CTRL_LEFT)
            keyboard_selection = boladao_key_move(keyboard_selection, -1, 0);
        if (primary & PAD_CTRL_RIGHT)
            keyboard_selection = boladao_key_move(keyboard_selection, 1, 0);
        if (primary & PAD_CTRL_UP)
            keyboard_selection = boladao_key_move(keyboard_selection, 0, -1);
        if (primary & PAD_CTRL_DOWN)
            keyboard_selection = boladao_key_move(keyboard_selection, 0, 1);
        BoladaoSearchAction action = BOLADAO_SEARCH_NONE;
        if (buttons & PAD_CTRL_CROSS)
            action = boladao_key_apply(search, sizeof search, keyboard_selection);
        else if (buttons & PAD_CTRL_TRIANGLE)
            action = boladao_key_apply(search, sizeof search, BOLADAO_KEY_BACKSPACE);
        else if (buttons & PAD_CTRL_SQUARE)
            action = boladao_key_apply(search, sizeof search, BOLADAO_KEY_SPACE);
        if (action == BOLADAO_SEARCH_CONFIRM) {
            static unsigned indices[GAME_COUNT];
            const unsigned count = tab == COMMERCIAL ? 0 : game_list(indices);
            confirm_search_editor(indices, count);
        } else if (buttons & (PAD_CTRL_CROSS | PAD_CTRL_TRIANGLE | PAD_CTRL_SQUARE)) {
            suggestion_selection = 0;
            suggestion_focus = false;
        }
        return;
    }
    if (buttons & PAD_CTRL_L1) {
        unsigned next = (tab + PAGE_COUNT - 1) % PAGE_COUNT;
        
        change_page(next); return;
    }
    if (buttons & PAD_CTRL_R1) {
        unsigned next = (tab + 1) % PAGE_COUNT;
        
        change_page(next); return;
    }
    if (buttons & PAD_CTRL_CIRCLE) {
        if (selected_game >= 0) selected_game = -1;
        else if (search_results) {
            search_results = false;
            *search = 0;
            selection = 0;
            search_focus = false;
        }
        else if (tab == DOWNLOADS && download_return) {
            if (active_game >= 0 && (state.state == COMPLETE || state.state == EXPORTED)) { active_game = -1; queue_save(false); }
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
        prepare_variant_selection();
        if (!variant_locked() && (primary & (PAD_CTRL_UP | PAD_CTRL_DOWN))) {
            const PkgiGame *variants[VARIANT_MAX];
            const unsigned vcount = game_variants(variants);
            if (variant_for != selected_game) {
                variant_for = selected_game;
                variant_selection = 0;
            }
            if ((primary & PAD_CTRL_UP) && variant_selection)
                --variant_selection;
            if ((primary & PAD_CTRL_DOWN) && variant_selection + 1 < vcount)
                ++variant_selection;
            const PkgiGame *chosen = chosen_variant();
            if (chosen) apply_variant(chosen);
        }
        Game *game = &catalog[selected_game];
        if ((buttons & PAD_CTRL_CROSS) && online_requested >= 0) {
            deferred_game = selected_game;
            cover_cancelled = online_requested; transfer_pause();
            snprintf(notice, sizeof notice, "Preparando ação; aguardando a capa parar. Círculo cancela.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && known_license_error(game)) {
            snprintf(notice, sizeof notice, "Edição com erro de licença relatado. Consulte sua aquisição no XMB.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) &&
            (game_installed(game) ||
             (chosen_variant() && title_installed(chosen_variant()->id)))) {
            const PkgiGame *chosen = chosen_variant();
            if (online_requested >= 0) { cover_attempted[online_requested] = true; cover_cancelled = online_requested; cover_next_frame = frame + 120; transfer_pause(); snprintf(notice, sizeof notice, "Capa pausada. Pressione X novamente para jogar."); }
            else if (busy(state)) snprintf(notice, sizeof notice, "Conclua o download atual antes de jogar.");
            else if (selected_game >= (int)PKGI_FIRST && pkgi_games[selected_game - PKGI_FIRST].platform != PKGI_PS3) { open_xmb_instruction(2, selected_game); }
            else launch_installed(chosen && title_installed(chosen->id)
                                  ? chosen->id : installed_title_for(game));
            return;
        }
        if (buttons & PAD_CTRL_CROSS) {
            const PkgiGame *chosen = chosen_variant();
            if (chosen && !ready_bytes(game)) apply_variant(chosen);
            game = &catalog[selected_game];
        }
        if ((buttons & PAD_CTRL_CROSS) && known_license_error(game)) {
            snprintf(notice, sizeof notice, "Edição com erro de licença relatado. Nenhum download iniciado.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && ready_bytes(game)) {
            if (online_requested >= 0) { cover_attempted[online_requested] = true; cover_cancelled = online_requested; cover_next_frame = frame + 120; transfer_pause(); snprintf(notice, sizeof notice, "Capa pausada. Pressione X novamente para instalar."); }
            else if (busy(state) || importing)
                snprintf(notice, sizeof notice, "Aguarde a operação atual para preparar o PKG.");
            else if (!installation_slot_free(game)) {
                diagnostic_record("INSTALACAO_BLOQUEADA", game->title_id, (Transfer){.code=20});
                snprintf(notice, sizeof notice, "Pasta do jogo existente ou protegida. Nada será reinstalado.");
            }
            else if (active_game >= 0 && active_game != selected_game &&
                     !package_bytes(&catalog[active_game], false))
                snprintf(notice, sizeof notice, "Conclua ou cancele o item ativo antes de preparar outro PKG.");
            else {
                active_game = selected_game;
                queue_save(true);
                if (transfer_export(game)) auto_install_prompt = active_game;
                change_page(DOWNLOADS);
            }
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && selected_game >= (int)PKGI_FIRST && !chosen_variant()) {
            snprintf(notice, sizeof notice, "Sem pacote confirmado para esta edição. Nenhum download iniciado.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && !*game->url) {
            snprintf(notice, sizeof notice, "Sem endereço de PKG. Selecione outra versão.");
            return;
        }
        if ((buttons & PAD_CTRL_CROSS) && !installation_slot_free(game)) {
            diagnostic_record("DOWNLOAD_BLOQUEADO", game->title_id, (Transfer){.code=20});
            snprintf(notice, sizeof notice, "Identificador ocupado ou não verificável. Download bloqueado.");
            return;
        }
        if (buttons & PAD_CTRL_TRIANGLE) {
            favorites[selected_game] = !favorites[selected_game];
            ++list_generation;
            favorites_io(true);
        }
        if ((buttons & PAD_CTRL_CROSS) && !game_installed(game) && !ready_bytes(game)) {
            if (importing) {
                snprintf(notice, sizeof notice, "Aguarde a importação da biblioteca.");
                return;
            }
            if (online_requested >= 0) {
                if (pending_count >= QUEUE_LIMIT) {
                    snprintf(notice, sizeof notice, "Fila cheia. Cancele um item para continuar.");
                    return;
                }
                for (unsigned i = 0; i < pending_count; ++i)
                    if (pending[i] == (unsigned)selected_game) { dequeue(i); break; }
                memmove(pending + 1, pending, pending_count * sizeof pending[0]);
                pending[0] = (unsigned)selected_game;
                ++pending_count;
                queue_save(false);
                start_after_cover = true;
                transfer_pause();
            } else if (!busy(state)) {
                const int previous = active_game;
                if (previous >= 0 && previous != selected_game && state.state != COMPLETE &&
                    state.state != EXPORTED && !package_bytes(&catalog[previous], false)) {
                    if (pending_count >= QUEUE_LIMIT) {
                        snprintf(notice, sizeof notice, "Fila cheia. Cancele um item para continuar.");
                        return;
                    }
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
                if (!queued) {
                    if (pending_count >= QUEUE_LIMIT) {
                        snprintf(notice, sizeof notice, "Fila cheia. Cancele um item para continuar.");
                        return;
                    }
                    pending[pending_count++] = (unsigned)selected_game;
                }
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
        if (buttons & (PAD_CTRL_L2 | PAD_CTRL_R2)) {
            platform_filter = (platform_filter - 1 + ((buttons & PAD_CTRL_L2) ? 2 : 1)) % 3 + 1;
            selection = 0; search_focus = false;
            ++list_generation;
            set_cover_target(-1);
            return;
        }
        static unsigned indices[COMMERCIAL_COUNT];
        const unsigned count = commercial_list(indices);
        if (primary & PAD_CTRL_SELECT) {
            char keep[sizeof search]; snprintf(keep, sizeof keep, "%s", search);
            change_page(HOME); available_only = false; ++list_generation;
            snprintf(search, sizeof search, "%s", keep); return;
        }
        search_focus = false;
        if (platform_focus) {
            if (primary & PAD_CTRL_LEFT) platform_filter = (platform_filter + 1) % 3 + 1;
            if (primary & PAD_CTRL_RIGHT) platform_filter = platform_filter % 3 + 1;
            if (primary & (PAD_CTRL_LEFT | PAD_CTRL_RIGHT)) { selection = 0; ++list_generation; set_cover_target(-1); }
            if ((primary & PAD_CTRL_DOWN) || (buttons & PAD_CTRL_CROSS)) platform_focus = false;
            if (buttons & PAD_CTRL_SQUARE) { platform_focus = false; open_search_editor(); }
            return;
        }
        if ((primary & PAD_CTRL_UP) && selection == 0) { platform_focus = true; return; }
        if (buttons & PAD_CTRL_SQUARE) {
            open_search_editor();
            return;
        }
        if (!search_focus) {
            if ((primary & PAD_CTRL_UP) && selection) --selection;
            if ((primary & PAD_CTRL_DOWN) && selection + 1 < count) ++selection;
            if (primary & PAD_CTRL_LEFT) selection = selection >= 5 ? selection - 5 : 0;
            if ((primary & PAD_CTRL_RIGHT) && count) selection = selection + 5 < count ? selection + 5 : count - 1;
            if (((buttons & PAD_CTRL_CROSS) || (primary & PAD_CTRL_R3)) && selection < count) {
                int installed_index = -1;
                const int match = commercial_match(indices[selection], &installed_index);
                if (match >= 0) { selected_game = match; variant_for = -1; if (buttons & PAD_CTRL_CROSS) on_input(0, PAD_CTRL_CROSS); }
                else if (match == -2 && installed_index >= 0) { change_page(INSTALLED); selection = (unsigned)installed_index; }
                else snprintf(notice, sizeof notice, "Ficha informativa; sem pacote autorizado correspondente.");
            }
        }
    } else if (tab <= FAVORITES || tab == PKGI) {
        if ((tab == HOME || tab == PKGI || tab == SEARCH) && (primary & PAD_CTRL_SELECT)) {
            available_only = !available_only; selection = 0; platform_focus = false;
            ++list_generation; set_visible_covers(NULL, 0); set_cover_target(-1); return;
        }
        if ((tab == HOME || tab == PKGI || tab == SEARCH) && (buttons & PAD_CTRL_TRIANGLE)) {
            char keep[sizeof search]; snprintf(keep, sizeof keep, "%s", search);
            change_page(COMMERCIAL); snprintf(search, sizeof search, "%s", keep);
            set_visible_covers(NULL,0); set_cover_target(-1); return;
        }
        if ((tab == HOME || tab == PKGI || tab == SEARCH) &&
            (buttons & (PAD_CTRL_L2 | PAD_CTRL_R2))) {
            platform_filter = (platform_filter - 1 + ((buttons & PAD_CTRL_L2) ? 2 : 1)) % 3 + 1;
            selection = 0;
            search_focus = false;
            ++list_generation;
            set_visible_covers(NULL, 0);
            set_cover_target(-1);
            return;
        }
        if ((tab == HOME || tab == PKGI || tab == SEARCH) && !search_results) {
            if (platform_focus) {
                if (primary & PAD_CTRL_LEFT) platform_filter = (platform_filter + 1) % 3 + 1;
                if (primary & PAD_CTRL_RIGHT) platform_filter = platform_filter % 3 + 1;
                if (primary & (PAD_CTRL_LEFT | PAD_CTRL_RIGHT)) { selection = 0; ++list_generation; }
                if ((primary & PAD_CTRL_DOWN) || (buttons & PAD_CTRL_CROSS)) platform_focus = false;
                if (buttons & PAD_CTRL_SQUARE) { platform_focus = false; open_search_editor(); }
                return;
            }
            if ((primary & PAD_CTRL_UP) && selection < 3) { platform_focus = true; return; }
        }
        static unsigned indices[GAME_COUNT];
        if (searching_now() && search_results) {
            /* Lista vertical: Cima/Baixo um a um, Esq/Dir pagina. */
            unsigned count = game_list(indices);
            if (selection >= count) selection = count ? count - 1 : 0;
            if ((primary & PAD_CTRL_UP) && selection) --selection;
            if ((primary & PAD_CTRL_DOWN) && selection + 1 < count) ++selection;
            if ((primary & PAD_CTRL_LEFT) && selection >= 5) selection -= 5;
            else if (primary & PAD_CTRL_LEFT) selection = 0;
            if ((primary & PAD_CTRL_RIGHT) && count)
                selection = selection + 5 < count ? selection + 5 : count - 1;
            if (((buttons & PAD_CTRL_CROSS) || (primary & PAD_CTRL_R3)) && selection < count) {
                selected_game = (int)indices[selection]; variant_for = -1;
                if (buttons & PAD_CTRL_CROSS) on_input(0, PAD_CTRL_CROSS);
            }
        } else {
            if (tab == LIBRARY) {
                if (primary & PAD_CTRL_SELECT) { region_filter = (region_filter + 1) % 5; selection = 0; }
                if ((buttons & PAD_CTRL_R2) && !search_results) { compatibility_filter = (compatibility_filter + 1) % 3; selection = 0; }
            }
            unsigned count = game_list(indices);
            if (tab == HOME || tab == PKGI || tab == SEARCH || tab == LIBRARY) {
                if (primary & PAD_CTRL_UP) selection = selection >= 3 ? selection - 3 : 0;
                if ((primary & PAD_CTRL_DOWN) && count) selection = selection + 3 < count ? selection + 3 : count - 1;
                search_focus = false;
            }
            if (search_box_available() &&
                ((buttons & PAD_CTRL_SQUARE) ||
                 (search_focus && (buttons & PAD_CTRL_CROSS)))) {
                open_search_editor();
                return;
            }
            if (!search_focus) {
                if ((primary & PAD_CTRL_LEFT) && selection) --selection;
                if ((primary & PAD_CTRL_RIGHT) && selection + 1 < count) ++selection;
                if (((buttons & PAD_CTRL_CROSS) || (primary & PAD_CTRL_R3)) && selection < count) {
                    selected_game = (int)indices[selection];
                    variant_for = -1;
                    if (buttons & PAD_CTRL_CROSS) on_input(0, PAD_CTRL_CROSS);
                }
            }
        }
    } else if (tab == DOWNLOADS && !importing) {
        if (online_requested >= 0) {
            if (buttons & PAD_CTRL_CROSS) transfer_pause();
            return;
        }
        if ((buttons & PAD_CTRL_R2) && pending_count &&
            (state.state == COMPLETE || state.state == EXPORTED)) {
            next_download();
        } else if (buttons & PAD_CTRL_SQUARE) {
            if (active_game >= 0 && (state.state == CONNECTING || state.state == DOWNLOADING)) {
                cancel_active = true;
                transfer_pause();
            } else if (!busy(state)) {
                if (active_game >= 0) active_game = -1;
                else if (pending_count) dequeue(0);
                queue_save(false);
            }
        } else if (buttons & PAD_CTRL_TRIANGLE) {
            if (state.state == CONNECTING || state.state == DOWNLOADING) transfer_pause();
            else if (!busy(state)) change_page(CLEANUP);
        } else if (buttons & PAD_CTRL_CROSS) {
            if (active_game < 0) next_download();
            else if (known_license_error(&catalog[active_game])) {
                snprintf(notice, sizeof notice, "Edição com erro relatado. Pacote preservado.");
            }
            else if (state.state == EXPORTED) { open_xmb_instruction(1, active_game); }
            else if (state.state == COMPLETE || (state.state == FAILED && ready_bytes(&catalog[active_game]))) {
                if (transfer_export(&catalog[active_game])) auto_install_prompt = active_game;
            }
            else if (state.state == FAILED || state.state == PAUSED) transfer_start(&catalog[active_game]);
        }
    } else if (tab == DIAG && (buttons & PAD_CTRL_SQUARE)) change_page(COMMERCIAL);
    else if (tab == STORAGE && buttons & PAD_CTRL_CROSS) change_page(CLEANUP);
    else if (tab == INSTALLED || tab == CLEANUP) {
        if (tab == INSTALLED && (buttons & PAD_CTRL_SQUARE)) {
            refresh_installed();
            ++list_generation;
        }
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
        if (tab == INSTALLED && selection < count &&
            (buttons & PAD_CTRL_CROSS)) {
            if (busy(state))
                snprintf(notice, sizeof notice, "Conclua o download atual antes de jogar.");
            else launch_installed(installed[selection].id);
        }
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
    /* 0.5.1: boot provado no hardware (0.4.7 abriu no PS3 fisico), a
       escada diagnostica de cores saiu. Abertura direta na tela de
       loading futurista, mantendo a ordem provada: video primeiro,
       callback/pad depois do video, fonte/capas, disco e log fora do
       caminho critico (buffer em memoria, arquivo aberto na etapa 2). */
    bool first_run = false;
    bool startup_complete = false;
    FILE *welcome = NULL;
    const int video = tiny3d_Init(1024 * 1024);
    if (video < 0) return 1;
    boot_log("PS3 BOLADAO 0.6.9-preview boot (log em buffer)");
    boot_log("etapa 0 video: tiny3d_Init=%d", video);
    if (!boot_progress_to(0, 0, 1, "Ligando o vídeo")) goto shutdown;
    if (!boot_progress_to(0, 1, 1, "Vídeo pronto")) goto shutdown;

    /* Etapa 1: callback do sistema (slot 0; o tiny3d usa o 3) e pad,
       depois do video, como nos samples oficiais. */
    if (!boot_progress_to(1, 0, 1, "Preparando o controle")) goto shutdown;
    const int callback = cellSysutilRegisterCallback(0, system_callback, NULL);
    callback_ready = callback == 0;
    const int pad = ioPadInit(7);
    pad_ready = pad == 0;
    boot_log("etapa 1 controle: ioPadInit=%d callback=%d", pad, callback);
    if (!pad_ready) {
        snprintf(notice, sizeof notice, "Controle indisponível. Use o botão PS para sair.");
        boot_warn(BOL_BOOT_PAD, 1, "Controle indisponível",
                  "O controle não respondeu na abertura. Confira a conexão "
                  "dele; o botão PS volta ao XMB.");
    }
    if (!callback_ready)
        boot_warn(BOL_BOOT_CALLBACK, 1, "Botão PS sem confirmação",
                  "O aviso de saída do sistema não foi registrado. Use "
                  "Start ou Círculo dentro do app para voltar ao XMB.");
    if (!boot_progress_to(1, 1, 1, pad_ready ? "Controle pronto" : "Sem controle"))
        goto shutdown;

    /* Etapa 2: fonte bitmap larga (celula 24x36, Latin-1 completo), textura
       das capas, disco e abertura do boot.log. */
    if (!boot_progress_to(2, 0, 1, "Preparando fonte e capas")) goto shutdown;
    unsigned char *texture = tiny3d_AllocTexture(512 * 1024);
    if (texture) {
        ResetFont();
        unsigned char *next = AddFontFromBitmapArray(bitmap, texture, 32, 255,
                                                     24, 36, 8, BIT7_FIRST_PIXEL);
        SetCurrentFont(0);
        SetFontZ(0.0f);
        font_ready = true;
        boot_log("etapa 2 fonte: ok, textura usada=%ld bytes",
                 (long)(next - texture));
    } else {
        boot_warn(BOL_BOOT_FONT, 2, "Fonte indisponível",
                  "A memória de vídeo da fonte não foi alocada. Os textos "
                  "podem não aparecer; a porcentagem e a barra funcionam.");
    }
    cover_memory = tiny3d_AllocTexture(COVER_SLOTS * COVER_BYTES);
    boot_log("etapa 2 capas: %s", cover_memory ? "ok" : "sem memoria RSX");
    if (!cover_memory)
        boot_warn(BOL_BOOT_COVERS, 2, "Capas indisponíveis",
                  "A memória de vídeo das capas não foi alocada. Os jogos "
                  "aparecem sem capa nesta sessão.");
    welcome = fopen(APP_DATA "/welcome", "rb");
    first_run = welcome == NULL;
    if (welcome) fclose(welcome);
    loaded_storage = storage_free(&free_bytes);
    boot_log("etapa 2 disco: primeira_execucao=%d armazenamento=%d",
             first_run, loaded_storage);
    boot_log_open();
    diagnostic_load();
    boot_log("etapa 2 log: boot.log %s", boot_log_file ? "aberto" : "falhou");
    if (!boot_progress_to(2, 1, 1, font_ready ? "Fonte e capas prontas"
                                              : "Seguindo sem fonte"))
        goto shutdown;

    /* Etapas 3 a 6: leitura local limitada, na thread principal, com a
       porcentagem avancando so pelo trabalho ja feito. Sem thread de
       startup: se algo travar, a tela e a ultima linha do boot.log
       identificam a etapa. Start/Circulo/PS sai entre etapas. */
    if (!boot_progress_to(3, 0, 1, "Procurando jogos no console")) goto shutdown;
    boot_log("etapa 3 instalados: inicio");
    refresh_installed();
    diagnostic_check_handoff();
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
    tab = HOME;
    if (installed_after_handoff >= 0) {
        tab = INSTALLED;
        selection = (unsigned)installed_after_handoff;
        snprintf(notice, sizeof notice, "Instalação detectada. X para jogar.");
    }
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
    boot_log_sync();

    unsigned last_primary = 0, last_buttons = 0, repeat_frame = 0;
    while (!quit) {
        cellSysutilCheckCallback();
        if (quit || tiny3d_ExitRequested()) { quit = true; break; }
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
            unsigned edges = primary & ~last_primary;
            const unsigned directions = primary & (PAD_CTRL_UP | PAD_CTRL_DOWN | PAD_CTRL_LEFT | PAD_CTRL_RIGHT);
            if (directions != (last_primary & (PAD_CTRL_UP | PAD_CTRL_DOWN | PAD_CTRL_LEFT | PAD_CTRL_RIGHT)))
                repeat_frame = frame + 18;
            else if (directions && frame >= repeat_frame) { edges |= directions; repeat_frame = frame + 5; }
            on_input(edges, buttons & ~last_buttons);
            last_primary = primary; last_buttons = buttons;
        }
        if (quit || tiny3d_ExitRequested()) { quit = true; break; }
        Transfer state = transfer_snapshot();
        diagnostic_transfer(state);
        update_online_cover(state);
        if (importing) finish_import(state);
        if (deferred_game >= 0 && online_requested < 0 && !busy(state)) {
            selected_game = deferred_game; deferred_game = -1;
            *notice = 0;
            on_input(0, PAD_CTRL_CROSS);
            state = transfer_snapshot();
        }
        if (auto_install_prompt >= 0 && (auto_install_prompt != active_game || tab != DOWNLOADS)) auto_install_prompt = -1;
        if (auto_install_prompt >= 0 && state.state == EXPORTED &&
            auto_install_prompt == active_game && tab == DOWNLOADS) {
            open_xmb_instruction(1, active_game); auto_install_prompt = -1;
        } else if (auto_install_prompt >= 0 && state.state == FAILED) auto_install_prompt = -1;
        if (start_after_cover && online_requested < 0 && !busy(state)) {
            start_after_cover = false;
            next_download();
            state = transfer_snapshot();
        }
        if (cancel_active && !busy(state)) {
            cancel_active = false;
            active_game = -1;
            queue_save(false);
        }
        static bool saved_completed;
        static int prepared_game = -1;
        if (active_game >= 0 && state.state == COMPLETE) {
            if (!saved_completed) queue_save(true);
            saved_completed = true;
            if (tab == DOWNLOADS && prepared_game != active_game && !xmb_reason &&
                !known_license_error(&catalog[active_game]) &&
                installation_slot_free(&catalog[active_game])) {
                prepared_game = active_game;
                if (transfer_export(&catalog[active_game])) auto_install_prompt = active_game;
                state = transfer_snapshot();
            }
        } else { saved_completed = false; prepared_game = -1; }
        frame_begin(boot_tints[7]);
        panel(0, 0, 848, 512, 0x0a1023ff, 0x0d1526ff);
        nav();
        content(state);
        if (*notice) label(42, 427, 14, WARNING, notice);
        panel(32, 454, 785, 32, PANEL, PANEL);
        {
            int hx = 48;
            hx += button_icon(hx, 459, BTN_L1) + 4;
            hx = hint(hx, 459, BTN_R1, "Seções");
            hx = hint(hx, 459, BTN_X, "Confirmar");
            hx = hint(hx, 459, BTN_CIRCLE, "Voltar");
            hint(hx, 459, BTN_START, "Sair");
        }
        if (xmb_reason) {
            panel(72, 112, 704, 290, CYAN, 0x2b3d5cff);
            panel(76, 116, 696, 282, 0x141f3aff, 0x10172eff);
            label(96, 132, 23, WHITE, xmb_reason == 1 ? "PKG pronto para instalar" : "Jogar pelo menu do PS3");
            label(96, 166, 15, MUTED, xmb_reason == 1 ?
                  "O instalador nativo abre no menu do PS3 (XMB)." :
                  "O sistema inicia este clássico pelo XMB.");
            if (xmb_reason == 1 && xmb_game >= 0) {
                const char *file = xmb_pkg_path;
                label(96, 195, 15, CYAN, "Alternativa manual: Jogo > Gerenciador de Pacotes");
                label(96, 219, 15, WHITE, "Instalar arquivos PKG > Armazenamento interno");
                wrap(96, 243, 15, 62, strrchr(file, '/') + 1);
                label(96, 294, 14, MUTED, "Confirme no PS3. Reabra o Boladão para jogar.");
                label(96, 320, 13, xmb_wait_system ? CYAN : MUTED, xmb_wait_system ?
                      "Agora aperte PS no controle > Sair do jogo." :
                      "X: salvar a etapa. Depois use o botão PS para sair.");
            } else {
                label(96, 220, 16, WHITE, "Abra o título instalado dentro da coluna Jogo.");
                label(96, 260, 15, MUTED, "A licença é validada pelo próprio PS3.");
                if (xmb_wait_system) label(96, 320, 14, CYAN, "Agora aperte PS > Sair do jogo.");
            }
            int hx = hint(96, 358, BTN_X, "Preparar saída");
            hint(hx, 358, BTN_CIRCLE, "Ficar aqui");
        } else if (exit_confirm || cleanup >= 0) {
            panel(108, 158, 632, 170, CYAN, 0x2b3d5cff);
            panel(112, 162, 624, 162, 0x141f3aff, 0x10172eff);
            label(132, 182, 23, WHITE, cleanup >= 0 ? "Remover arquivo parcial?" : "Sair do aplicativo?");
            label(132, 226, 16, MUTED, cleanup >= 0 ? catalog[cleanup].name :
                  busy(state) ? "Sair interrompe o download atual." : "Você voltará ao menu do PS3.");
            {
                int hx = hint(132, 268, BTN_X, "Confirmar");
                hint(hx, 268, BTN_CIRCLE, "Cancelar");
            }
        }
        tiny3d_Flip();
        ++frame;
    }
shutdown:
    boot_log("encerrando: quit=%d", quit);
    transfer_shutdown();
    boot_log("saida: transferencias encerradas");
    if (startup_complete)
        queue_save(cancel_active || (active_game >= 0 && package_bytes(&catalog[active_game], false)));
    free(pkgi_games);
    if (first_run) {
        welcome = fopen(APP_DATA "/welcome", "wb");
        if (welcome) fclose(welcome);
    }
    boot_log("saida: fila e dados salvos");
    if (callback_ready) cellSysutilUnregisterCallback(0);
    if (pad_ready) ioPadEnd();
    boot_log("saida: controle e callback encerrados; aguardando RSX");
    boot_log_sync();
    tiny3d_Exit();
    boot_log("saida: RSX %s; devolvendo controle ao sistema",
             tiny3d_ShutdownOK() ? "sincronizado" : "sem confirmacao no prazo");
    boot_log_sync();
    if (boot_log_file) fclose(boot_log_file);
    return 0;
}
