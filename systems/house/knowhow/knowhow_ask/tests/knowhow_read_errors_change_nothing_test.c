#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

enum {
    KH_READ_ERR_ROW_COUNT = 15,
    KH_READ_ERR_TEXT_MAX = 4096,
    KH_READ_ERR_REPLY_MAX = 2048,
    KH_READ_ERR_OUTS_MAX = 4,
    KH_READ_ERR_ARGS_MAX = 256,
    KH_READ_ERR_BAD_ACCESS = 99
};

enum kh_read_err_setup {
    KH_READ_ERR_BASE = 0,
    KH_READ_ERR_READERS_FULL = 1,
    KH_READ_ERR_RECEIPTS_FULL = 2,
    KH_READ_ERR_UPDATED = 3
};

typedef struct kh_read_err_row {
    const char *label;
    uint32_t person;
    uint32_t setup;
    uint32_t article_slot;
    uint8_t caller;
    uint8_t reserved[3];
    const char *args_format;
    const char *expected;
} kh_read_err_row;

typedef struct kh_read_err_snap {
    house_roles_book roles;
    knowhow_book book;
    knowhow_text text;
    knowhow_receipts receipts;
} kh_read_err_snap;

typedef struct kh_read_err_sink {
    uint16_t kinds[KH_READ_ERR_OUTS_MAX];
    uint32_t lengths[KH_READ_ERR_OUTS_MAX];
    unsigned char bytes[KH_READ_ERR_OUTS_MAX][KH_READ_ERR_REPLY_MAX];
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
} kh_read_err_sink;

static const char kh_read_err_closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\",\"category\":3}";
static const char kh_read_err_secret[] = "{\"title\":\"Safe notes\",\"body\":\"The key.\",\"access\":\"owners\"}";
static const char kh_read_err_audit_selectors[] = "";

static const kh_read_err_row kh_read_err_rows[KH_READ_ERR_ROW_COUNT] = {
    {.label = "bad_json", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{",
     .expected = "Refused: the arguments must be one JSON object of at most 65,472 bytes.\n"},
    {.label = "non_object", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "[]",
     .expected = "Refused: the arguments must be one JSON object of at most 65,472 bytes.\n"},
    {.label = "article_missing", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{}",
     .expected = "article is required\n"},
    {.label = "article_zero", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":0}",
     .expected = "article must be an article number such as 1234567\n"},
    {.label = "article_too_large", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":4294967296}",
     .expected = "article must be an article number such as 1234567\n"},
    {.label = "article_not_found", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":4000000000}",
     .expected = "Not found: there is no know-how article 4000000000.\n"},
    {.label = "owners_only_hidden_from_staff", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .article_slot = 1,
     .caller = CALL_CALLER_PERSON, .args_format = "{\"article\":%u}",
     .expected = "Not found: there is no know-how article %u.\n"},
    {.label = "stranger_refused", .person = BENCH_STRANGER, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u}",
     .expected = "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n"},
    {.label = "removed_person_refused", .person = BENCH_GONE, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u}",
     .expected = "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n"},
    {.label = "service_reader_refused", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_READER,
     .args_format = "{\"article\":%u}",
     .expected = "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n"},
    {.label = "unknown_argument", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u,\"person\":2}",
     .expected = "unknown argument: person.\n"},
    {.label = "version_zero", .person = BENCH_STAFF, .setup = KH_READ_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u,\"version\":0}",
     .expected = "version must be a version number such as 2\n"},
    {.label = "stale_version", .person = BENCH_STAFF, .setup = KH_READ_ERR_UPDATED, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u,\"version\":1}",
     .expected = "Refused: version 1 is not the current version; read the current version and mark that; nothing was changed.\n"},
    {.label = "readers_full", .person = BENCH_STAFF, .setup = KH_READ_ERR_READERS_FULL, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u}",
     .expected = "Refused: read marks are kept for 64 people and all 64 places are taken; nothing was changed.\n"},
    {.label = "receipts_full", .person = BENCH_STAFF, .setup = KH_READ_ERR_RECEIPTS_FULL, .caller = CALL_CALLER_PERSON,
     .args_format = "{\"article\":%u}",
     .expected = "Failed: the read marks are full; nothing was changed.\n"},
};

