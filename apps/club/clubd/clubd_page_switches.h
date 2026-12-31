#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_SWITCHES_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_SWITCHES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press/clubd_press.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

struct clubd_plan_desk;

__attribute__((warn_unused_result)) bool clubd_switch_off(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap);
void clubd_switch_off_note(uint64_t bits, core_buf_t *out);
__attribute__((warn_unused_result)) bool clubd_switch_press(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap);
__attribute__((warn_unused_result)) bool clubd_switch_press_on(struct clubd_plan_desk *plan, uint64_t bits, clubd_press_family family);

#endif
