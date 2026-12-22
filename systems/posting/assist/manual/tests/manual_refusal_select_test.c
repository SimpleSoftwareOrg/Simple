#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

typedef struct manual_refusal_select_summary_box {
    uint64_t lead;
    manual_pack_summary value;
    uint64_t tail;
} manual_refusal_select_summary_box;

typedef struct manual_refusal_select_history_box {
    uint64_t lead;
    manual_history_view value;
    uint64_t tail;
} manual_refusal_select_history_box;

typedef struct manual_refusal_select_page_box {
    uint64_t lead;
    manual_summary_page value;
    manual_pack_summary items[2];
    uint64_t tail;
} manual_refusal_select_page_box;

static manual_fx_state_box manual_refusal_select_state;
static manual_refusal_select_summary_box manual_refusal_select_summary;
static manual_refusal_select_history_box manual_refusal_select_history;
static manual_refusal_select_page_box manual_refusal_select_page;
static uint8_t manual_refusal_select_pub[ASSIST_ID_BYTES];

static bool manual_refusal_select_bytes_are(const void *bytes, size_t count, unsigned char expected) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != expected) return false;
    }
    return true;
}

static void manual_refusal_select_summary_begin(void) {
    memset(&manual_refusal_select_summary.value, 0xA5, sizeof manual_refusal_select_summary.value);
    manual_refusal_select_summary.lead = 0x1020304050607080ULL;
    manual_refusal_select_summary.tail = 0x8090A0B0C0D0E0F0ULL;
}

static void manual_refusal_select_history_begin(void) {
    memset(&manual_refusal_select_history.value, 0xA5, sizeof manual_refusal_select_history.value);
    manual_refusal_select_history.lead = 0x0112233445566778ULL;
    manual_refusal_select_history.tail = 0x8899AABBCCDDEEFFULL;
}

static void manual_refusal_select_page_begin(void) {
    memset(&manual_refusal_select_page, 0xA5, sizeof manual_refusal_select_page);
    manual_refusal_select_page.lead = 0x1234432112344321ULL;
    manual_refusal_select_page.tail = 0x4321123443211234ULL;
    manual_refusal_select_page.value.items = manual_refusal_select_page.items;
    manual_refusal_select_page.value.cap = 2;
}

static bool manual_refusal_select_summary_guard(void) {
    if (manual_refusal_select_summary.lead != 0x1020304050607080ULL) return false;
    if (manual_refusal_select_summary.tail != 0x8090A0B0C0D0E0F0ULL) return false;
    return manual_refusal_select_bytes_are(&manual_refusal_select_summary.value,
                                           sizeof manual_refusal_select_summary.value, 0xA5);
}

static bool manual_refusal_select_history_guard(void) {
    if (manual_refusal_select_history.lead != 0x0112233445566778ULL) return false;
    if (manual_refusal_select_history.tail != 0x8899AABBCCDDEEFFULL) return false;
    return manual_refusal_select_bytes_are(&manual_refusal_select_history.value,
                                           sizeof manual_refusal_select_history.value, 0xA5);
}

static bool manual_refusal_select_page_guard(void) {
    if (manual_refusal_select_page.lead != 0x1234432112344321ULL) return false;
    if (manual_refusal_select_page.tail != 0x4321123443211234ULL) return false;
    return manual_refusal_select_bytes_are(manual_refusal_select_page.items,
                                           sizeof manual_refusal_select_page.items, 0xA5);
}

static void manual_refusal_select_prepare(void) {
    manual_fx_state_begin(&manual_refusal_select_state);
    manual_fx_state_mark(&manual_refusal_select_state);
    manual_fx_fill_id(manual_refusal_select_pub, 91);
}

static void t_select_open_count_refuses_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, manual_open_count(NULL), 0);
}