static kh_read_err_snap kh_read_err_before;
static knowhow_receipts kh_read_err_preset;
static knowhow_book kh_read_err_bad_book;
static knowhow_ask_scratch kh_read_err_scratch;
static kh_read_err_sink kh_read_err_sink_state;
static unsigned char kh_read_err_payload[CALL_REQUEST_BYTES + KH_READ_ERR_ARGS_MAX];
static char kh_read_err_args[KH_READ_ERR_ARGS_MAX];
static char kh_read_err_want[KH_READ_ERR_TEXT_MAX];
static char kh_read_err_rendered[ROWS_TEXT_MAX + 1];
static uint32_t kh_read_err_articles[2];

static void kh_read_err_capture(kh_read_err_snap *snap) {
    snap->roles = *bench_roles();
    snap->book = *knowhow_ask_bench_book();
    snap->text = *bench_text();
    snap->receipts = *bench_receipts();
}

static void kh_read_err_check_same(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(kh_read_err_audit_selectors), 0u);
    CHECK(test, memcmp(bench_roles(), &kh_read_err_before.roles, sizeof kh_read_err_before.roles) == 0);
    CHECK(test, memcmp(knowhow_ask_bench_book(), &kh_read_err_before.book, sizeof kh_read_err_before.book) == 0);
    CHECK(test, memcmp(bench_text(), &kh_read_err_before.text, sizeof kh_read_err_before.text) == 0);
    CHECK(test, memcmp(bench_receipts(), &kh_read_err_before.receipts, sizeof kh_read_err_before.receipts) == 0);
}

static void kh_read_err_fill_readers_full(void) {
    memset(&kh_read_err_preset, 0, sizeof kh_read_err_preset);
    kh_read_err_preset.reader_count = 64u;
    for (uint32_t place = 0; place < 64u; place++) {
        kh_read_err_preset.readers[place] = 1000u + place;
    }
}

static void kh_read_err_fill_receipts_full(void) {
    memset(&kh_read_err_preset, 0, sizeof kh_read_err_preset);
    kh_read_err_preset.reader_count = 1u;
    kh_read_err_preset.readers[0] = BENCH_STAFF;
    kh_read_err_preset.count = 512u;
    for (uint32_t place = 0; place < 512u; place++) {
        kh_read_err_preset.receipts[place].article = 900000u + place;
    }
}

static bool kh_read_err_setup(uint32_t setup) {
    char update_args[KH_READ_ERR_ARGS_MAX];
    if (!knowhow_ask_bench_reset()) return false;
    kh_read_err_articles[0] = bench_create(kh_read_err_closing);
    kh_read_err_articles[1] = bench_create(kh_read_err_secret);
    if (kh_read_err_articles[0] == 0u || kh_read_err_articles[1] == 0u) return false;
    if (setup == KH_READ_ERR_READERS_FULL) {
        kh_read_err_fill_readers_full();
        return bench_preset_receipts(&kh_read_err_preset);
    }
    if (setup == KH_READ_ERR_RECEIPTS_FULL) {
        kh_read_err_fill_receipts_full();
        return bench_preset_receipts(&kh_read_err_preset);
    }
    if (setup == KH_READ_ERR_UPDATED) {
        (void)snprintf(update_args, sizeof update_args, "{\"article\":%u,\"body\":\"Count twice.\"}",
                       kh_read_err_articles[0]);
        return bench_change(KNOWHOW_TOOL_UPDATE, update_args) == 2u;
    }
    return true;
}

static void kh_read_err_format(const char *format, uint32_t article, char *dest, size_t cap) {
    char digits[16];
    const char *mark = strstr(format, "%u");
    size_t head = 0u;
    size_t num_len = 0u;
    size_t tail_len = 0u;
    if (mark == NULL) {
        (void)snprintf(dest, cap, "%s", format);
        return;
    }
    (void)snprintf(digits, sizeof digits, "%u", article);
    head = (size_t)(mark - format);
    num_len = strlen(digits);
    tail_len = strlen(mark + 2);
    if (head + num_len + tail_len >= cap) {
        dest[0] = '\0';
        return;
    }
    memcpy(dest, format, head);
    memcpy(dest + head, digits, num_len);
    memcpy(dest + head + num_len, mark + 2, tail_len + 1u);
}

