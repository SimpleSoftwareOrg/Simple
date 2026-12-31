#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static const uint64_t s6_look_conn = 13835058055282163719u;
static posting_view_bench s6_bench;
static pageblocks s6_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char s6_arena[1048576];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char s6_bind_arena[65536];
static char s6_lines[PAGEBLOCKS_LINES_BYTES];
static char s6_text[8192];
static char s6_desc[8192];
static char s6_text_scratch[8200];
static pageblocks_bound s6_bound;
static pageblocks_block s6_block;
static may_asking s6_asking;
static may_person s6_person;
static pageblocks_rules s6_rules;
static screenblock_need s6_classes[9];
static const unsigned char *s6_tail;
static uint32_t s6_tail_bytes;
static uint8_t s6_slot_state;
static bool s6_words_cut;

static const char *const s6_class_names[9] = {
    "this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const may_area s6_areas_rows[1] = {
    {.number = 1u, .armed = 1u, .name = "posting", .says = "Posting", .no_see = "no", .no_change = "no"}};
static const may_areas s6_areas = {.rows = s6_areas_rows, .count = 1u};
static const may_need s6_need_rows[1] = {
    {.action = "posting.show", .kind = MAY_BASIC, .rule = MAY_ALL}};
static const may_need *const s6_need_parts[1] = {s6_need_rows};
static const size_t s6_need_counts[1] = {1u};
static const may_needs s6_needs = {
    .parts = s6_need_parts, .part_counts = s6_need_counts, .part_count = 1u, .areas = &s6_areas};
static const char *const s6_also_id[1] = {"id"};
static const face_look s6_face_look = {
    .read = "posting.show", .thing = &posting_columns_show_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_source s6_sources[1] = {
    {.name = "post", .look = &s6_face_look, .also = s6_also_id, .also_count = 1u}};
static const screendoc_read s6_doc_reads[1] = {
    {.name = "posting.show", .table = &posting_columns_show_table, .says = "title"}};
static const screendoc_rules s6_docs = {.reads = s6_doc_reads, .read_count = 1u};
static const pageblocks_words s6_words[1] = {
    {.name = "Post", .area = "post", .calm = "None.", .one = "post", .many = "posts"}};
static const pageaddress_row s6_addrs[1] = {
    {.name = "/", .pattern = "/", .title = "Post", .thing = "post"}};
static const char s6_document[] =
    "{\"surfaceId\":\"post\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Post\",\"icon\":\"home\","
    "\"sources\":{\"post\":{\"read\":\"posting.show\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/post/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"text\",\"can\",\"notes\"]},"
    "{\"id\":\"text\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"can\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"can_approve\"}},"
    "{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}}]}";
static const screenblock_drawn s6_drawn = {
    .name = "post", .document = s6_document, .sources = s6_sources, .number = 1u, .source_count = 1u};
static const pageblocks_part s6_part = {.drawn = &s6_drawn, .words = s6_words};

static bool s6_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    (void)ctx;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1u, .now_ms = 1u, .now_s = s6_asking.now_s, .person = s6_person};
    return true;
}

static pageblocks_found s6_plan(void *ctx, const pageaddress *address, const pageblocks_ask *ask,
                                pageblocks_plan *plan) {
    (void)ctx;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Post"),
                                  .person = core_str_from_cstr("Ash"),
                                  .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = s6_block;
    plan->block_count = 1u;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state s6_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *source,
                                pageblocks_answer *answer) {
    (void)ctx;
    (void)ask;
    (void)source;
    if (s6_tail == NULL || s6_tail_bytes > answer->capacity) return PAGEBLOCKS_FAILED;
    memcpy(answer->place, s6_tail, s6_tail_bytes);
    answer->bytes = s6_tail_bytes;
    return PAGEBLOCKS_READ;
}

