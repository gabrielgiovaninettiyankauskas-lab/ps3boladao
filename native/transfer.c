#include "transfer.h"
#include "library.h"
#include "background.h"
#include "pkg_layout.h"
#include "game_flow.h"
#include "installer_bridge.h"
#include "resume_prefix.h"
#include <cell/cell_fs.h>
#include <cell/hash/libsha256.h>
#include <http/https.h>
#include <ssl/ssl.h>
#include <net/net.h>
#include <sysmodule/sysmodule.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static bool joinable;
static atomic_bool stop;
static Transfer progress;
static char library_url[LIBRARY_URL];
static bool cover_request,background_request;
static bool cancelled(void) { return atomic_load(&stop); }

/* Exported by PS3DK libhttp. Older PSL1GHT-compatible headers omit it. */
extern s32 httpResponseGetHeader(httpTransId tid, httpHeader *header, const char *name,
                                 void *pool, u32 pool_size, u32 *required);

bool storage_free(uint64_t *bytes)
{
    uint32_t block_size;
    uint64_t blocks;
    if (cellFsGetFreeSize("/dev_hdd0", &block_size, &blocks) != 0 ||
        !block_size || blocks > UINT64_MAX / block_size)
        return false;
    *bytes = blocks * block_size;
    return true;
}

static void path(char *out, size_t count, const Game *game, bool partial)
{
    snprintf(out, count, "%s/%s.%s", APP_DOWNLOADS, game->id, partial ? "part" : "pkg");
}

static uint64_t file_bytes(const Game *game, const char *file, bool partial);

static bool path_exists(const char *file)
{
    CellFsStat info;
    return cellFsStat(file, &info) == 0;
}

void export_path(char *out, unsigned size, const Game *game)
{
    char legacy[160], friendly[160], named[72], alternate[160];
    snprintf(legacy, sizeof legacy, "%s/BOLD00001-%s-%s.pkg", PACKAGES, game->title_id, game->id);
    pkg_friendly_name(named, sizeof named, game->name);
    snprintf(friendly, sizeof friendly, "%s/%s.pkg", PACKAGES, named);
    snprintf(alternate, sizeof alternate, "%s/%s [%s].pkg", PACKAGES, named, game->title_id);
    /* Reaproveita exportação anterior e nunca substitui outro título. */
    const char *chosen = file_bytes(game, legacy, false) ? legacy :
        file_bytes(game, friendly, false) ? friendly :
        file_bytes(game, alternate, false) ? alternate :
        !path_exists(friendly) ? friendly : alternate;
    snprintf(out, size, "%s", chosen);
}

bool protected_game(const Game *game)
{
    return pkg_protected_title(game->title_id, game->name);
}

bool installation_slot_free(const Game *game)
{
    const char *id = game->title_id;
    if (!id || strlen(id) != 9 || strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 ||
        protected_game(game)) return false;
    char target[48];
    struct stat info;
    if (stat("/dev_hdd0/game", &info) || !S_ISDIR(info.st_mode)) return false;
    snprintf(target, sizeof target, "/dev_hdd0/game/%s", id);
    return stat(target, &info) != 0 && errno == ENOENT;
}

static bool hash_matches(const Game *game, const char *file)
{
    if (!game->sha256 || !*game->sha256) return true;
    FILE *input = fopen(file, "rb");
    if (!input) return false;
    CellSha256WorkArea context;
    unsigned char data[16384], digest[CELL_SHA256_DIGEST_SIZE];
    size_t count;
    bool ok = cellSha256BlockInit(&context) == 0;
    while (ok && !atomic_load(&stop) && (count = fread(data, 1, sizeof data, input)) != 0)
        ok = cellSha256BlockUpdate(&context, data, (unsigned)count) == 0;
    ok = ok && !atomic_load(&stop) && !ferror(input) &&
         cellSha256BlockResult(&context, digest) == 0;
    fclose(input);
    if (!ok) return false;
    const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < sizeof digest; ++i)
        if (hex[digest[i] >> 4] != game->sha256[i * 2] ||
            hex[digest[i] & 15] != game->sha256[i * 2 + 1]) return false;
    return true;
}

static uint64_t file_bytes(const Game *game, const char *file, bool partial)
{
    /* LV2 exposes the full 64-bit length; libc stat may truncate large PKGs. */
    CellFsStat info;
    if (cellFsStat(file, &info) != 0 || !S_ISREG(info.st_mode) || !info.st_size) return 0;
    if (partial) return (uint64_t)info.st_size;
    FILE *input = fopen(file, "rb");
    if (!input) return 0;
    unsigned char header[PKG_HEADER_BYTES];
    const size_t count = fread(header, 1, sizeof header, input);
    fclose(input);
    return pkg_checked_size(header, count, (uint64_t)info.st_size,
                            game->expected_size, game->title_id);
}

