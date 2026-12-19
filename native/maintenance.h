#ifndef BOLADAO_MAINTENANCE_H
#define BOLADAO_MAINTENANCE_H
#include "transfer.h"
#include "pkg_layout.h"
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <strings.h>

/* LV2 may refuse to rename over an existing file. Keep one recovery copy
   until the next successful write. A zero-length list is a valid result. */
static inline FILE *state_read(const char *path,const char *backup)
{
    FILE *in=fopen(path,"rb");
    return !in && errno==ENOENT ? fopen(backup,"rb") : in;
}
static inline bool state_replace(const char *temp,const char *path,const char *backup)
{
    struct stat st;
    if (stat(temp,&st) || !S_ISREG(st.st_mode)) return false;
    if (stat(path,&st)) return errno==ENOENT && !rename(temp,path);
    if (!S_ISREG(st.st_mode)) return false;
    if (unlink(backup) && errno!=ENOENT) return false;
    if (rename(path,backup)) return false;
    if (!rename(temp,path)) return true;
    (void)rename(backup,path);
    return false;
}

enum { CLEAN_LOCAL, CLEAN_XMB, CLEAN_GAME, CLEAN_LIMIT=256 };
typedef struct {
    char name[128],id[10];
    uint64_t bytes, modified;
    unsigned char head[PKG_HEADER_BYTES];
    bool partial;
    unsigned source;
} CleanFile;

static inline bool clean_name(unsigned source,const char *name,bool *partial)
{
    size_t n=strlen(name);
    *partial=false;
    if (n<=4 || n>=sizeof(((CleanFile*)0)->name) || name[0]=='.' || strstr(name,"..") ||
        strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ._-'()[]")!=n) return false;
    if (source==CLEAN_XMB) return !strcasecmp(name+n-4,".pkg");
    if (source!=CLEAN_LOCAL || n<18 || strncmp(name,"pkgi-",5) ||
        strspn(name+5,"abcdefghijklmnopqrstuvwxyz0123456789")!=9) return false;
    *partial=!strcmp(name+14,".part") || !strcmp(name+14,".export.part");
    return *partial || !strcmp(name+14,".pkg");
}
static inline const char *clean_root(unsigned source)
{
    return source==CLEAN_LOCAL ? APP_DOWNLOADS : PACKAGES;
}
static inline bool clean_inspect(unsigned source,const char *name,CleanFile *out)
{
    CleanFile f={.source=source};
    char path[208];
    if (!clean_name(source,name,&f.partial)) return false;
    strcpy(f.name,name);
    snprintf(path,sizeof path,"%s/%s",clean_root(source),f.name);
    if (!maintenance_stat(path,&f.bytes,&f.modified)) return false;
    if (source==CLEAN_LOCAL)
        for(int i=0;i<9;i++) f.id[i]=(char)toupper((unsigned char)name[i+5]);
    FILE *in=fopen(path,"rb");
    if (!in) return false;
    size_t got=fread(f.head,1,sizeof f.head,in);
    bool ok=!ferror(in);
    if (fclose(in) || !ok || got!=(f.bytes<sizeof f.head ? f.bytes : sizeof f.head)) return false;
    if (!f.partial) {
        if (source==CLEAN_XMB) memcpy(f.id,f.head+55,9);
        if (strlen(f.id)!=9 || strspn(f.id,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=9 ||
            !pkg_checked_size(f.head,got,f.bytes,0,f.id)) return false;
    }
    if (pkg_protected_title(f.id,name)) return false;
    *out=f;
    return true;
}
/* Never accept an arbitrary path, a directory, or a changed selection. */
static inline bool clean_remove(const CleanFile *saved,bool confirmed,bool reserved)
{
    CleanFile now;
    if (!saved || !confirmed || reserved || !clean_inspect(saved->source,saved->name,&now) ||
        saved->bytes!=now.bytes || saved->modified!=now.modified ||
        saved->partial!=now.partial || strcmp(saved->id,now.id) ||
        memcmp(saved->head,now.head,sizeof now.head)) return false;
    char path[208];
    snprintf(path,sizeof path,"%s/%s",clean_root(now.source),now.name);
    return unlink(path)==0;
}
#endif
