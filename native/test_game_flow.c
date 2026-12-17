#include "game_flow.h"
#include <assert.h>
int main(void) {
    assert(game_flow(true,true,true,true) == FLOW_PLAY);
    assert(game_flow(false,true,true,false) == FLOW_INSTALL);
    assert(game_flow(false,true,false,false) == FLOW_INSTALL);
    assert(game_flow(false,false,true,false) == FLOW_DOWNLOAD);
    assert(game_flow(false,false,false,false) == FLOW_UNAVAILABLE);
    assert(game_flow(false,true,true,true) == FLOW_UNAVAILABLE);
    char name[72];
    pkg_friendly_name(name,sizeof name,"Far Cry 3");
    assert(!strcmp(name,"Far Cry 3"));
    pkg_friendly_name(name,sizeof name,"Grand Theft Auto IV");
    assert(!strcmp(name,"Grand Theft Auto IV"));
    pkg_friendly_name(name,sizeof name,"../A:B\\C");
    assert(!strcmp(name,"A B C"));
    pkg_friendly_name(name,sizeof name,"../");
    assert(!strcmp(name,"Jogo"));
    char small[4];
    pkg_friendly_name(small,sizeof small,"Long title");
    assert(!strcmp(small,"Lon"));
}