uint64_t package_bytes(const Game *game, bool partial)
{
    char file[160];
    path(file, sizeof file, game, partial);
    return file_bytes(game, file, partial);
}

uint64_t exported_bytes(const Game *game)
{
    char file[160];
    export_path(file, sizeof file, game);
    return file_bytes(game, file, false);
}

bool exported_package(const Game *game)
{
    return exported_bytes(game) != 0;
}

bool maintenance_stat(const char *path,uint64_t *bytes,uint64_t *modified)
{
    CellFsStat info;
    if (cellFsStat(path,&info) || !S_ISREG(info.st_mode)) return false;
    *bytes=info.st_size;
    *modified=info.st_mtime;
    return true;
}

static bool strong_etag(const char *tag)
{
    const size_t n = strlen(tag);
    if (n < 2 || n >= 128 || tag[0] != '"' || tag[n - 1] != '"') return false;
    for (size_t i = 1; i + 1 < n; ++i)
        if ((unsigned char)tag[i] < 33 || (unsigned char)tag[i] > 126 || tag[i] == '"') return false;
    return true;
}

static bool response_header(httpTransId transaction, const char *name, char value[128])
{
    httpHeader header;
    char pool[512];
    if (httpResponseGetHeader(transaction, &header, name, pool, sizeof pool, NULL) < 0 ||
        !header.value || strlen(header.value) >= 128) return false;
    strcpy(value, header.value);
    return true;
}

static uint64_t resumable(const Game *game, const char *partial, const char *metadata,
                          char etag[128], uint64_t *size)
{
    const uint64_t offset = package_bytes(game, true);
    if (offset < PKG_HEADER_BYTES || offset >= PKG_SIZE_LIMIT) return 0;
    FILE *f = fopen(metadata, "rb");
    if (!f) return 0;
    char saved_url[LIBRARY_URL + 1];
    bool ok = fgets(saved_url, sizeof saved_url, f) && fgets(etag, 128, f);
    fclose(f);
    if (!ok) return 0;
    saved_url[strcspn(saved_url, "\n")] = 0;
    etag[strcspn(etag, "\n")] = 0;
    if (strcmp(saved_url, game->url) || !strong_etag(etag)) return 0;
    f = fopen(partial, "rb");
    if (!f) return 0;
    unsigned char header[PKG_HEADER_BYTES];
    size_t count = fread(header, 1, sizeof header, f);
    fclose(f);
    *size = pkg_payload_length(header, count);
    return offset < *size && (!game->expected_size || game->expected_size == *size) &&
        pkg_matches_title(header, count, game->title_id) ? offset : 0;
}

static void publish(Transfer value)
{
    pthread_mutex_lock(&lock);
    progress = value;
    pthread_mutex_unlock(&lock);
}

Transfer transfer_snapshot(void)
{
    pthread_mutex_lock(&lock);
    Transfer value = progress;
    pthread_mutex_unlock(&lock);
    return value;
}

static s32 verify_tls(s32 error, const sslCert certificates[], int count,
                      const char *host, httpSslId id, void *data)
{
    (void)certificates; (void)count; (void)host; (void)id; (void)data;
    return error == 0 ? 0 : -1;
}

static bool cover_art_url(const char *url)
{
    /* Arte pública de capa é validada por tamanho e decodificação. */
    static const char https_prefix[] = "https://art.gametdb.com/ps3/cover/";
    static const char http_prefix[] = "http://art.gametdb.com/ps3/cover/";
    return url && (!strncmp(url, https_prefix, sizeof https_prefix - 1) ||
                   !strncmp(url, http_prefix, sizeof http_prefix - 1));
}

