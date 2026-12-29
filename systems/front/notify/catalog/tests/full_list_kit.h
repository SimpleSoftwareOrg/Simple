#ifndef SYSTEMS_FRONT_NOTIFY_CATALOG_TESTS_FULL_LIST_KIT_H
#define SYSTEMS_FRONT_NOTIFY_CATALOG_TESTS_FULL_LIST_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"

typedef struct full_list_raiser {
    bool (*open)(void);
    evtest_rc (*step)(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
    const unsigned char *(*raised)(void);
    uint32_t (*wake_s)(void);
    uint32_t (*until_s)(void);
    evtest_rc (*start)(int64_t time_us);
    evtest_kit *(*kit)(void);
    int64_t (*from_s)(void);
    const void *(*book)(void);
    uint32_t book_bytes;
    uint32_t wake_offset;
    uint32_t until_offset;
    uint16_t tick_kind;
    uint16_t rejected_kind;
    uint16_t opened_kind;
} full_list_raiser;

__attribute__((warn_unused_result)) uint32_t full_list_at_most_hourly(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_raised_once_with_room(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_other_reasons_wait_not(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_wait_survives_a_start(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_changes_only_the_wait(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_clock_set_back_ends_the_wait(const full_list_raiser *raiser);
__attribute__((warn_unused_result)) uint32_t full_list_stray_reply_starts_no_wait(const full_list_raiser *raiser);

#endif
