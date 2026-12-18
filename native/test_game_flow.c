#include "game_flow.h"
#include <assert.h>
int main(void) {
    assert(reported_license_failure("NPUB30825"));
    assert(reported_license_failure("NPUB30702"));
    assert(!reported_license_failure("NPUB31470"));
    assert(!reported_license_failure(NULL));
    assert(!selection_candidate(true,true,false,true,false,true));
    assert(!selection_candidate(true,false,false,true,false,false));
    assert(selection_candidate(true,true,false,true,false,false));
    assert(selection_candidate(true,false,true,false,false,false));
    assert(selection_candidate(false,false,false,true,false,false));
    assert(!selection_candidate(false,false,false,true,true,false));
    assert(game_flow(false,true,true,false) == FLOW_INSTALL);
    assert(game_flow(true,true,true,true) == FLOW_PLAY);
    assert(game_flow(false,true,true,false) == FLOW_INSTALL);
    assert(game_flow(false,true,false,false) == FLOW_INSTALL);
    assert(game_flow(false,false,true,false) == FLOW_DOWNLOAD);
    assert(game_flow(false,false,false,false) == FLOW_UNAVAILABLE);
    assert(game_flow(false,true,true,true) == FLOW_UNAVAILABLE);
    assert(catalog_visible(false,false,false,false));
    assert(catalog_visible(false,false,false,true));
    assert(!catalog_visible(true,false,false,false));
    assert(!catalog_visible(true,false,true,true));
    assert(catalog_visible(true,true,false,true));
    assert(catalog_visible(true,false,true,false));
    /* Cenário relatado: 406 candidatos + 12 fontes locais em 2166 fichas. */
    unsigned all = 0, available = 0;
    for (unsigned i=0; i<2166; ++i) {
        all += catalog_visible(false,false,i<418,false);
        available += catalog_visible(true,false,i<418,false);
    }
    assert(all == 2166 && available == 418);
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