static s32 allow_redirect(httpTransId id, const httpStatusLine *status,
                          const httpUri *from, const httpUri *to, void *data)
{
    (void)id; (void)status;
    const Game *game = data;
    if (!to || !to->scheme || !to->hostname) return -1;
    if (cover_request) {
        if (strcmp(to->hostname, "art.gametdb.com") ||
            (strcmp(to->scheme, "https") && strcmp(to->scheme, "http")))
            return -1;
        return from && from->hostname &&
               !strcmp(from->hostname, to->hostname) ? 0 : -1;
    }
    if (game && library_psn_http(game->url) &&
        library_psn_host(to->hostname, strlen(to->hostname)) &&
        (!strcmp(to->scheme, "http") || !strcmp(to->scheme, "https")) &&
        to->path && !strncmp(to->path, "/cdn/", 5) &&
        (!to->port || to->port == (!strcmp(to->scheme, "http") ? 80 : 443)))
        return 0;
    if (strcmp(to->scheme, "https")) return -1;
    /* GitHub's signed release asset redirect: only for a pinned PKG hash. */
    if (game && game->sha256 && strlen(game->sha256) == 64 &&
        !strncmp(game->url, "https://github.com/", 19) &&
        strstr(game->url, "/releases/download/") &&
        (!to->port || to->port == 443) &&
        (!strcmp(to->hostname, "release-assets.githubusercontent.com") ||
         !strcmp(to->hostname, "objects.githubusercontent.com")) &&
        from && from->hostname &&
        (!strcmp(from->hostname, "github.com") ||
         !strcmp(from->hostname, "release-assets.githubusercontent.com") ||
         !strcmp(from->hostname, "objects.githubusercontent.com")))
        return 0;

    if (from && from->hostname && !strcmp(from->hostname, to->hostname) &&
        from->port == to->port) return 0;
    return strcmp(to->hostname, "store.brewology.com") &&
           strcmp(to->hostname, "dl.ps3.world") ? -1 : 0;
}

