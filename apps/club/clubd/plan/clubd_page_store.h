#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_STORE_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/str.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/screenframe/screenframe.h"

enum { CLUBD_STORE_LINKS = 1 + KEYCARD_KEYS };

typedef struct clubd_store_room {
    char addresses[CLUBD_STORE_LINKS][SCREENFRAME_LINK_BYTES];
} clubd_store_room;

__attribute__((warn_unused_result)) size_t clubd_page_store_links(core_str_t base, const keycard_ask *ask, clubd_store_room *room, blockpage_link *links);
__attribute__((warn_unused_result)) uint64_t clubd_page_store_mark(const keycard_ask *ask);

#endif
