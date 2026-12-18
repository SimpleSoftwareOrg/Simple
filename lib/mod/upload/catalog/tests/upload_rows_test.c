#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    uint32_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
} entry_expect;

static const row_expect asked_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"number", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"case_id", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"email_bytes", EV_U16, EV_TAIL_PART, 32, 1, true, 1, 255},
    {"route", EV_U8, EV_PLAIN, 34, 1, true, 1, 6},
    {"kind", EV_U8, EV_PLAIN, 35, 1, true, 0, 2},
    {"scope", EV_U8, EV_PLAIN, 36, 1, true, 0, 3},
    {"part", EV_U8, EV_PLAIN, 37, 1, true, 0, 63},
    {"reserved", EV_U8, EV_RESERVED, 38, 2, false, 0, 0},
};

static const row_expect part_put_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"upload", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"bytes", EV_U32, EV_PLAIN, 20, 1, true, 0, 1048576},
    {"outcome", EV_U8, EV_PLAIN, 24, 1, true, 0, 7},
    {"part", EV_U8, EV_PLAIN, 25, 1, true, 0, 63},
    {"type", EV_U8, EV_PLAIN, 26, 1, true, 0, 7},
    {"reserved", EV_U8, EV_RESERVED, 27, 5, false, 0, 0},
};

static const row_expect finished_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"upload", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"outcome", EV_U8, EV_PLAIN, 28, 1, true, 0, 7},
    {"parts", EV_U8, EV_TAIL_COUNT, 29, 1, true, 0, 64},
    {"type", EV_U8, EV_PLAIN, 30, 1, true, 0, 7},
    {"reserved", EV_U8, EV_RESERVED, 31, 1, false, 0, 0},
    {"hash", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
};

static const row_expect answer_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"upload", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"media", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"status", EV_U16, EV_PLAIN, 32, 1, true, 200, 599},
    {"parts", EV_U8, EV_PLAIN, 34, 1, true, 0, 64},
    {"reserved", EV_U8, EV_RESERVED, 35, 5, false, 0, 0},
};

static const row_expect serve_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"media", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"type", EV_U8, EV_PLAIN, 28, 1, true, 1, 7},
    {"store", EV_U8, EV_PLAIN, 29, 1, true, 1, 2},
    {"parts", EV_U8, EV_TAIL_COUNT, 30, 1, true, 1, 64},
    {"reserved", EV_U8, EV_RESERVED, 31, 1, false, 0, 0},
};

static const row_expect sent_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"media", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"outcome", EV_U8, EV_PLAIN, 28, 1, true, 0, 2},
    {"reserved", EV_U8, EV_RESERVED, 29, 3, false, 0, 0},
};

static const row_expect revoked_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
};

static const row_expect sweep_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
};

static const row_expect article_asked_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"article", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"email_bytes", EV_U16, EV_TAIL_PART, 28, 1, true, 1, 255},
    {"kind", EV_U8, EV_PLAIN, 30, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 31, 1, false, 0, 0},
};

static const entry_expect entries[] = {
    {&upload_asked_entry, "upload.asked", asked_rows, sizeof asked_rows / sizeof asked_rows[0], 40, EV_TAIL_TEXT, 255, 0},
    {&upload_part_put_entry, "upload.part_put", part_put_rows, sizeof part_put_rows / sizeof part_put_rows[0], 32, EV_TAIL_NONE, 0, 0},
    {&upload_finished_entry, "upload.finished", finished_rows, sizeof finished_rows / sizeof finished_rows[0], 64, EV_TAIL_RECORDS, 2048, 32},
    {&upload_answer_entry, "upload.answer", answer_rows, sizeof answer_rows / sizeof answer_rows[0], 40, EV_TAIL_NONE, 0, 0},
    {&upload_serve_entry, "upload.serve", serve_rows, sizeof serve_rows / sizeof serve_rows[0], 32, EV_TAIL_RECORDS, 2048, 32},
    {&upload_sent_entry, "upload.sent", sent_rows, sizeof sent_rows / sizeof sent_rows[0], 32, EV_TAIL_NONE, 0, 0},
    {&upload_revoked_entry, "upload.revoked", revoked_rows, sizeof revoked_rows / sizeof revoked_rows[0], 16, EV_TAIL_NONE, 0, 0},
    {&upload_sweep_entry, "upload.sweep", sweep_rows, sizeof sweep_rows / sizeof sweep_rows[0], 8, EV_TAIL_NONE, 0, 0},
    {&upload_article_asked_entry, "upload.article_asked", article_asked_rows, sizeof article_asked_rows / sizeof article_asked_rows[0], 32,
     EV_TAIL_TEXT, 255, 0},
};

enum { ENTRIES = sizeof entries / sizeof entries[0] };

static void expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_every_row_is_the_documented_one(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        for (uint32_t row = 0; row < want->row_count; row++) expect_row(test, &want->entry->fields[row], &want->rows[row]);
    }
}

