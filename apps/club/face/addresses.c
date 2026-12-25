#include "apps/club/face/addresses.h"

#include <stddef.h>

const pageaddress_row club_addresses[CLUB_ADDRESSES] = {
    {.name = "tonight", .pattern = "/", .title = "Tonight", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "nights", .pattern = "/nights", .title = "Nights", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "night", .pattern = "/night/{night}", .parent = "nights", .title = "Night", .thing = "night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "shifts", .pattern = "/shifts", .title = "My shifts", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "menu", .pattern = "/menu", .title = "All pages", .takes = 1 << PAGEADDRESS_AFTER},
};
