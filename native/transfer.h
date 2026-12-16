#ifndef BOLADAO_TRANSFER_H
#define BOLADAO_TRANSFER_H
#include <stdint.h>
#include <stdbool.h>

#define APP_DATA "/dev_hdd0/game/BOLD00001/USRDIR"
#define PACKAGES "/dev_hdd0/packages"

typedef struct {
    const char *id, *title_id, *name, *author, *category, *description, *version;
    const char *url, *source, *notice;
    uint64_t expected_size;
    const char *region;
} Game;

typedef enum { IDLE, CONNECTING, DOWNLOADING, COMPLETE, FAILED, PAUSED } TransferState;
typedef struct {
    TransferState state;
    uint64_t received, total, missing;
    unsigned speed;
    int code, detail;
} Transfer;

bool storage_free(uint64_t *bytes);
uint64_t package_bytes(const Game *game, bool partial);
int remove_partial(const Game *game);
bool transfer_start(const Game *game);
bool transfer_library(const char *url);
Transfer transfer_snapshot(void);
void transfer_pause(void);
void transfer_shutdown(void);
#endif