static void *download(void *argument)
{
    const Game *game = argument;
    const bool library = !game;
    Transfer value = {.state = CONNECTING};
    bool net_module = false, net = false, http_module = false, http = false;
    bool ssl_module = false, ssl = false, https_module = false, https = false;
    bool have_client = false, have_transaction = false;
    void *http_pool = NULL, *ssl_pool = NULL, *certs = NULL, *uri_pool = NULL;
    httpClientId client = 0;
    httpTransId transaction = 0;
    FILE *output = NULL, *prefix = NULL;
    bool local_close_failed = false;
    int rc = 0;
    uint32_t cert_size = 0, uri_size = 0;
    int32_t status = 0;
    uint64_t available;
    char temporary[160], destination[160], metadata[160], buffer[32768];
    char etag[128] = "", response_tag[128];
    uint64_t offset = 0, original_total = 0, replay = 0, saved_partial = 0;
    if (background_request) {
        if (!bg_eligible(game) || !installation_slot_free(game) || bg_pending(game->title_id) ||
            package_bytes(game,false) || exported_bytes(game)) { value.code=20; goto done; }
    } else if (!library) {
        path(temporary, sizeof temporary, game, true);
        path(destination, sizeof destination, game, false);
        if (!installation_slot_free(game)) { value.code = 20; goto done; }
        snprintf(metadata, sizeof metadata, "%s/%s.resume", APP_DOWNLOADS, game->id);
        /* Never replace an existing completed package on a retry. */
        const uint64_t saved = file_bytes(game, destination, false);
        if (saved) {
            value.received = value.total = saved;
            value.state = VERIFYING;
            publish(value);
            if (!hash_matches(game, destination)) { value.code = 23; goto done; }
            value.state = COMPLETE;
            value.code = 0;
            goto done;
        }
        CellFsStat existing_pkg;
        if (cellFsStat(destination, &existing_pkg) == 0) {
            value.code = 25;
            goto done;
        }
        /* fopen detects an existing readable file even if metadata lookup fails. */
        FILE *existing_read = fopen(destination, "rb");
        if (existing_read) {
            fclose(existing_read);
            value.code = 25;
            goto done;
        }
        const uint64_t finished = file_bytes(game, temporary, false);
        if (finished) {
            value.received = value.total = finished;
            goto verify;
        }
        offset = resumable(game, temporary, metadata, etag, &original_total);
        saved_partial = package_bytes(game, true);
        value.received = saved_partial;
        value.total = original_total ? original_total : game->expected_size;
        if (!offset) {
            /* A pause before the first byte can leave an empty .part. It
               contains no downloaded data and must not block retry. Never
               truncate a nonempty or unverified partial. */
            CellFsStat info;
            if (cellFsStat(temporary, &info) == 0) {
                if (!S_ISREG(info.st_mode) || (uint64_t)info.st_size >= PKG_SIZE_LIMIT ||
                    (game->expected_size && (uint64_t)info.st_size >= game->expected_size)) {
                    value.code = 24;
                    goto done;
                }
                replay = saved_partial;
            } else {
                FILE *existing_partial = fopen(temporary, "rb");
                if (existing_partial) {
                    fclose(existing_partial);
                    value.code = 24;
                    goto done;
                }
            }
        }
    } else snprintf(temporary, sizeof temporary, "%s/%s", APP_DATA,
                    cover_request ? "cover.incoming.jpg" : "library.incoming");
    value.code = 1;

    if ((rc = sysModuleLoad(SYSMODULE_NET)) < 0) goto done;
    net_module = true;
    if ((rc = netInitialize()) < 0) goto done;
    net = true;
    if ((rc = sysModuleLoad(SYSMODULE_HTTP)) < 0) goto done;
    http_module = true;
    if ((rc = sysModuleLoad(SYSMODULE_HTTPS)) < 0) goto done;
    https_module = true;
    if ((rc = sysModuleLoad(SYSMODULE_SSL)) < 0) goto done;
    ssl_module = true;
    http_pool = malloc(0x10000);
    ssl_pool = malloc(0x40000);
    if (!http_pool || !ssl_pool) { value.code = 18; goto done; }
    if ((rc = httpInit(http_pool, 0x10000)) < 0) goto done;
    http = true;
    if ((rc = sslInit(ssl_pool, 0x40000)) < 0) goto done;
    ssl = true;
    if ((rc = sslCertificateLoader(SSL_LOAD_CERT_ALL, NULL, 0, &cert_size)) < 0) goto done;
    if (!cert_size || cert_size > 1024 * 1024) { value.code = 12; goto done; }
    if (!(certs = malloc(cert_size))) { value.code = 18; goto done; }
    if ((rc = sslCertificateLoader(SSL_LOAD_CERT_ALL, certs, cert_size, NULL)) < 0) goto done;
    httpsData certificate = {.ptr = certs, .size = cert_size};
    if ((rc = httpsInit(1, &certificate)) < 0) goto done;
    https = true;
    if ((rc = httpCreateClient(&client)) < 0) goto done;
    have_client = true;
    if ((rc = httpClientSetSslCallback(client, verify_tls, NULL)) < 0 ||
        (rc = httpClientSetRedirectCallback(client, allow_redirect, (void *)game)) < 0 ||
        (rc = httpClientSetAutoRedirect(client, 1)) < 0 ||
        (rc = httpClientSetConnTimeout(client, cover_request ? 2500000 : 8000000)) < 0 ||
        (rc = httpClientSetSendTimeout(client, 8000000)) < 0 ||
        (rc = httpClientSetRecvTimeout(client, cover_request ? 2500000 : 8000000)) < 0 ||
        (rc = httpClientSetUserAgent(client, "PS3-BOLADAO/0.5.7")) < 0) goto done;
    httpUri uri;
    const char *url = library ? library_url : game->url;
    if ((rc = httpUtilParseUri(&uri, url, NULL, 0, &uri_size)) < 0) goto done;
    if (!uri_size || uri_size > 4096 || !(uri_pool = malloc(uri_size))) {
        value.code = 3;
        goto done;
    }
    if ((rc = httpUtilParseUri(&uri, url, uri_pool, uri_size, NULL)) < 0 ||
        (rc = httpCreateTransaction(&transaction, client, HTTP_METHOD_GET, &uri)) < 0) goto done;
    have_transaction = true;
    char range[48];
    if (offset) {
        snprintf(range, sizeof range, "bytes=%" PRIu64 "-", offset);
        httpHeader range_header = {.name = "Range", .value = range};
        httpHeader validator = {.name = "If-Range", .value = etag};
        if ((rc = httpRequestSetHeader(transaction, &range_header)) < 0 ||
            (rc = httpRequestSetHeader(transaction, &validator)) < 0) goto done;
    }
    if (atomic_load(&stop)) goto done;
    if ((rc = httpSendRequest(transaction, NULL, 0, NULL)) < 0 ||
        (rc = httpResponseGetStatusCode(transaction, &status)) < 0) goto done;
    if (status != 200 && !(offset && status == 206)) {
        if (offset && status == 416) unlink(metadata);
        rc = status;
        value.code = status == 404 || status == 410 ? 21 : 2;
        goto done;
    }
    /* Some servers ignore Range or do not expose a strong ETag.
       A full response is safe to resume only by matching the entire local prefix. */
    if (offset && status == 200) { replay = saved_partial; offset = 0; }
    if (httpResponseGetContentLength(transaction, &value.total) < 0) value.total = 0;
    if (background_request) {
        unsigned char header[PKG_HEADER_BYTES];
        size_t used=0;
        if (!value.total || value.total>PKG_SIZE_LIMIT) { value.code=17; goto done; }
        while (used<sizeof header && !cancelled()) {
            uint32_t got=0;
            if ((rc=httpRecvResponse(transaction,(char *)header+used,sizeof header-used,&got))<0 ||
                !got || got>sizeof header-used) goto done;
            used+=got;
        }
        if (cancelled()) goto done;
        httpDestroyTransaction(transaction);
        have_transaction=false;
        value.code=bg_publish(game,header,used,value.total,cancelled);
        if (!value.code) value.state=COMPLETE;
        goto done;
    }
    if (library) {
        const uint32_t limit = cover_request ? 256 * 1024 : LIBRARY_BYTES;
        if (value.total > limit) { value.code = 5; goto done; }
        if (!(output = fopen(temporary, "wb"))) { value.code = 10; goto done; }
        value.state = DOWNLOADING;
        publish(value);
        for (;;) {
            uint32_t count = 0;
            if (atomic_load(&stop) ||
                (rc = httpRecvResponse(transaction, buffer, sizeof buffer, &count)) < 0) goto done;
            if (!count) break;
            if (count > sizeof buffer || value.received + count > limit) {
                value.code = 5;
                goto done;
            }
            if (fwrite(buffer, 1, count, output) != count) { value.code = 10; goto done; }
            value.received += count;
        }
        rc = fclose(output);
        output = NULL;
        if (rc || !value.received || (value.total && value.total != value.received)) {
            value.code = 5;
            goto done;
        }
        value.code = 0;
        value.state = COMPLETE;
        goto done;
    }
    if (status == 206) {
        char content_range[128];
        if (!response_header(transaction, "Content-Range", content_range) ||
            !pkg_content_range(content_range, offset, original_total) ||
            !response_header(transaction, "ETag", response_tag) || strcmp(response_tag, etag) ||
            (value.total && value.total != original_total - offset)) {
            unlink(metadata);
            value.code = 19;
            goto done;
        }
        value.total = original_total;
        value.received = offset;
    } else {
        offset = 0;
        value.received = saved_partial;
    }
    if ((replay && value.total && replay >= value.total) || value.total > PKG_SIZE_LIMIT ||
        (value.total && game->expected_size && value.total != game->expected_size)) {
        value.code = 17;
        goto done;
    }
    if (!storage_free(&available)) { value.code = 10; goto done; }
    // Estimate: keep room for the PKG and one equally large installed copy.
    const uint64_t needed_space = pkg_space_needed(value.total ? value.total : game->expected_size,
         (value.total || game->expected_size) ? saved_partial : 0);
    if (available < needed_space) {
        value.missing = needed_space - available;
        value.code = 4;
        goto done;
    }
    mkdir(APP_DOWNLOADS, 0700);
    unsigned char header[PKG_HEADER_BYTES];
    size_t header_size = offset ? sizeof header : 0;
    uint64_t declared_size = offset ? original_total : 0;
    if (replay) {
        prefix = fopen(temporary, "rb");
        if (!prefix || package_bytes(game,true) != replay) { value.code = 24; goto done; }
        header_size = fread(header, 1, sizeof header, prefix);
        if (header_size != (replay < sizeof header ? replay : sizeof header) || fseek(prefix,0,SEEK_SET)) {
            value.code = 24; goto done;
        }
        if (header_size == sizeof header) {
            declared_size = pkg_payload_length(header,header_size);
            if (!declared_size || replay >= declared_size ||
                !pkg_matches_title(header,header_size,game->title_id) ||
                (value.total && value.total != declared_size) ||
                (game->expected_size && game->expected_size != declared_size)) {
                value.code = 24; goto done;
            }
            value.total = declared_size;
        }
        value.rechecking_prefix = true;
        value.state = VERIFYING;
        value.code = 0;
    } else {
        if (!(output = fopen(temporary, offset ? "ab" : "wb"))) { value.code = 10; goto done; }
        value.state = DOWNLOADING;
        value.code = 8;
    }
    /* Refresh the validator only after the saved prefix is proven identical. */
    const bool response_has_etag = !offset && response_header(transaction,"ETag",response_tag) && strong_etag(response_tag);
    if (!offset && !replay) {
        unlink(metadata);
        if (response_has_etag) {
            FILE *sidecar = fopen(metadata,"wb");
            if (sidecar) {
                bool ok = fprintf(sidecar,"%s\n%s\n",game->url,response_tag)>0;
                if (fclose(sidecar) || !ok) unlink(metadata);
            }
        }
    }
    publish(value);
    time_t start = time(NULL);
    while (!atomic_load(&stop)) {
        uint32_t count = 0;
        if ((rc = httpRecvResponse(transaction, buffer, sizeof buffer, &count)) < 0) goto done;
        if (!count || atomic_load(&stop)) break;
        if (count > sizeof buffer) { value.code=5; goto done; }
        if (prefix) {
            if (!prefix_consume(prefix,&replay,buffer,&count)) { value.code=24; goto done; }
            if (replay) continue;
            fclose(prefix); prefix=NULL;
            if (package_bytes(game,true)!=saved_partial || !(output=fopen(temporary,"ab"))) {
                value.code=10; goto done;
            }
            unlink(metadata);
            if (response_has_etag) {
                FILE *sidecar=fopen(metadata,"wb");
                if (sidecar) {
                    bool ok=fprintf(sidecar,"%s\n%s\n",game->url,response_tag)>0;
                    if (fclose(sidecar) || !ok) unlink(metadata);
                }
            }
            offset = saved_partial;
            start=time(NULL);
            value.rechecking_prefix=false;
            value.state=DOWNLOADING;
            value.code=8;
            publish(value);
            if (!count) continue;
        }
        if (count > sizeof buffer || value.received + count > PKG_SIZE_LIMIT ||
            (value.total && value.received + count > value.total)) {
            value.code = 5;
            goto done;
        }
        if ((value.received & ((1024 * 1024) - 1)) < sizeof buffer) {
            if (!storage_free(&available)) { value.code = 10; goto done; }
            uint64_t needed = PKG_RESERVE + count;
            if (!value.total) needed += value.received + count;
            if (available < needed) {
                value.code = 4;
                value.missing = needed - available;
                goto done;
            }
        }
        if (header_size < sizeof header) {
            size_t needed = sizeof header - header_size;
            size_t copied = count < needed ? count : needed;
            memcpy(header + header_size, buffer, copied);
            header_size += copied;
            if (header_size == sizeof header) {
                declared_size = pkg_payload_length(header, sizeof header);
                if (!declared_size || (value.total && value.total != declared_size) ||
                    (game->expected_size && game->expected_size != declared_size) ||
                    !pkg_matches_title(header, header_size, game->title_id)) {
                    value.code = 17;
                    goto done;
                }
                if (!storage_free(&available)) { value.code = 10; goto done; }
                const uint64_t required = pkg_space_needed(declared_size, value.received);
                if (available < required) {
                    value.missing = required - available;
                    value.code = 4;
                    goto done;
                }
                value.total = declared_size;
            }
        }
        if (declared_size && value.received + count > declared_size) {
            value.code = 5;
            goto done;
        }
        if (fwrite(buffer, 1, count, output) != count) { value.code = 10; goto done; }
        value.received += count;
        time_t elapsed = time(NULL) - start;
        if (elapsed > 0) value.speed = (unsigned)((value.received - offset) / (uint64_t)elapsed);
        publish(value);
    }
    if (atomic_load(&stop)) goto done;
    if (prefix || !output || !declared_size || value.received != declared_size) {
        value.code = 5;
        goto done;
    }
    rc = fclose(output);
    output = NULL;
    if (rc) { value.code = 10; goto done; }
verify:
    value.state = VERIFYING;
    value.speed = 0;
    publish(value);
    if (!hash_matches(game, temporary)) { value.code = 23; goto done; }
    if (atomic_load(&stop)) goto done;
    if (file_bytes(game, temporary, false) != value.received) {
        value.code = 25;
        goto done;
    }
    if (rename(temporary, destination)) { value.code = 10; goto done; }
    if (file_bytes(game, destination, false) != value.received) {
        value.code = 25;
        goto done;
    }
    unlink(metadata);
    value.code = 0;
    value.state = COMPLETE;

done:
    if (prefix) fclose(prefix);
    if (output && fclose(output)) { local_close_failed = true; value.code = 10; }
    if (have_transaction) httpDestroyTransaction(transaction);
    if (have_client) httpDestroyClient(client);
    if (https) httpsEnd();
    if (ssl) sslEnd();
    if (http) httpEnd();
    if (net) netDeinitialize();
    if (ssl_module) sysModuleUnload(SYSMODULE_SSL);
    if (https_module) sysModuleUnload(SYSMODULE_HTTPS);
    if (http_module) sysModuleUnload(SYSMODULE_HTTP);
    if (net_module) sysModuleUnload(SYSMODULE_NET);
    free(uri_pool); free(certs); free(ssl_pool); free(http_pool);
    if (value.state != COMPLETE) {
        value.state = atomic_load(&stop) && !local_close_failed ? PAUSED : FAILED;
        if (!library) {
            uint64_t ready = package_bytes(game,false);
            value.received = ready ? ready : package_bytes(game,true);
        }
        if (value.state == PAUSED) { value.code = 0; rc = 0; }
    }
    value.speed = 0;
    value.rechecking_prefix = false;
    value.detail = rc;
    publish(value);
    return NULL;
}