static void t_every_entry_crosses_a_border_and_is_consumed(ctest_t *test) {
    CHECK_EQ_U64(test, upload_library.entry_count, ENTRIES);
    CHECK_EQ_U64(test, upload_library.scope, EV_SCOPE_LIBRARY);
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK(test, upload_library.entries[index] == want->entry);
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_I64(test, want->entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, want->entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, evcat_entry_check(want->entry, NULL), EVCAT_OK);
    }
}

static void t_sizes_and_tails_are_the_documented_ones(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, want->entry->tail, want->tail);
        CHECK_EQ_U64(test, want->entry->tail_max_bytes, want->tail_max_bytes);
        CHECK_EQ_U64(test, want->entry->tail_record_bytes, want->tail_record_bytes);
        CHECK_EQ_U64(test, evcat_payload_max(want->entry), want->fixed_bytes + want->tail_max_bytes);
    }
}

static void t_codes_keep_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, UPLOAD_HASH_BYTES, 32);
    CHECK_EQ_U64(test, UPLOAD_PART_BYTES, 1048576);
    CHECK_EQ_U64(test, UPLOAD_PARTS_MAX, 64);
    CHECK_EQ_U64(test, UPLOAD_PART_LAST, 63);
    CHECK_EQ_U64(test, UPLOAD_EMAIL_MAX, 255);
    CHECK_EQ_U64(test, UPLOAD_STATUS_LOW, 200);
    CHECK_EQ_U64(test, UPLOAD_STATUS_HIGH, 599);
    CHECK_EQ_U64(test, UPLOAD_PUT_OK, 0);
    CHECK_EQ_U64(test, UPLOAD_PUT_INCOMPLETE, 1);
    CHECK_EQ_U64(test, UPLOAD_PUT_REFUSED, 2);
    CHECK_EQ_U64(test, UPLOAD_PUT_FULL, 3);
    CHECK_EQ_U64(test, UPLOAD_PUT_NO_ROOM, 4);
    CHECK_EQ_U64(test, UPLOAD_PUT_DISK, 5);
    CHECK_EQ_U64(test, UPLOAD_PUT_BUSY, 6);
    CHECK_EQ_U64(test, UPLOAD_PUT_CUT, 7);
    CHECK_EQ_U64(test, UPLOAD_TYPE_UNKNOWN, 0);
    CHECK_EQ_U64(test, UPLOAD_TYPE_JPEG, 1);
    CHECK_EQ_U64(test, UPLOAD_TYPE_PNG, 2);
}

static void t_codes_keep_their_values_2(ctest_t *test) {
    CHECK_EQ_U64(test, UPLOAD_TYPE_WEBP, 3);
    CHECK_EQ_U64(test, UPLOAD_TYPE_MP4, 4);
    CHECK_EQ_U64(test, UPLOAD_TYPE_WEBM, 5);
    CHECK_EQ_U64(test, UPLOAD_TYPE_MARKDOWN, 6);
    CHECK_EQ_U64(test, UPLOAD_TYPE_QUICKTIME, 7);
    CHECK_EQ_U64(test, UPLOAD_ASK_OPEN, 1);
    CHECK_EQ_U64(test, UPLOAD_ASK_PART, 2);
    CHECK_EQ_U64(test, UPLOAD_ASK_DONE, 3);
    CHECK_EQ_U64(test, UPLOAD_ASK_GET, 4);
    CHECK_EQ_U64(test, UPLOAD_ASK_EXPORT, 5);
    CHECK_EQ_U64(test, UPLOAD_ASK_ORIGINAL, 6);
    CHECK_EQ_U64(test, UPLOAD_KIND_NONE, 0);
    CHECK_EQ_U64(test, UPLOAD_KIND_IMAGE, 1);
    CHECK_EQ_U64(test, UPLOAD_KIND_VIDEO, 2);
    CHECK_EQ_U64(test, UPLOAD_SCOPE_NONE, 0);
    CHECK_EQ_U64(test, UPLOAD_SCOPE_STAFF, 1);
    CHECK_EQ_U64(test, UPLOAD_SCOPE_OWNERS, 2);
    CHECK_EQ_U64(test, UPLOAD_SCOPE_CASE, 3);
    CHECK_EQ_U64(test, UPLOAD_STORE_MEDIA, 1);
    CHECK_EQ_U64(test, UPLOAD_STORE_EXPORTS, 2);
}

static void t_codes_keep_their_values_3(ctest_t *test) {
    CHECK_EQ_U64(test, UPLOAD_SENT_WHOLE, 0);
    CHECK_EQ_U64(test, UPLOAD_SENT_CUT, 1);
    CHECK_EQ_U64(test, UPLOAD_SENT_MISSING, 2);
}

CTEST_SUITE("upload_rows",
            {"every_row_is_the_documented_one", t_every_row_is_the_documented_one},
            {"every_entry_crosses_a_border_and_is_consumed", t_every_entry_crosses_a_border_and_is_consumed},
            {"sizes_and_tails_are_the_documented_ones", t_sizes_and_tails_are_the_documented_ones},
            {"codes_keep_their_values", t_codes_keep_their_values},
            {"codes_keep_their_values_2", t_codes_keep_their_values_2},
            {"codes_keep_their_values_3", t_codes_keep_their_values_3})
