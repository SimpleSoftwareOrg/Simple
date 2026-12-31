#ifndef APPS_CLUB_CLUBD_PAGE_KEYS_CLUBD_PAGE_KEYS_H
#define APPS_CLUB_CLUBD_PAGE_KEYS_CLUBD_PAGE_KEYS_H

#include <stddef.h>

#include "apps/club/face/keycard/keycard.h"
#include "lib/drv/rootsetup/rootclubpage.h"

__attribute__((warn_unused_result)) keycard_ask clubd_page_keys_of(const root_page_ports *ports, const root_page_link *links, size_t count);

#endif
