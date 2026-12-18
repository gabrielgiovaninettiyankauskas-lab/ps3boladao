#include "ui_navigation.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    unsigned sel=2; bool focus=false;
    catalog_move(&sel,&focus,2141,true,3,NAV_UP); assert(focus && sel==2);
    catalog_move(&sel,&focus,2141,true,3,NAV_RIGHT); assert(focus && sel==2);
    catalog_move(&sel,&focus,2141,true,3,NAV_DOWN); assert(!focus && sel==2);
    sel=8; catalog_move(&sel,&focus,2141,true,3,NAV_UP); assert(sel==5 && !focus);
    sel=0; catalog_move(&sel,&focus,0,true,3,NAV_UP); assert(focus);
    catalog_move(&sel,&focus,0,true,3,NAV_DOWN); assert(!focus && sel==0);
    catalog_move(&sel,&focus,2141,true,1,NAV_UP); assert(focus);
    catalog_move(&sel,&focus,2141,true,1,NAV_DOWN); assert(!focus);
    catalog_move(&sel,&focus,2141,true,1,NAV_RIGHT); assert(sel==5);
    sel=2140; catalog_move(&sel,&focus,2141,true,3,NAV_DOWN); assert(sel==2140);
    puts("PKGi navigation: focus, empty catalog, results and bounds OK");
}
