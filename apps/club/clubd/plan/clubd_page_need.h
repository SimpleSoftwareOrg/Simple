#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_NEED_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_NEED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootclubpage.h"

enum { CLUBD_NEED_EVERYONE = 1, CLUBD_NEED_OWNER = 2 };

__attribute__((warn_unused_result)) uint8_t clubd_page_need_of(core_str_t name);
__attribute__((warn_unused_result)) bool clubd_page_link_met(const root_page_link *link, bool owner);

#endif