static void kh_read_err_run_row(ctest_t *test, const kh_read_err_row *row) {
    uint32_t article = kh_read_err_articles[row->article_slot];
    uint32_t args_bytes = 0u;
    bool is_error = false;
    const char *reply = NULL;
    call_request call;
    CHECK(test, kh_read_err_setup(row->setup));
    kh_read_err_format(row->args_format, article, kh_read_err_args, sizeof kh_read_err_args);
    kh_read_err_format(row->expected, article, kh_read_err_want, sizeof kh_read_err_want);
    args_bytes = knowhow_ask_bench_length(kh_read_err_args);
    call = (call_request){.ticket = {.conn = BENCH_CONN, .person = row->person, .tool = KNOWHOW_TOOL_READ,
                                     .caller = row->caller},
                          .starts = BENCH_STARTS,
                          .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                          .args_bytes = args_bytes};
    kh_read_err_capture(&kh_read_err_before);
    CHECK_EQ_I64(test, knowhow_ask_bench_send(&call, kh_read_err_args, args_bytes), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1u);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0u), KNOWHOW_CALL_REPLY);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, is_error);
    CHECK_EQ_STR(test, reply, kh_read_err_want);
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    kh_read_err_check_same(test);
}

static unsigned char *kh_read_err_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    kh_read_err_sink *sink = out->host;
    uint32_t slot = sink->reserves;
    sink->reserves += 1u;
    if (slot >= KH_READ_ERR_OUTS_MAX || length > KH_READ_ERR_REPLY_MAX) return NULL;
    sink->kinds[slot] = kind;
    sink->lengths[slot] = length;
    memset(sink->bytes[slot], 0, length);
    return sink->bytes[slot];
}

static void kh_read_err_commit(ev_out *out) {
    kh_read_err_sink *sink = out->host;
    sink->commits += 1u;
}

static void *kh_read_err_get_scratch(ev_out *out, uint32_t *bytes) {
    kh_read_err_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : &kh_read_err_scratch;
}

static const char *kh_read_err_sink_reply(ctest_t *test) {
    call_reply fixed;
    core_buf_t buffer;
    CHECK_EQ_U64(test, kh_read_err_sink_state.reserves, 1u);
    CHECK_EQ_U64(test, kh_read_err_sink_state.commits, 1u);
    CHECK_EQ_U64(test, kh_read_err_sink_state.kinds[0], KNOWHOW_CALL_REPLY);
    CHECK(test, kh_read_err_sink_state.lengths[0] >= CALL_REPLY_BYTES);
    memcpy(&fixed, kh_read_err_sink_state.bytes[0], sizeof fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1u);
    CHECK(test, core_buf_init(&buffer, kh_read_err_rendered, ROWS_TEXT_MAX + 1u));
    CHECK_EQ_I64(test, rows_render(kh_read_err_sink_state.bytes[0] + CALL_REPLY_BYTES, fixed.bytes, &buffer),
                 ROWS_RENDERED);
    kh_read_err_rendered[core_buf_str(&buffer).len] = '\0';
    return kh_read_err_rendered;
}

static const ev_out_ops kh_read_err_out_ops = {.reserve = kh_read_err_reserve, .commit = kh_read_err_commit, .scratch = kh_read_err_get_scratch};

static void kh_read_err_run_direct(ev_view *view, const call_request *call, uint32_t scratch_bytes, const char *args) {
    uint32_t args_bytes = knowhow_ask_bench_length(args);
    ev_out out = {.ops = &kh_read_err_out_ops, .host = &kh_read_err_sink_state};
    ev_head head = {.kind = KNOWHOW_CALL_ASKED, .len = CALL_REQUEST_BYTES + args_bytes, .seq = 1u,
                    .time_us = bench_time_us};
    memset(&kh_read_err_sink_state, 0, sizeof kh_read_err_sink_state);
    kh_read_err_sink_state.scratch_bytes = scratch_bytes;
    memcpy(kh_read_err_payload, call, sizeof *call);
    if (args_bytes > 0u) memcpy(kh_read_err_payload + CALL_REQUEST_BYTES, args, args_bytes);
    view->tail = kh_read_err_payload + CALL_REQUEST_BYTES;
    view->tail_bytes = args_bytes;
    knowhow_ask_module.handlers[0].handle(view, &head, kh_read_err_payload, &out);
}

static void t_knowhow_read_errors_table_changes_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < KH_READ_ERR_ROW_COUNT; index++) {
        kh_read_err_run_row(test, &kh_read_err_rows[index]);
    }
}

