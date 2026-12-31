#ifndef APPS_CLUB_CLUBD_PAGEWATCH_SRC_PAGEWATCH_INTERNAL_H
#define APPS_CLUB_CLUBD_PAGEWATCH_SRC_PAGEWATCH_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "lib/view/screenfile/screenfile.h"

enum {
    PAGEWATCH_SECONDS_IN_MINUTE = 60,
    PAGEWATCH_VERSION_SHIFT = 32,
    PAGEWATCH_NONE = 0xFFFFu
};

static const uint64_t PAGEWATCH_VERSION_MASK = UINT64_C(0xFFFFFFFF);

__attribute__((warn_unused_result)) int64_t pagewatch_minute_of(int64_t now_utc);
__attribute__((warn_unused_result)) int32_t pagewatch_club_day_of(int64_t now_utc);
__attribute__((warn_unused_result)) root_page_log pagewatch_log(const root_page_ports *ports);
__attribute__((warn_unused_result)) uint64_t pagewatch_next_seq(const root_page_ports *ports, uint16_t system);
__attribute__((warn_unused_result)) uint64_t pagewatch_next_version(clubd_pagewatch *watch);
void pagewatch_bump_all(clubd_pagewatch *watch);
__attribute__((warn_unused_result)) uint32_t pagewatch_kind_row(const clubd_pagewatch *watch, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool pagewatch_build_tables(clubd_pagewatch *watch, const clubd_pagewatch_world *world);
__attribute__((warn_unused_result)) bool pagewatch_refresh_non_events(clubd_pagewatch *watch, const clubd_pagewatch_world *world);
__attribute__((warn_unused_result)) bool pagewatch_address_page(const clubd_pagewatch *watch, core_str_t address,
                                                                pageaddress *parsed, uint16_t *page_index);
__attribute__((warn_unused_result)) bool pagewatch_address_has_try(core_str_t query);
__attribute__((warn_unused_result)) bool pagewatch_valid_date_param(const pageaddress *parsed);
__attribute__((warn_unused_result)) uint32_t pagewatch_path_hash(core_str_t path);
__attribute__((warn_unused_result)) bool pagewatch_page_watches_selector(const clubd_pagewatch *watch, uint16_t page_index,
                                                                       uint16_t selector);
void pagewatch_refresh_rights(clubd_pagewatch *watch, const root_page_ports *ports);

#endif