static void s6_seed_event(size_t desc_len, bool is_bg) {
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    posting_view_bench_id(event->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    event->used = 1u;
    event->has_core = 1u;
    event->core.status = DRAFTING_STATUS_PUBLISHED;
    event->core.start_utc = POSTING_VIEW_SHOW_KIT_NOW + 10 * POSTING_VIEW_SHOW_KIT_DAY;
    event->has_content = 1u;
    event->name_len = 13u;
    memcpy(event->name, "Harbour Night", 13u);
    if (is_bg) {
        event->description_bg_bytes = (uint16_t)desc_len;
        memcpy(event->description_bg, s6_desc, desc_len);
    } else {
        event->description_en_bytes = (uint16_t)desc_len;
        memcpy(event->description_en, s6_desc, desc_len);
    }
}

static void s6_set_post_lang(posts_entry *entry, posting_content_post *held) {
    memcpy(entry->lang, "bg", 2u);
    memcpy(held->lang, "bg", 2u);
    memcpy(posting_view_bench_content()->places.routes[0].lang, "bg", 2u);
}

static void s6_seed_post(size_t text_len, size_t desc_len, bool is_bg) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    memset(s6_text, 'a', text_len);
    s6_text[text_len - 1u] = 'Z';
    memset(s6_desc, 'd', desc_len);
    s6_desc[desc_len - 1u] = 'Q';
    entry->text_bytes = (uint16_t)text_len;
    memcpy(posting_view_bench_posts()->texts[0], s6_text, text_len);
    held->text_bytes = (uint16_t)text_len;
    memcpy(held->text, s6_text, text_len);
    if (is_bg) s6_set_post_lang(entry, held);
    entry->state = EDITORIAL_POST_STALE_STATE;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->reason = EDITORIAL_STALE_RULE_CHANGED;
    held->state = EDITORIAL_POST_STALE_STATE;
    s6_seed_event(desc_len, is_bg);
    (void)posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash);
}

