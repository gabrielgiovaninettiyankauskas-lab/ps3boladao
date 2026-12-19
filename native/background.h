#ifndef BOLADAO_BACKGROUND_H
#define BOLADAO_BACKGROUND_H
#include "library.h"
#include "pkg_layout.h"
#include <strings.h>

/* Secondary, opt-in route, never used to resume a local partial. */
static inline bool bg_eligible(const Game *g)
{
    if (!g || !g->title_id || strlen(g->title_id)!=9 || !g->name || !g->url ||
        strspn(g->title_id,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=9 ||
        pkg_protected_title(g->title_id,g->name) || strlen(g->url)>=LIBRARY_URL) return false;
    const char *host=g->url;
    if (!strncmp(host,"https://",8)) host+=8;
    else if (!strncmp(host,"http://",7)) host+=7;
    else return false;
    const char *path=strchr(host,'/');
    if (!path || !library_psn_host(host,(size_t)(path-host)) || strncmp(path,"/cdn/",5) ||
        strlen(path)<10 || strcasecmp(path+strlen(path)-4,".pkg") || strstr(path,"..")) return false;
    return strspn(path,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789/._-")==strlen(path);
}
bool bg_pending(const char *id);
int bg_publish(const Game *game,const unsigned char *header,size_t count,uint64_t bytes,
               bool (*cancelled)(void));
#endif
