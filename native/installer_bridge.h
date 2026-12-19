#ifndef BOLADAO_INSTALLER_BRIDGE_H
#define BOLADAO_INSTALLER_BRIDGE_H
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Script fixed to a single local PKG; no arbitrary webMAN commands or URLs. */
static inline bool installer_script(char *out, size_t capacity, const char *id, const char *pkg)
{
    const char prefix[] = "/dev_hdd0/packages/";
    if (!id || strlen(id) != 9 ||
        strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 ||
        !pkg || strncmp(pkg, prefix, sizeof prefix - 1)) return false;
    const char *name = pkg + sizeof prefix - 1;
    size_t n = strlen(name);
    if (n <= 4 || n > 130 || strcmp(name + n - 4, ".pkg") ||
        strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_'()[]") != n - 4)
        return false;
    int written = snprintf(out, capacity,
        "wait xmb\nabort if not xmb\nabort if exist /dev_hdd0/game/%s\n"
        "abort if not exist %s\n/install_ps3%s\n", id, pkg, pkg);
    return written > 0 && (size_t)written < capacity;
}
/* Only an installed PS3 digital game ID. Never feed a URL, arbitrary
   path, user-provided title or a raw executable to the local bridge. */
static inline bool play_script(char *out,size_t capacity,const char *id)
{
    if (!id || strlen(id)!=9 || strncmp(id,"NP",2) ||
        strspn(id+2,"ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=2 ||
        strspn(id+4,"0123456789")!=5) return false;
    int n=snprintf(out,capacity,
        "wait xmb\nabort if not xmb\nwait 2\nabort if not xmb\n"
        "abort if not exist /dev_hdd0/game/%s/USRDIR/EBOOT.BIN\n/play.ps3?%s\n",id,id);
    return n>0 && (size_t)n<capacity;
}
static inline bool full_player(const char *body)
{
    return body && strstr(body,"webMAN ") && strstr(body,"[Full]") &&
           !strstr(body,"[Lite]") && !strstr(body,"[nonCobra]");
}
#endif