static void t_knowhow_read_unavailable_changes_nothing(ctest_t *test) {
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_STAFF, .tool = KNOWHOW_TOOL_READ,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = BENCH_STARTS,
                         .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = 2u};
    ev_view view = {.system = BENCH_SYSTEM};
    CHECK(test, kh_read_err_setup(KH_READ_ERR_BASE));
    kh_read_err_capture(&kh_read_err_before);
    kh_read_err_run_direct(&view, &call, 0u, "{}");
    CHECK_EQ_STR(test, kh_read_err_sink_reply(test), "Failed: the know-how base is not available.\n");
    kh_read_err_check_same(test);
}

static void t_knowhow_read_bad_access_changes_nothing(ctest_t *test) {
    static const uint16_t slot_indices[4] = {0u, 1u, 2u, 3u};
    ev_view_read reads[4];
    ev_view view = {.reads = reads, .slots = slot_indices, .read_count = 4u, .slot_count = 4u, .system = BENCH_SYSTEM};
    call_request call;
    CHECK(test, kh_read_err_setup(KH_READ_ERR_BASE));
    kh_read_err_bad_book = *knowhow_ask_bench_book();
    kh_read_err_bad_book.articles[0].access = KH_READ_ERR_BAD_ACCESS;
    reads[0] = (ev_view_read){.state = bench_roles(), .bytes = sizeof(house_roles_book)};
    reads[1] = (ev_view_read){.state = &kh_read_err_bad_book, .bytes = sizeof kh_read_err_bad_book};
    reads[2] = (ev_view_read){.state = bench_text(), .bytes = sizeof(knowhow_text)};
    reads[3] = (ev_view_read){.state = bench_receipts(), .bytes = sizeof(knowhow_receipts)};
    kh_read_err_capture(&kh_read_err_before);
    (void)snprintf(kh_read_err_args, sizeof kh_read_err_args, "{\"article\":%u}", kh_read_err_articles[0]);
    call = (call_request){.ticket = {.conn = BENCH_CONN, .person = BENCH_STAFF, .tool = KNOWHOW_TOOL_READ,
                                     .caller = CALL_CALLER_PERSON},
                          .starts = BENCH_STARTS,
                          .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                          .args_bytes = knowhow_ask_bench_length(kh_read_err_args)};
    kh_read_err_run_direct(&view, &call, sizeof kh_read_err_scratch, kh_read_err_args);
    CHECK_EQ_STR(test, kh_read_err_sink_reply(test),
                 "Refused: only owners can update or restore know-how articles; nothing was changed.\n");
    kh_read_err_check_same(test);
}

static void t_knowhow_read_tail_mismatch_changes_nothing(ctest_t *test) {
    static const uint16_t slot_indices[4] = {0u, 1u, 2u, 3u};
    ev_view_read reads[4];
    ev_view view = {.reads = reads, .slots = slot_indices, .read_count = 4u, .slot_count = 4u, .system = BENCH_SYSTEM};
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_STAFF, .tool = KNOWHOW_TOOL_READ,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = BENCH_STARTS,
                         .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = 3u};
    CHECK(test, kh_read_err_setup(KH_READ_ERR_BASE));
    reads[0] = (ev_view_read){.state = bench_roles(), .bytes = sizeof(house_roles_book)};
    reads[1] = (ev_view_read){.state = knowhow_ask_bench_book(), .bytes = sizeof(knowhow_book)};
    reads[2] = (ev_view_read){.state = bench_text(), .bytes = sizeof(knowhow_text)};
    reads[3] = (ev_view_read){.state = bench_receipts(), .bytes = sizeof(knowhow_receipts)};
    kh_read_err_capture(&kh_read_err_before);
    kh_read_err_run_direct(&view, &call, sizeof kh_read_err_scratch, "{}");
    CHECK_EQ_STR(test, kh_read_err_sink_reply(test),
                 "Refused: the arguments must be one JSON object of at most 65,472 bytes.\n");
    kh_read_err_check_same(test);
}

CTEST_SUITE("knowhow_read_errors_change_nothing",
            {"table_changes_nothing", t_knowhow_read_errors_table_changes_nothing},
            {"tail_mismatch_changes_nothing", t_knowhow_read_tail_mismatch_changes_nothing},
            {"unavailable_changes_nothing", t_knowhow_read_unavailable_changes_nothing},
            {"bad_access_changes_nothing", t_knowhow_read_bad_access_changes_nothing})