static void *export_package(void *argument)
{
    const Game *game = argument;
    Transfer value = {.state = EXPORTING, .code = 10};
    char input[160], output[160], staging[192], buffer[32768];
    FILE *source = NULL;
    bool created = false;
    int destination = -1;
    if (!installation_slot_free(game)) { value.code = 20; goto done; }
    value.total = exported_bytes(game);
    if (value.total) {
        value.received = value.total;
        export_path(output, sizeof output, game);
        value.state = VERIFYING;
        publish(value);
        if (!hash_matches(game, output)) { value.code = 23; goto done; }
        if (atomic_load(&stop)) goto done;
        value.state = EXPORTED;
        value.code = 0;
        goto done;
    }
    value.total = package_bytes(game, false);
    if (!value.total) { value.code = 25; goto done; }
    uint64_t free_bytes;
    if (!storage_free(&free_bytes)) goto done;
    const uint64_t needed = pkg_space_needed(value.total, 0);
    if (free_bytes < needed) {
        value.missing = needed - free_bytes;
        value.code = 4;
        goto done;
    }
    path(input, sizeof input, game, false);
    export_path(output, sizeof output, game);
    struct stat existing;
    if (!stat(output, &existing) || errno != ENOENT) { value.code = 22; goto done; }
    if (!hash_matches(game, input)) { value.code = 23; goto done; }
    source = fopen(input, "rb");
    if (!source) goto done;
    mkdir(PACKAGES, 0775);
    snprintf(staging, sizeof staging, "%s/%s.export.part", APP_DOWNLOADS, game->id);
    destination = open(staging, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (destination < 0) {
        if (errno == EEXIST) value.code = 22;
        goto done;
    }
    created = true;
    while (!atomic_load(&stop) && value.received < value.total) {
        const uint64_t remaining = value.total - value.received;
        const size_t count = fread(buffer, 1, remaining > sizeof buffer ? sizeof buffer : (size_t)remaining, source);
        if (!count || write(destination, buffer, count) != (ssize_t)count) break;
        value.received += count;
        publish(value);
    }
    const int closed = close(destination);
    if (!closed && value.received == value.total && !atomic_load(&stop)) {
        if (!installation_slot_free(game)) value.code = 20;
        else if (file_bytes(game, staging, false) != value.total) value.code = 25;
        else if (!stat(output, &existing) || errno != ENOENT) value.code = 22;
        else if (!rename(staging, output)) {
            value.state = EXPORTED;
            value.code = 0;
        }
    }
done:
    if (source) fclose(source);
    if (value.state != EXPORTED) {
        if (created) unlink(staging);
        value.state = atomic_load(&stop) ? PAUSED : FAILED;
        if (value.state == PAUSED) {
            value.code = 0;
            value.received = value.total = package_bytes(game,false);
        }
    }
    publish(value);
    return NULL;
}

static bool start_worker(const Game *game, bool exporting, bool background)
{
    const Transfer previous = transfer_snapshot();
    if (previous.state == CONNECTING || previous.state == DOWNLOADING ||
        previous.state == VERIFYING || previous.state == EXPORTING) return false;
    if (joinable) {
        pthread_join(thread, NULL);
        joinable = false;
    }
    background_request=background;
    if (game) cover_request = false;
    atomic_store(&stop, false);
    publish((Transfer){.state = exporting ? EXPORTING : CONNECTING,
        .received = game && !exporting ? package_bytes(game, true) : 0,
        .total = game && !exporting ? game->expected_size : 0});
    /* O padrao do pthread neste SDK e 64 KiB; download/exportacao usam
       buffers de 32 KiB e hash de 16 KiB na pilha, alem das bibliotecas
       de rede. 512 KiB da margem real e e honrado pelo shim do librt. */
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, 512 * 1024);
    int result = pthread_create(&thread, &attributes,
                                exporting ? export_package : download, (void *)game);
    pthread_attr_destroy(&attributes);
    if (result) {
        publish((Transfer){.state = FAILED, .code = 18, .detail = result});
        return false;
    }
    joinable = true;
    return true;
}

