#ifndef BOLADAO_PLAY_POLICY_H
#define BOLADAO_PLAY_POLICY_H
#include <stdbool.h>
#include <string.h>
/* PARAM.SFO categories for installed executable games, not game data,
   updates, DLC, save data or PSP packages meant for export. */
static inline bool playable_category(const char *category)
{
    return category && (!strcmp(category,"HG") || !strcmp(category,"1P") ||
        !strcmp(category,"2P") || !strcmp(category,"MN") || !strcmp(category,"PE"));
}
static inline bool play_id_valid(const char *id)
{
    return id && strlen(id)==9 && strspn(id,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==9 &&
        strcmp(id,"BOLD00001") != 0;
}
/* Commercial digital titles and classics require system-managed launch.
   Do not use raw exitspawn to try to work around this requirement. */
static inline bool play_requires_xmb(const char *id, const char *category)
{
    return !play_id_valid(id) || !category || strcmp(category,"HG") || !strncmp(id,"NP",2);
}
#endif
