#ifndef APPS_CLUB_CLUBD_CLUBD_KEYS_H
#define APPS_CLUB_CLUBD_CLUBD_KEYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootkeypage.h"

enum { CLUBD_KEYS_PAGE_BYTES = 926, CLUBD_KEYS_SCRIPT_BYTES = 18560, CLUBD_KEYS_STYLE_BYTES = 3618 };

extern const root_key_page clubd_key_page;

#endif
