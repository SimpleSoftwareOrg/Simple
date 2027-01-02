#include <linux/perf_event.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum {
    PAGE_COST_ONLINE = 1000,
    PAGE_COST_LAPSED = 130,
    PAGE_COST_ROWS = 20,
    PAGE_COST_TURNS = 3,
    PAGE_COST_TEN_MOST = 20000000,
    PAGE_COST_TWENTY_MOST = 40000000
};

extern int64_t syscall(int64_t number, ...);

#if defined(__SANITIZE_ADDRESS__)
static const bool is_release = false;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
static const bool is_release = false;
#else
static const bool is_release = true;
#endif
#else
static const bool is_release = true;
#endif

static posting_view_bench page_cost_bench;
static posting_view_scratch page_cost_scratch;
static unsigned char page_cost_place[ROWS_TAIL_MAX];

static posting_view_facts page_cost_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static posting_sheets_viewer page_cost_viewer(const posting_view_facts *facts) {
    return (posting_sheets_viewer){.names = facts->drafting,
                                   .goes = {.content = facts->content,
                                            .held = {.alerts = facts->alerts, .follow = facts->follow,
                                                     .channels = facts->pubs->channels, .now_utc = facts->now_utc}}};
}

static void page_cost_number_like_a_digest(uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t number = 0u;
    uint64_t spread;
    memcpy(&number, post_id + 12, sizeof number);
    spread = ((uint64_t)number + 1u) * 0x9E3779B97F4A7C15u;
    memcpy(post_id, &spread, sizeof spread);
}

static void page_cost_online(uint32_t number) {
    posting_content_state *content = posting_view_bench_content();
    posts_entry *entry;
    publications_record *record;
    posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, -(int64_t)number * POSTING_VIEW_WAIT_KIT_DAY);
    entry = &posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u];
    record = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    memcpy(record->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    entry->revision = 3u;
    record->revision = 3u;
    content->pubs[number - 1u] = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .revision = 3u};
    content->posts[number - 1u] = (posting_content_post){.used = 1u, .channel = 1u, .state = EDITORIAL_POST_SCHEDULED_STATE,
                                                         .revision = 3u, .is_live = 1u};
    memcpy(content->pubs[number - 1u].post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(content->posts[number - 1u].post_id, entry->post_id, EDITORIAL_ID_BYTES);
}

static void page_cost_spread_pubs(ctest_t *test) {
    publications_book *book = posting_view_bench_pubs();
    posting_content_state *content = posting_view_bench_content();
    for (uint32_t slot = 0u; slot < book->count; slot++) {
        publications_record *record = &book->records[slot];
        page_cost_number_like_a_digest(record->post_id);
        page_cost_number_like_a_digest(content->pubs[slot].post_id);
        CHECK(test, publications_key(record->post_id, record->revision, record->channel, record->pub_id));
        memcpy(content->pubs[slot].pub_id, record->pub_id, EDITORIAL_ID_BYTES);
        CHECK(test, posting_pub_index_insert(book->index, record->pub_id, slot));
    }
}

static void page_cost_seed(ctest_t *test, uint32_t waiting) {
    posting_content_state *content = posting_view_bench_content();
    uint32_t number = PAGE_COST_ONLINE;
    CHECK(test, posting_view_wait_kit_open(&page_cost_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t index = 1u; index <= PAGE_COST_ONLINE; index++) page_cost_online(index);
    for (uint32_t index = 0u; index < PAGE_COST_LAPSED + waiting; index++) {
        number++;
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT,
                                   index < PAGE_COST_LAPSED ? -POSTING_VIEW_WAIT_KIT_DAY : POSTING_VIEW_WAIT_KIT_DAY);
    }
    for (uint32_t slot = 0u; slot < posting_view_bench_posts()->count; slot++) {
        page_cost_number_like_a_digest(posting_view_bench_posts()->entries[slot].post_id);
    }
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (content->posts[slot].used != 0u) page_cost_number_like_a_digest(content->posts[slot].post_id);
    }
    page_cost_spread_pubs(test);
}

static int64_t page_cost_open_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE, .size = sizeof wanted, .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .disabled = 1u, .exclude_kernel = 1u, .exclude_hv = 1u};
    return syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static uint32_t page_cost_collect(ctest_t *test) {
    const posting_view_facts facts = page_cost_facts();
    const posting_sheets_viewer viewer = page_cost_viewer(&facts);
    const posting_view_sheet_ask ask = {.facts = &facts, .scratch = &page_cost_scratch, .rows = PAGE_COST_ROWS,
                                        .list = POSTING_VIEW_LIST_WAITING};
    posting_sheets_page page = {.viewer = &viewer, .place = page_cost_place, .capacity = sizeof page_cost_place};
    CHECK(test, posting_view_collect_list(&ask, &page));
    return page.bytes;
}

static uint64_t page_cost_count(ctest_t *test, int32_t counter) {
    uint64_t least = UINT64_MAX;
    for (uint32_t turn = 0u; turn < PAGE_COST_TURNS; turn++) {
        uint64_t counted = 0u;
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_RESET, 0), 0);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_ENABLE, 0), 0);
        (void)page_cost_collect(test);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_DISABLE, 0), 0);
        CHECK_EQ_I64(test, read(counter, &counted, sizeof counted), sizeof counted);
        if (counted < least) least = counted;
    }
    return least;
}

static uint32_t page_cost_rows(ctest_t *test) {
    const uint32_t bytes = page_cost_collect(test);
    rows_place place = {0};
    rows_data data;
    char digits[ROWS_DIGITS_BYTES];
    uint32_t rows = 0u;
    CHECK(test, rows_data_open(&data, page_cost_place, bytes, &posting_sheets_list_table));
    while (rows_data_next(&data, &place)) {
        if (rows_data_text(&data, place, core_str_from_cstr("id"), digits).len != 0u) rows++;
    }
    return rows;
}

static void page_cost_check(ctest_t *test, uint32_t waiting, uint64_t most) {
    int32_t counter;
    uint64_t counted;
    page_cost_seed(test, waiting);
    CHECK_EQ_U64(test, page_cost_rows(test), waiting);
    counter = (int32_t)page_cost_open_counter();
    if (counter < 0) {
        fprintf(stderr, "no counter of instructions on this machine: the limit of %u rows was NOT checked\n", (unsigned)waiting);
        return;
    }
    counted = page_cost_count(test, counter);
    CHECK_EQ_I64(test, close(counter), 0);
    fprintf(stderr, "%u rows, %u posts online: %llu instructions, %s\n", (unsigned)waiting, (unsigned)PAGE_COST_ONLINE,
            (unsigned long long)counted, is_release ? "limit checked" : "not a release build, limit not checked");
    CHECK(test, counted > most / 10u);
    CHECK(test, !is_release || counted <= most);
}

static void ten_waiting_posts_beside_a_thousand_online(ctest_t *test) {
    page_cost_check(test, 10u, PAGE_COST_TEN_MOST);
}

static void a_full_page_beside_a_thousand_online(ctest_t *test) {
    page_cost_check(test, PAGE_COST_ROWS, PAGE_COST_TWENTY_MOST);
}

CTEST_SUITE("posting_view_page_cost",
            {"ten_waiting_posts_beside_a_thousand_online", ten_waiting_posts_beside_a_thousand_online},
            {"a_full_page_beside_a_thousand_online", a_full_page_beside_a_thousand_online})
