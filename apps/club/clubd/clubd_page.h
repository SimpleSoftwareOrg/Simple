#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_H

#include "lib/drv/rootsetup/rootsetup.h"

enum { CLUBD_CLUB_SHELL_BYTES = 1016, CLUBD_CLUB_SCRIPT_BYTES = 28454, CLUBD_CLUB_STYLE_BYTES = 2422, CLUBD_CLUB_EMOJI_BYTES = 1695,
       CLUBD_CLUB_FORM_BYTES = 2982 };

extern const root_club_page clubd_app_page;

void clubd_page_told(void *context, const root_page_facts *facts);
__attribute__((warn_unused_result)) pageserve_step clubd_page_step(void *context, core_buf_t *lines);
void clubd_page_drop(void *context);

#endif
