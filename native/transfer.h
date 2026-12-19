#ifndef BOLADAO_TRANSFER_H
#define BOLADAO_TRANSFER_H
#include <stdint.h>
#include <stdbool.h>

#ifndef APP_DATA
#define APP_DATA "/dev_hdd0/game/BOLD00001/USRDIR"
#endif
#define APP_DOWNLOADS APP_DATA "/downloads"
#ifndef PACKAGES
#define PACKAGES "/dev_hdd0/packages"
#endif

typedef struct {
    const char *id, *title_id, *name, *author, *category, *description, *version;
    const char *url, *source, *notice;
    uint64_t expected_size;
    const char *region;
    const char *sha256;
} Game;

typedef enum { IDLE, CONNECTING, DOWNLOADING, VERIFYING, COMPLETE, FAILED, PAUSED, EXPORTING, EXPORTED } TransferState;
typedef struct {
    TransferState state;
    uint64_t received, total, missing;
    unsigned speed;
    int code, detail;
    bool rechecking_prefix;
} Transfer;

bool storage_free(uint64_t *bytes);
uint64_t package_bytes(const Game *game, bool partial);
bool maintenance_stat(const char *path,uint64_t *bytes,uint64_t *modified);
bool transfer_background(const Game *game);
bool transfer_start(const Game *game);
bool transfer_library(const char *url);
bool transfer_cover(const char *url);
bool transfer_export(const Game *game);
bool protected_game(const Game *game);
uint64_t exported_bytes(const Game *game);
bool exported_package(const Game *game);
bool installation_slot_free(const Game *game);
void export_path(char *out, unsigned size, const Game *game);
Transfer transfer_snapshot(void);
void transfer_pause(void);
bool transfer_pause_requested(void);
void transfer_shutdown(void);
bool request_player(const char *title);
bool request_native_installer(const Game *game);
#endif
