#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_WAYS_H

#include <stdbool.h>

#include "lib/base/core/str.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"

core_str_t clubd_page_back(const pageaddress_row *above, const pageaddress *address);
bool clubd_page_leads_money(const may_asking *asking, core_str_t address);

#endif