bool transfer_start(const Game *game) { return start_worker(game, false, false); }
bool transfer_export(const Game *game) { return game && start_worker(game, true, false); }

bool transfer_background(const Game *game)
{
    return bg_eligible(game) && start_worker(game,false,true);
}

static bool transfer_resource(const char *url, bool cover)
{
    const Transfer previous = transfer_snapshot();
    if (previous.state == CONNECTING || previous.state == DOWNLOADING ||
        previous.state == VERIFYING || previous.state == EXPORTING ||
        !(cover ? cover_art_url(url) : library_https(url))) return false;
    memcpy(library_url, url, strlen(url) + 1);
    cover_request = cover;
    return transfer_start(NULL);
}

bool transfer_library(const char *url) { return transfer_resource(url, false); }
bool transfer_cover(const char *url) { return transfer_resource(url, true); }

bool transfer_pause_requested(void) { return atomic_load(&stop); }

void transfer_pause(void)
{
    atomic_store(&stop, true);
}

void transfer_shutdown(void)
{
    transfer_pause();
    if (joinable) { pthread_join(thread, NULL); joinable = false; }
}

/* Only called after the user explicitly requests the exact prepared package.
   Probe the optional local service without altering its configuration.
   The script waits for XMB: never call installPKG while the app is running. */
