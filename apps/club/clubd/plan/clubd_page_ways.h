#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"

enum { CLUBD_PAGE_TITLE_BYTES = 32 };

core_str_t clubd_page_money_title(core_str_t day_words, core_str_t plain, core_buf_t *title);
core_str_t clubd_page_day_title(const pageaddress_row *row, int32_t day, bool narrow, core_buf_t *title);
bool clubd_page_is_night(const pageaddress_row *row);
core_str_t clubd_page_back(const pageaddress_row *above, const pageaddress *address);
bool clubd_page_leads_money(const may_asking *asking, core_str_t address);
bool clubd_page_costs(const root_memory *memory);
bool clubd_page_closes(const char *name, const pageaddress_row *row);

#endif
