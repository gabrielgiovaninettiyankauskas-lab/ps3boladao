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
#endif