static bool local_request(const Game *game,const char *title)
{
    char pkg[160], script[512], filename[160], url[256], body[32769];
    bool ok = false, net_module = false, net = false, http_module = false;
    bool http = false, have_client = false, have_transaction = false;
    void *pool = NULL, *uri_pool = NULL;
    httpClientId client = 0;
    httpTransId transaction = 0;
    httpUri uri;
    uint32_t uri_size = 0, count = 0;
    int32_t status = 0;
    if (title) {
        if (!play_script(script,sizeof script,title)) return false;
    } else {
        if (!game || !installation_slot_free(game) || !exported_package(game)) return false;
        export_path(pkg, sizeof pkg, game);
        if (!installer_script(script, sizeof script, game->title_id, pkg)) return false;
    }
    transfer_shutdown(); /* previous worker is finished; no concurrent libhttp use */
    if (sysModuleLoad(SYSMODULE_NET) < 0) goto done;
    net_module = true;
    if (netInitialize() < 0) goto done;
    net = true;
    if (sysModuleLoad(SYSMODULE_HTTP) < 0) goto done;
    http_module = true;
    if (!(pool = malloc(0x10000)) || httpInit(pool, 0x10000) < 0) goto done;
    http = true;
    if (httpCreateClient(&client) < 0) goto done;
    have_client = true;
    if (httpClientSetAutoRedirect(client, 0) < 0 ||
        httpClientSetConnTimeout(client, 1000000) < 0 ||
        httpClientSetSendTimeout(client, 1000000) < 0 ||
        httpClientSetRecvTimeout(client, 1000000) < 0) goto done;
    snprintf(url, sizeof url, "http://127.0.0.1/cpursx.ps3");
    for (int phase = 0; phase < 2; ++phase) {
        uri_size = 0;
        if (httpUtilParseUri(&uri, url, NULL, 0, &uri_size) < 0 ||
            !uri_size || uri_size > 4096 || !(uri_pool = malloc(uri_size)) ||
            httpUtilParseUri(&uri, url, uri_pool, uri_size, NULL) < 0 ||
            httpCreateTransaction(&transaction, client, HTTP_METHOD_GET, &uri) < 0) goto done;
        have_transaction = true;
        if (httpSendRequest(transaction, NULL, 0, NULL) < 0) goto done;
        if (phase == 1) { ok = true; break; } /* request sent, NOT installation confirmed */
        if (httpResponseGetStatusCode(transaction, &status) < 0 || status != 200) goto done;
        size_t used=0;
        do {
            uint32_t left=(uint32_t)(sizeof body-1-used);
            if (!left || httpRecvResponse(transaction,body+used,left,&count)<0 || count>left) goto done;
            used+=count;
            body[used]=0;
            if (title ? full_player(body) : strstr(body,"webMAN")!=NULL) break;
        } while (count);
        if (title ? !full_player(body) : !strstr(body,"webMAN")) goto done;
        httpDestroyTransaction(transaction);
        have_transaction = false;
        free(uri_pool); uri_pool = NULL;
        if (title) {
            snprintf(filename,sizeof filename,APP_DATA "/launch-%s.bat",title);
        } else {
            if (!installation_slot_free(game) || !exported_package(game)) goto done;
            snprintf(filename, sizeof filename, APP_DATA "/install-%s.bat", game->title_id);
        }
        FILE *file = fopen(filename, "wb");
        if (!file) goto done;
        bool written = fputs(script, file) >= 0;
        if (fclose(file) || !written) goto done;
        snprintf(url, sizeof url, "http://127.0.0.1/play.ps3%s", filename);
    }
done:
    if (have_transaction) httpDestroyTransaction(transaction);
    if (have_client) httpDestroyClient(client);
    if (http) httpEnd();
    if (net) netDeinitialize();
    if (http_module) sysModuleUnload(SYSMODULE_HTTP);
    if (net_module) sysModuleUnload(SYSMODULE_NET);
    free(uri_pool); free(pool);
    return ok;
}

bool request_native_installer(const Game *game) { return local_request(game,NULL); }
bool request_player(const char *title) { return title && local_request(NULL,title); }