static void t_select_open_list_refuses_null_page(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_select_state);
    manual_fx_state_mark(&manual_refusal_select_state);
    CHECK_EQ_U64(test, manual_open_list(&manual_refusal_select_state.value, NULL), 0);
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_open_list_refuses_null_state(ctest_t *test) {
    manual_refusal_select_page_begin();
    CHECK_EQ_U64(test, manual_open_list(NULL, &manual_refusal_select_page.value), 0);
    CHECK_EQ_U64(test, manual_refusal_select_page.value.total, 0);
    CHECK(test, manual_refusal_select_page_guard());
}

static void t_select_pack_of_refuses_null_state(ctest_t *test) {
    manual_fx_fill_id(manual_refusal_select_pub, 91);
    manual_refusal_select_summary_begin();
    CHECK(test, !manual_pack_of(NULL, manual_refusal_select_pub, &manual_refusal_select_summary.value));
    CHECK(test, manual_refusal_select_summary_guard());
}

static void t_select_pack_of_refuses_null_pub_id(ctest_t *test) {
    manual_refusal_select_prepare();
    manual_refusal_select_summary_begin();
    CHECK(test, !manual_pack_of(&manual_refusal_select_state.value, NULL,
                                &manual_refusal_select_summary.value));
    CHECK(test, manual_refusal_select_summary_guard());
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_pack_of_refuses_null_summary(ctest_t *test) {
    manual_refusal_select_prepare();
    CHECK(test, !manual_pack_of(&manual_refusal_select_state.value, manual_refusal_select_pub, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_pack_of_refuses_not_found(ctest_t *test) {
    manual_refusal_select_prepare();
    manual_refusal_select_summary_begin();
    CHECK(test, !manual_pack_of(&manual_refusal_select_state.value, manual_refusal_select_pub,
                                &manual_refusal_select_summary.value));
    CHECK(test, manual_refusal_select_summary_guard());
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_history_of_refuses_null_state(ctest_t *test) {
    manual_fx_fill_id(manual_refusal_select_pub, 91);
    manual_refusal_select_history_begin();
    CHECK(test, !manual_history_of(NULL, manual_refusal_select_pub, &manual_refusal_select_history.value));
    CHECK(test, manual_refusal_select_history_guard());
}

static void t_select_history_of_refuses_null_pub_id(ctest_t *test) {
    manual_refusal_select_prepare();
    manual_refusal_select_history_begin();
    CHECK(test, !manual_history_of(&manual_refusal_select_state.value, NULL,
                                   &manual_refusal_select_history.value));
    CHECK(test, manual_refusal_select_history_guard());
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_history_of_refuses_null_view(ctest_t *test) {
    manual_refusal_select_prepare();
    CHECK(test, !manual_history_of(&manual_refusal_select_state.value, manual_refusal_select_pub, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_select_state));
}

static void t_select_waiting_for_channel_refuses_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, manual_waiting_for_channel(NULL, 6), 0);
}

CTEST_SUITE("manual_refusal_select",
            {"select_open_count_refuses_null_state", t_select_open_count_refuses_null_state},
            {"select_open_list_refuses_null_page", t_select_open_list_refuses_null_page},
            {"select_open_list_refuses_null_state", t_select_open_list_refuses_null_state},
            {"select_pack_of_refuses_null_state", t_select_pack_of_refuses_null_state},
            {"select_pack_of_refuses_null_pub_id", t_select_pack_of_refuses_null_pub_id},
            {"select_pack_of_refuses_null_summary", t_select_pack_of_refuses_null_summary},
            {"select_pack_of_refuses_not_found", t_select_pack_of_refuses_not_found},
            {"select_history_of_refuses_null_state", t_select_history_of_refuses_null_state},
            {"select_history_of_refuses_null_pub_id", t_select_history_of_refuses_null_pub_id},
            {"select_history_of_refuses_null_view", t_select_history_of_refuses_null_view},
            {"select_waiting_for_channel_refuses_null_state",
             t_select_waiting_for_channel_refuses_null_state})
