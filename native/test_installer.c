#include "installer_bridge.h"
#include <assert.h>
int main(void)
{
    char script[512];
    assert(installer_script(script, sizeof script, "NPUB12345", "/dev_hdd0/packages/Minecraft.pkg"));
    assert(strstr(script, "abort if exist /dev_hdd0/game/NPUB12345\n"));
    assert(strstr(script, "/install_ps3/dev_hdd0/packages/Minecraft.pkg\n"));
    assert(!strstr(script, "/install.ps3"));
    assert(installer_script(script, sizeof script, "NPUB12345", "/dev_hdd0/packages/Far Cry 4 [NPUB12345].pkg"));
    assert(!installer_script(script, sizeof script, "NPUB12345", "/dev_hdd0/packages/../x.pkg"));
    assert(!installer_script(script, sizeof script, "NPUB12345", "/dev_hdd0/packages/x\n/reboot.ps3.pkg"));
    assert(!installer_script(script, sizeof script, "NPUB12345", "/dev_hdd0/packages/x?y.pkg"));
    assert(!installer_script(script, sizeof script, "NPUB/2345", "/dev_hdd0/packages/x.pkg"));
    assert(!installer_script(script, 10, "NPUB12345", "/dev_hdd0/packages/x.pkg"));
    assert(play_script(script,sizeof script,"NPUB30825"));
    assert(strstr(script,"wait xmb\nabort if not xmb") && strstr(script,"/play.ps3?NPUB30825\n"));
    assert(!play_script(script,sizeof script,"BOLD00001"));
    assert(!play_script(script,sizeof script,"NPUB1/234"));
    assert(!play_script(script,10,"NPEB12345"));
    assert(!full_player("webMAN 1.47 MOD [Lite]") && !full_player("[Full]"));
    assert(full_player("webMAN 1.47 MOD - Simple Web Server (NTFS) [Full]"));
    puts("Installer bridge: exact PKG, no deletion, path guards OK");
}
