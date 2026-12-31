#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/pageblocks/pageblocks.h"

struct clubd_plan_desk;
struct venue_calendar_calendar;
struct calendar_view_scratch;

enum {
    CLUBD_PAGE_TITLE_BYTES = 32,
    CLUBD_PAGE_WAY_ADDR_BYTES = 24,
    CLUBD_PAGE_WAY_SAYS_BYTES = 24,
    CLUBD_PAGE_WAY_SPOKEN_BYTES = 64
};

typedef struct clubd_page_night_ask {
    const struct venue_calendar_calendar *calendar;
    struct calendar_view_scratch *scratch;
    core_str_t night_text;
    int64_t now_utc;
} clubd_page_night_ask;

typedef struct clubd_page_night_fill {
    char title[BLOCKPAGE_TITLE_BYTES];
    char earlier_addr[CLUBD_PAGE_WAY_ADDR_BYTES];
    char earlier_says[CLUBD_PAGE_WAY_SAYS_BYTES];
    char earlier_spoken[CLUBD_PAGE_WAY_SPOKEN_BYTES];
    char later_addr[CLUBD_PAGE_WAY_ADDR_BYTES];
    char later_says[CLUBD_PAGE_WAY_SAYS_BYTES];
    char later_spoken[CLUBD_PAGE_WAY_SPOKEN_BYTES];
} clubd_page_night_fill;

__attribute__((warn_unused_result)) core_str_t clubd_page_money_title(core_str_t day_words, core_str_t plain, core_buf_t *title);
__attribute__((warn_unused_result)) core_str_t clubd_page_day_title(const pageaddress_row *row, int32_t day, bool narrow, core_buf_t *title);
__attribute__((warn_unused_result)) bool clubd_page_is_night(const pageaddress_row *row);
__attribute__((warn_unused_result)) core_str_t clubd_page_back(struct clubd_plan_desk *desk, const pageaddress_row *above, const pageaddress *address);
__attribute__((warn_unused_result)) bool clubd_page_leads_money(struct clubd_plan_desk *desk, const may_asking *asking, core_str_t address);
__attribute__((warn_unused_result)) bool clubd_page_costs(const struct clubd_plan_desk *desk, const root_page_ports *ports);
__attribute__((warn_unused_result)) bool clubd_page_is_month(const pageaddress_row *row);
__attribute__((warn_unused_result)) bool clubd_page_is_money_of_night(const pageaddress_row *row);
__attribute__((warn_unused_result)) bool clubd_page_month(const pageaddress *address, int32_t today, char *month);
__attribute__((warn_unused_result)) core_str_t clubd_page_month_title(const char *month, char *place, size_t capacity);
void clubd_page_night_around(const clubd_page_night_ask *asked, pageblocks_plan *plan, clubd_page_night_fill *room);

#endif
