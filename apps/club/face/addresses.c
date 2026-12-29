#include "apps/club/face/addresses.h"

const pageaddress_row club_addresses[CLUB_ADDRESSES] = {
    {.name = "tonight", .pattern = "/", .title = "Tonight", .thing = "", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "nights", .pattern = "/nights", .title = "Nights", .thing = "", .takes = 1 << PAGEADDRESS_AFTER,
     .says = "The month and every night"},
    {.name = "night", .pattern = "/night/{night}", .parent = "nights", .title = "Night", .thing = "night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "money_night", .pattern = "/night/{night}/money", .parent = "night", .title = "Night", .thing = "money_night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "sold_night", .pattern = "/night/{night}/sold", .parent = "night", .title = "Night", .thing = "sold_night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "shifts", .pattern = "/shifts", .title = "My shifts", .thing = "", .takes = 1 << PAGEADDRESS_AFTER,
     .says = "Your coming nights and times"},
    {.name = "bar", .pattern = "/bar", .title = "Bar", .thing = "", .takes = 1 << PAGEADDRESS_AFTER,
     .says = "The menu and its prices"},
    {.name = "group", .pattern = "/bar/group/{till}", .parent = "bar", .title = "Menu and prices", .thing = "group", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "product", .pattern = "/bar/{till}", .parent = "bar", .title = "Menu and prices", .thing = "product", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "knowhow", .pattern = "/knowhow", .title = "Know-how", .thing = "", .takes = 1 << PAGEADDRESS_AFTER,
     .says = "How we run the bar and the door"},
    {.name = "article", .pattern = "/knowhow/{line}", .parent = "knowhow", .title = "Know-how", .thing = "article", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "posts", .pattern = "/posts", .title = "Posts", .thing = "", .takes = 1 << PAGEADDRESS_AFTER,
     .says = "What waits, what goes out, what did not"},
    {.name = "post", .pattern = "/posts/{form}", .parent = "posts", .title = "Post", .thing = "post", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "menu", .pattern = "/menu", .title = "All pages", .thing = "", .takes = 1 << PAGEADDRESS_AFTER},
};