static bool s6_find_reply_tail(void) {
    for (uint32_t idx = 0u; idx < evtest_output_count(&s6_bench.kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&s6_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        s6_tail = payload + CALL_REPLY_BYTES;
        s6_tail_bytes = head.len - CALL_REPLY_BYTES;
        return true;
    }
    return false;
}

static bool s6_render_show(void) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer = {.call = {.ticket = {.conn = s6_look_conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_SHOW,
                                         .outcome = 1u};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    memcpy(answer.post_id, post_id, EDITORIAL_ID_BYTES);
    s6_tail = NULL;
    s6_tail_bytes = 0u;
    if (posting_view_bench_render(&s6_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    return s6_find_reply_tail();
}

static void s6_setup_rules(void) {
    for (uint32_t idx = 0u; idx < 9u; idx++) {
        s6_classes[idx] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    s6_person = (may_person){.person = 7u, .flags = MAY_IS_ACTIVE};
    s6_asking = (may_asking){.person = &s6_person, .now_s = POSTING_VIEW_SHOW_KIT_NOW,
                             .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    s6_rules = (pageblocks_rules){.addresses = s6_addrs, .address_count = 1u, .documents = &s6_docs,
                                  .needs = &s6_needs, .classes = s6_classes, .class_words = s6_class_names,
                                  .base_offset_s = 7200};
}

static pageblocks_turn s6_drive_steps(core_buf_t *lines) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0u; turn == PAGEBLOCKS_MORE && step < 100u; step++) {
        turn = pageblocks_step(&s6_look, lines);
        if (turn == PAGEBLOCKS_MORE) {
            s6_slot_state = s6_look.slots[0].state;
            s6_words_cut = s6_look.slots[0].words_cut;
        }
    }
    return turn;
}

static void s6_open_and_seed(ctest_t *test, size_t text_len, size_t desc_len, bool is_bg) {
    CHECK(test, posting_view_show_kit_open(&s6_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    s6_seed_post(text_len, desc_len, is_bg);
    CHECK(test, s6_render_show());
    s6_setup_rules();
}

static pageblocks_turn s6_run_case(ctest_t *test, size_t text_len, size_t desc_len, bool is_bg) {
    core_arena_t arena;
    core_buf_t lines;
    pageblocks_ask ask;
    pageblocks_asks asks;
    s6_open_and_seed(test, text_len, desc_len, is_bg);
    ask = (pageblocks_ask){.asking = &s6_asking, .address = core_str_from_cstr("/"),
                           .now_utc = POSTING_VIEW_SHOW_KIT_NOW, .wide = 900};
    static const pageblocks_asks_ops s6_ops = {.now = s6_now, .plan = s6_plan, .read = s6_read};
    asks = (pageblocks_asks){.ops = &s6_ops, .rules = &s6_rules};
    CHECK(test, core_arena_init(&arena, s6_bind_arena, sizeof s6_bind_arena));
    CHECK(test, pageblocks_bind(&s6_bound, &s6_part, &s6_docs, &arena));
    s6_block = (pageblocks_block){.bound = &s6_bound, .key = core_str_from_cstr("b1"),
                                  .title = core_str_from_cstr("Post")};
    CHECK(test, core_buf_init(&lines, s6_lines, sizeof s6_lines));
    CHECK(test, pageblocks_open(&s6_look, s6_arena, sizeof s6_arena));
    CHECK(test, pageblocks_begin(&s6_look, &ask, &asks));
    return s6_drive_steps(&lines);
}

static void s6_check_row_text_len(ctest_t *test, size_t want_len) {
    rows_data raw_data;
    rows_place raw_place = {0};
    core_str_t raw_text;
    CHECK(test, rows_data_open(&raw_data, s6_tail, s6_tail_bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&raw_data, &raw_place));
    raw_text = rows_data_text(&raw_data, raw_place, core_str_from_cstr("text"), s6_text_scratch);
    CHECK_EQ_U64(test, raw_text.len, want_len);
}

static void s6_check_kept_len(ctest_t *test, size_t want_len) {
    size_t count = 0u;
    for (uint32_t idx = 0u; idx < s6_tail_bytes; idx++) {
        if (s6_tail[idx] == 'd' || s6_tail[idx] == 'Q') {
            size_t run = 1u;
            while (idx + run < s6_tail_bytes &&
                   (s6_tail[idx + run] == 'd' || s6_tail[idx + run] == 'Q')) {
                run += 1u;
            }
            if (run > count) count = run;
            idx += (uint32_t)(run - 1u);
        }
    }
    CHECK_EQ_U64(test, count, want_len);
}

static void t_s6_long_text_and_kept_through_pageblocks(ctest_t *test) {
    pageblocks_turn turn = s6_run_case(test, 8192u, 8000u, true);
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    s6_check_row_text_len(test, 8192u);
    s6_check_kept_len(test, 8000u);
    CHECK_EQ_U64(test, s6_tail_bytes, 17430u);
    CHECK_EQ_U64(test, s6_slot_state, SCREENFRAME_FAILED);
    CHECK_EQ_U64(test, s6_words_cut, 0u);
    CHECK(test, strstr(s6_lines, "\"can_approve\":\"1\"") == NULL);
    CHECK(test, strstr(s6_lines, "Post could not be read just now. Load the page again.") != NULL);
}

static void t_s6_four_thousand_each_shown_whole(ctest_t *test) {
    pageblocks_turn turn = s6_run_case(test, 4000u, 4000u, false);
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    s6_check_row_text_len(test, 4000u);
    s6_check_kept_len(test, 4000u);
    CHECK_EQ_U64(test, s6_slot_state, SCREENFRAME_ROWS);
    CHECK_EQ_U64(test, s6_words_cut, 0u);
    CHECK(test, strstr(s6_lines, "aaaZ") != NULL);
    CHECK(test, strstr(s6_lines, "dddQ") != NULL);
}

CTEST_SUITE("posting_view_s6",
            {"long_text_and_kept_through_pageblocks", t_s6_long_text_and_kept_through_pageblocks},
            {"four_thousand_each_shown_whole", t_s6_four_thousand_each_shown_whole})
