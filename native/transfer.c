#include "transfer.h"
#include "pkg_layout.h"
#include <cell/cell_fs.h>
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

#define RESERVE (256ULL * 1024 * 1024)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static bool joinable;
static atomic_bool stop;
static Transfer progress;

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
    snprintf(out, count, "%s/%s.%s", PACKAGES, game->id, partial ? "part" : "pkg");
}

uint64_t package_bytes(const Game *game, bool partial)
{
    char file[160];
    struct stat info;
    path(file, sizeof file, game, partial);
    if (stat(file, &info) || !S_ISREG(info.st_mode) || info.st_size <= 0) return 0;
    if (partial) return (uint64_t)info.st_size;
    FILE *input = fopen(file, "rb");
    if (!input) return 0;
    unsigned char header[PKG_HEADER_BYTES];
    const size_t count = fread(header, 1, sizeof header, input);
    fclose(input);
    return pkg_payload_length(header, count) == (uint64_t)info.st_size &&
        (!game->expected_size || game->expected_size == (uint64_t)info.st_size) &&
        pkg_matches_title(header, count, game->title_id)
        ? (uint64_t)info.st_size : 0;
}

int remove_partial(const Game *game)
{
    char file[160];
    path(file, sizeof file, game, true);
    return unlink(file);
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

static s32 allow_redirect(httpTransId id, const httpStatusLine *status,
                          const httpUri *from, const httpUri *to, void *data)
{
    (void)id; (void)status; (void)from; (void)data;
    if (!to || !to->scheme || strcmp(to->scheme, "https") || !to->hostname)
        return -1;
    return strcmp(to->hostname, "store.brewology.com") &&
           strcmp(to->hostname, "dl.ps3.world") ? -1 : 0;
}

static void *download(void *argument)
{
    const Game *game = argument;
    Transfer value = {.state = CONNECTING};
    bool net_module = false, net = false, http_module = false, http = false;
    bool ssl_module = false, ssl = false, https_module = false, https = false;
    bool have_client = false, have_transaction = false;
    void *http_pool = NULL, *ssl_pool = NULL, *certs = NULL, *uri_pool = NULL;
    httpClientId client = 0;
    httpTransId transaction = 0;
    FILE *output = NULL;
    int rc = 0;
    uint32_t cert_size = 0, uri_size = 0;
    int32_t status = 0;
    uint64_t available;
    char temporary[160], destination[160], buffer[32768];
    path(temporary, sizeof temporary, game, true);
    path(destination, sizeof destination, game, false);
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
        (rc = httpClientSetRedirectCallback(client, allow_redirect, NULL)) < 0 ||
        (rc = httpClientSetAutoRedirect(client, 1)) < 0 ||
        (rc = httpClientSetConnTimeout(client, 8000000)) < 0 ||
        (rc = httpClientSetSendTimeout(client, 8000000)) < 0 ||
        (rc = httpClientSetRecvTimeout(client, 8000000)) < 0 ||
        (rc = httpClientSetUserAgent(client, "PS3-BOLADAO/0.1.1")) < 0) goto done;
    httpUri uri;
    if ((rc = httpUtilParseUri(&uri, game->url, NULL, 0, &uri_size)) < 0) goto done;
    if (!uri_size || uri_size > 4096 || !(uri_pool = malloc(uri_size))) {
        value.code = 3;
        goto done;
    }
    if ((rc = httpUtilParseUri(&uri, game->url, uri_pool, uri_size, NULL)) < 0 ||
        (rc = httpCreateTransaction(&transaction, client, HTTP_METHOD_GET, &uri)) < 0) goto done;
    have_transaction = true;
    if (atomic_load(&stop)) goto done;
    if ((rc = httpSendRequest(transaction, NULL, 0, NULL)) < 0 ||
        (rc = httpResponseGetStatusCode(transaction, &status)) < 0) goto done;
    if (status != 200) { rc = status; value.code = 2; goto done; }
    if (httpResponseGetContentLength(transaction, &value.total) < 0) value.total = 0;
    if (value.total > PKG_SIZE_LIMIT ||
        (value.total && game->expected_size && value.total != game->expected_size)) {
        value.code = 17;
        goto done;
    }
    if (!storage_free(&available)) { value.code = 10; goto done; }
    // Estimate: keep room for the PKG and one equally large installed copy.
    if (available < value.total * 2 + RESERVE) {
        value.missing = value.total * 2 + RESERVE - available;
        value.code = 4;
        goto done;
    }
    mkdir(PACKAGES, 0775);
    if (!(output = fopen(temporary, "wb"))) { value.code = 10; goto done; }
    value.state = DOWNLOADING;
    value.code = 8;
    publish(value);
    const time_t start = time(NULL);
    unsigned char header[PKG_HEADER_BYTES];
    size_t header_size = 0;
    uint64_t declared_size = 0;
    while (!atomic_load(&stop)) {
        uint32_t count = 0;
        if ((rc = httpRecvResponse(transaction, buffer, sizeof buffer, &count)) < 0) goto done;
        if (!count) break;
        if (count > sizeof buffer || value.received + count > PKG_SIZE_LIMIT ||
            (value.total && value.received + count > value.total)) {
            value.code = 5;
            goto done;
        }
        if ((value.received & ((1024 * 1024) - 1)) < sizeof buffer) {
            if (!storage_free(&available)) { value.code = 10; goto done; }
            uint64_t needed = RESERVE + count;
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
                const uint64_t required = declared_size * 2 - value.received + RESERVE;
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
        if (elapsed > 0) value.speed = (unsigned)(value.received / (uint64_t)elapsed);
        publish(value);
    }
    if (atomic_load(&stop)) goto done;
    if (!declared_size || value.received != declared_size) {
        value.code = 5;
        goto done;
    }
    rc = fclose(output);
    output = NULL;
    if (rc || rename(temporary, destination)) { value.code = 10; goto done; }
    value.code = 0;
    value.state = COMPLETE;

done:
    if (output) fclose(output);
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
    if (value.state != COMPLETE)
        value.state = atomic_load(&stop) ? PAUSED : FAILED;
    value.detail = rc;
    publish(value);
    return NULL;
}

bool transfer_start(const Game *game)
{
    const Transfer previous = transfer_snapshot();
    if (previous.state == CONNECTING || previous.state == DOWNLOADING) return false;
    if (joinable) {
        pthread_join(thread, NULL);
        joinable = false;
    }
    atomic_store(&stop, false);
    publish((Transfer){.state = CONNECTING});
    int result = pthread_create(&thread, NULL, download, (void *)game);
    if (result) {
        publish((Transfer){.state = FAILED, .code = 18, .detail = result});
        return false;
    }
    joinable = true;
    return true;
}

void transfer_pause(void)
{
    atomic_store(&stop, true);
}

void transfer_shutdown(void)
{
    transfer_pause();
    if (joinable) pthread_join(thread, NULL);
}
