#ifndef APPS_CLUB_CLUBD_CLUBD_KEYS_H
#define APPS_CLUB_CLUBD_CLUBD_KEYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootkeypage.h"
#include "lib/drv/rootsetup/rootkeystore.h"

enum { CLUBD_KEYS_PAGE_BYTES = 1519, CLUBD_KEYS_SCRIPT_BYTES = 13455, CLUBD_KEYS_STYLE_BYTES = 1958, CLUBD_KEYS_SHELL_BYTES = 7808 };

extern const root_key_page clubd_key_page;
extern const root_key_store clubd_key_store;

#endif
