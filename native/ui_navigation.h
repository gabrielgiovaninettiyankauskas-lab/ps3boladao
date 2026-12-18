#ifndef BOLADAO_UI_NAVIGATION_H
#define BOLADAO_UI_NAVIGATION_H
#include <stdbool.h>
/* Both the grid and the results list expose the top search field.
   Navigation preserves the selected item when entering/leaving the field. */
typedef enum { NAV_NONE, NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT } NavDirection;
static inline void catalog_move(unsigned *selection, bool *search_focus,
                                unsigned count, bool can_search, unsigned columns,
                                NavDirection d)
{
    if (!columns) columns = 1;
    if (*selection >= count) *selection = count ? count - 1 : 0;
    if (*search_focus) {
        if (d == NAV_DOWN) *search_focus = false;
        return;
    }
    if (d == NAV_UP && can_search && *selection < columns) {
        *search_focus = true;
        return;
    }
    if (!count) return;
    if (d == NAV_UP) *selection = *selection >= columns ? *selection - columns : 0;
    if (d == NAV_DOWN) *selection = *selection + columns < count ? *selection + columns : count - 1;
    unsigned step = columns == 1 ? 5 : 1;
    if (d == NAV_LEFT) *selection = *selection >= step ? *selection - step : 0;
    if (d == NAV_RIGHT) *selection = *selection + step < count ? *selection + step : count - 1;
}
#endif
