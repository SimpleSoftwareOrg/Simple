#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"

enum { CLUBD_PAGE_TITLE_BYTES = 32 };

core_str_t clubd_page_money_title(core_str_t day_words, core_str_t plain, core_buf_t *title);
core_str_t clubd_page_back(const pageaddress_row *above, const pageaddress *address);
bool clubd_page_leads_money(const may_asking *asking, core_str_t address);

#endif
