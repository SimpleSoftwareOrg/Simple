#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/docs/catalog/docs_catalog.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 8448 };

typedef struct docs_row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} docs_row_expect;

typedef struct docs_entry_expect {
    const ev_entry *entry;
    const char *name;
    const docs_row_expect *rows;
    uint32_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_most;
} docs_entry_expect;

static _Alignas(8) unsigned char payload[ROOM];

static const docs_row_expect opened_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 0, UINT32_MAX},
    {"call", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"agreed", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"ask", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"source_digest", EV_U8, EV_PLAIN, 48, 32, false, 0, 0},
    {"document", EV_U32, EV_PLAIN, 80, 1, true, 1, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 84, 1, true, 1, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 88, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 92, 1, true, 0, UINT32_MAX},
    {"source_part", EV_U16, EV_PLAIN, 96, 1, true, 0, UINT16_MAX},
    {"source_parts", EV_U16, EV_PLAIN, 98, 1, true, 0, UINT16_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 100, 1, true, 1, 200},
    {"kind", EV_U8, EV_PLAIN, 102, 1, true, 1, 6},
    {"class", EV_U8, EV_PLAIN, 103, 1, true, 1, 2},
    {"author_kind", EV_U8, EV_PLAIN, 104, 1, true, 1, 4},
    {"title_seal", EV_U8, EV_PLAIN, 105, 1, true, 0, 0},
    {"spare", EV_U8, EV_PLAIN, 106, 6, true, 0, 0},
};

static const docs_row_expect version_set_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"agreed", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"settled", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 40, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 44, 1, true, 0, UINT32_MAX},
    {"written_us", EV_I64, EV_PLAIN, 48, 1, true, -1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 56, 32, false, 0, 0},
    {"document", EV_U32, EV_PLAIN, 88, 1, true, 1, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 92, 1, true, 1, UINT32_MAX},
    {"base", EV_U32, EV_PLAIN, 96, 1, true, 0, UINT32_MAX},
    {"bytes", EV_U32, EV_PLAIN, 100, 1, true, 1, 65536},
    {"brought_back", EV_U32, EV_PLAIN, 104, 1, true, 0, UINT32_MAX},
    {"merged", EV_U32, EV_PLAIN, 108, 1, true, 0, 0},
    {"item_number", EV_U32, EV_PLAIN, 112, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 116, 1, true, 0, UINT32_MAX},
    {"why_bytes", EV_U16, EV_TAIL_PART, 120, 1, true, 0, 296},
    {"author_kind", EV_U8, EV_PLAIN, 122, 1, true, 1, 4},
    {"why_seal", EV_U8, EV_PLAIN, 123, 1, true, 0, 255},
    {"text_seal", EV_U8, EV_PLAIN, 124, 1, true, 0, 0},
    {"moved_in", EV_U8, EV_PLAIN, 125, 1, true, 0, 1},
    {"source_author", EV_U8, EV_PLAIN, 126, 1, true, 0, 5},
    {"how", EV_U8, EV_PLAIN, 127, 1, true, 0, 5},
    {"origin", EV_U8, EV_PLAIN, 128, 1, true, 1, 4},
    {"spare", EV_U8, EV_PLAIN, 129, 7, true, 0, 0},
};

static const docs_row_expect state_set_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"settled", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 36, 1, true, 0, UINT32_MAX},
    {"document", EV_U32, EV_PLAIN, 40, 1, true, 1, UINT32_MAX},
    {"by_document", EV_U32, EV_PLAIN, 44, 1, true, 0, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 48, 1, true, 1, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 52, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 56, 1, true, 0, UINT32_MAX},
    {"reason_bytes", EV_U16, EV_TAIL_PART, 60, 1, true, 0, 296},
    {"state", EV_U8, EV_PLAIN, 62, 1, true, 1, 4},
    {"before", EV_U8, EV_PLAIN, 63, 1, true, 1, 4},
    {"cause", EV_U8, EV_PLAIN, 64, 1, true, 1, 8},
    {"author_kind", EV_U8, EV_PLAIN, 65, 1, true, 1, 4},
    {"reason_seal", EV_U8, EV_PLAIN, 66, 1, true, 0, 255},
    {"spare", EV_U8, EV_PLAIN, 67, 5, true, 0, 0},
};

static const docs_row_expect linked_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"target_item.seq", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"target_item.cluster", EV_U32, EV_PLAIN, 24, 1, true, 0, UINT32_MAX},
    {"target_item.epoch", EV_U32, EV_PLAIN, 28, 1, true, 0, UINT32_MAX},
    {"target_digest", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"document", EV_U32, EV_PLAIN, 64, 1, true, 1, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 68, 1, true, 0, UINT32_MAX},
    {"target_number", EV_U32, EV_PLAIN, 72, 1, true, 0, UINT32_MAX},
    {"target_version", EV_U32, EV_PLAIN, 76, 1, true, 0, UINT32_MAX},
    {"target_project", EV_U32, EV_PLAIN, 80, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 84, 1, true, 0, UINT32_MAX},
    {"target_bytes", EV_U16, EV_TAIL_PART, 88, 1, true, 0, 512},
    {"relation", EV_U8, EV_PLAIN, 90, 1, true, 1, 7},
    {"target_kind", EV_U8, EV_PLAIN, 91, 1, true, 1, 5},
    {"is_on", EV_U8, EV_PLAIN, 92, 1, true, 0, 1},
    {"made_by", EV_U8, EV_PLAIN, 93, 1, true, 1, 3},
    {"author_kind", EV_U8, EV_PLAIN, 94, 1, true, 1, 4},
    {"target_seal", EV_U8, EV_PLAIN, 95, 1, true, 0, 0},
    {"spare", EV_U8, EV_PLAIN, 96, 8, true, 0, 0},
};

static const docs_row_expect checked_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"seen", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"document", EV_U32, EV_PLAIN, 24, 1, true, 1, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 28, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"author_kind", EV_U8, EV_PLAIN, 36, 1, true, 1, 4},
    {"spare", EV_U8, EV_PLAIN, 37, 3, true, 0, 0},
};

static const docs_row_expect doubted_rows[] = {
    {"landed", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"document", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"folder", EV_U16, EV_PLAIN, 16, 1, true, 1, UINT16_MAX},
    {"spare", EV_U16, EV_PLAIN, 18, 1, true, 0, 0},
    {"left_out", EV_U32, EV_PLAIN, 20, 1, true, 0, UINT32_MAX},
};

static const docs_row_expect left_rows[] = {
    {"since_us", EV_I64, EV_PLAIN, 0, 1, true, -1, INT64_MAX},
    {"document", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"why", EV_U8, EV_PLAIN, 12, 1, true, 1, 4},
    {"early", EV_U8, EV_PLAIN, 13, 1, true, 0, 1},
    {"spare", EV_U16, EV_PLAIN, 14, 1, true, 0, 0},
};

static const docs_row_expect text_wanted_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"run", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 36, 1, true, 0, UINT32_MAX},
    {"written_us", EV_I64, EV_PLAIN, 40, 1, true, -1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 48, 32, false, 0, 0},
    {"source_digest", EV_U8, EV_PLAIN, 80, 32, false, 0, 0},
    {"document", EV_U32, EV_PLAIN, 112, 1, true, 0, UINT32_MAX},
    {"base", EV_U32, EV_PLAIN, 116, 1, true, 0, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 120, 1, true, 0, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 124, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 128, 1, true, 0, UINT32_MAX},
    {"source_part", EV_U16, EV_PLAIN, 132, 1, true, 0, UINT16_MAX},
    {"source_parts", EV_U16, EV_PLAIN, 134, 1, true, 0, UINT16_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 136, 1, true, 0, 200},
    {"why_bytes", EV_U16, EV_TAIL_PART, 138, 1, true, 0, 296},
    {"way", EV_U8, EV_PLAIN, 140, 1, true, 1, 2},
    {"kind", EV_U8, EV_PLAIN, 141, 1, true, 0, 6},
    {"class", EV_U8, EV_PLAIN, 142, 1, true, 0, 2},
    {"state", EV_U8, EV_PLAIN, 143, 1, true, 0, 2},
    {"author_kind", EV_U8, EV_PLAIN, 144, 1, true, 1, 4},
    {"why_seal", EV_U8, EV_PLAIN, 145, 1, true, 0, 255},
    {"title_seal", EV_U8, EV_PLAIN, 146, 1, true, 0, 0},
    {"moved_in", EV_U8, EV_PLAIN, 147, 1, true, 0, 1},
    {"source_author", EV_U8, EV_PLAIN, 148, 1, true, 0, 5},
    {"origin", EV_U8, EV_PLAIN, 149, 1, true, 1, 4},
    {"spare", EV_U8, EV_PLAIN, 150, 2, true, 0, 0},
};

static const docs_row_expect text_taken_rows[] = {
    {"wanted", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 8, 32, false, 0, 0},
    {"bytes", EV_U32, EV_PLAIN, 40, 1, true, 0, 65536},
    {"result", EV_U8, EV_PLAIN, 44, 1, true, 1, 8},
    {"spare", EV_U8, EV_PLAIN, 45, 3, true, 0, 0},
};

static const docs_row_expect paper_agreed_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 0, UINT32_MAX},
    {"settled", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"ask", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"paper", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"agreed_us", EV_I64, EV_PLAIN, 48, 1, true, -1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 56, 32, false, 0, 0},
    {"bytes", EV_U32, EV_PLAIN, 88, 1, true, 1, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 92, 1, true, 1, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 96, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 100, 1, true, 0, UINT32_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 104, 1, true, 1, 200},
    {"place", EV_U16, EV_PLAIN, 106, 1, true, 1, UINT16_MAX},
    {"papers", EV_U16, EV_PLAIN, 108, 1, true, 1, UINT16_MAX},
    {"kind", EV_U8, EV_PLAIN, 110, 1, true, 1, 3},
    {"class", EV_U8, EV_PLAIN, 111, 1, true, 1, 2},
    {"author_kind", EV_U8, EV_PLAIN, 112, 1, true, 1, 4},
    {"how", EV_U8, EV_PLAIN, 113, 1, true, 1, 5},
    {"variant", EV_U8, EV_PLAIN, 114, 1, true, 0, UINT8_MAX},
    {"title_seal", EV_U8, EV_PLAIN, 115, 1, true, 0, 0},
    {"origin", EV_U8, EV_PLAIN, 116, 1, true, 1, 4},
    {"spare", EV_U8, EV_PLAIN, 117, 3, true, 0, 0},
};

static const docs_row_expect paper_waits_rows[] = {
    {"agreed", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 16, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 20, 1, true, 0, UINT32_MAX},
    {"settled", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"ask", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"paper", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 48, 1, true, 0, INT64_MAX},
    {"agreed_us", EV_I64, EV_PLAIN, 56, 1, true, -1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
    {"bytes", EV_U32, EV_PLAIN, 96, 1, true, 1, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 100, 1, true, 1, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 104, 1, true, 0, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 108, 1, true, 0, UINT32_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 112, 1, true, 1, 200},
    {"place", EV_U16, EV_PLAIN, 114, 1, true, 1, UINT16_MAX},
    {"papers", EV_U16, EV_PLAIN, 116, 1, true, 1, UINT16_MAX},
    {"kind", EV_U8, EV_PLAIN, 118, 1, true, 1, 3},
    {"class", EV_U8, EV_PLAIN, 119, 1, true, 1, 2},
    {"author_kind", EV_U8, EV_PLAIN, 120, 1, true, 1, 4},
    {"how", EV_U8, EV_PLAIN, 121, 1, true, 1, 5},
    {"variant", EV_U8, EV_PLAIN, 122, 1, true, 0, UINT8_MAX},
    {"title_seal", EV_U8, EV_PLAIN, 123, 1, true, 0, 0},
    {"origin", EV_U8, EV_PLAIN, 124, 1, true, 1, 4},
    {"why", EV_U8, EV_PLAIN, 125, 1, true, 1, 3},
    {"spare", EV_U8, EV_PLAIN, 126, 2, true, 0, 0},
};

static const docs_row_expect item_closed_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"closed", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"item_number", EV_U32, EV_PLAIN, 24, 1, true, 1, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 28, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"how", EV_U8, EV_PLAIN, 36, 1, true, 1, 16},
    {"spare", EV_U8, EV_PLAIN, 37, 3, true, 0, 0},
};

static const docs_row_expect folders_landed_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"landed_us", EV_I64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"landing", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 36, 1, true, 0, UINT32_MAX},
    {"commit", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 72, 1, true, 1, UINT32_MAX},
    {"item_number", EV_U32, EV_PLAIN, 76, 1, true, 0, UINT32_MAX},
    {"folders_bytes", EV_U16, EV_TAIL_PART, 80, 1, true, 1, 8192},
    {"folders", EV_U16, EV_PLAIN, 82, 1, true, 1, UINT16_MAX},
    {"id_bytes", EV_U8, EV_PLAIN, 84, 1, true, 20, 32},
    {"joined", EV_U8, EV_PLAIN, 85, 1, true, 0, 1},
    {"source", EV_U8, EV_PLAIN, 86, 1, true, 1, 2},
    {"spare", EV_U8, EV_PLAIN, 87, 1, true, 0, 0},
};

static const docs_row_expect refused_rows[] = {
    {"about", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"document", EV_U32, EV_PLAIN, 8, 1, true, 0, UINT32_MAX},
    {"newest", EV_U32, EV_PLAIN, 12, 1, true, 0, UINT32_MAX},
    {"other", EV_U32, EV_PLAIN, 16, 1, true, 0, UINT32_MAX},
    {"line", EV_U32, EV_PLAIN, 20, 1, true, 0, UINT32_MAX},
    {"reason", EV_U8, EV_PLAIN, 24, 1, true, 1, 21},
    {"form_reason", EV_U8, EV_PLAIN, 25, 1, true, 0, 63},
    {"what", EV_U8, EV_PLAIN, 26, 1, true, 1, 8},
    {"held", EV_U8, EV_PLAIN, 27, 1, true, 0, 1},
    {"version", EV_U32, EV_PLAIN, 28, 1, true, 0, UINT32_MAX},
    {"spare", EV_U8, EV_PLAIN, 32, 8, true, 0, 0},
};

static const docs_row_expect version_wanted_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"digest", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"document", EV_U32, EV_PLAIN, 48, 1, true, 1, UINT32_MAX},
    {"version", EV_U32, EV_PLAIN, 52, 1, true, 1, UINT32_MAX},
    {"offset", EV_U32, EV_PLAIN, 56, 1, true, 0, 65535},
    {"bytes", EV_U32, EV_PLAIN, 60, 1, true, 0, 65536},
    {"run", EV_U64, EV_PLAIN, 64, 1, true, 0, INT64_MAX},
};

static const docs_row_expect changed_rows[] = {
    {"call", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"document", EV_U32, EV_PLAIN, 16, 1, true, 1, UINT32_MAX},
    {"project", EV_U32, EV_PLAIN, 20, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 24, 1, true, 0, UINT32_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 28, 1, true, 0, 200},
    {"kind", EV_U8, EV_PLAIN, 30, 1, true, 1, 6},
    {"class", EV_U8, EV_PLAIN, 31, 1, true, 1, 2},
    {"author_kind", EV_U8, EV_PLAIN, 32, 1, true, 1, 4},
    {"said", EV_U8, EV_PLAIN, 33, 1, true, 1, 15},
    {"title_seal", EV_U8, EV_PLAIN, 34, 1, true, 0, 0},
    {"spare", EV_U8, EV_PLAIN, 35, 5, true, 0, 0},
};

static const docs_entry_expect expected[] = {
    {&docs_opened_entry, "docs.opened", opened_rows, 20, 112, EV_TAIL_TEXT, 240},
    {&docs_version_set_entry, "docs.version_set", version_set_rows, 26, 136, EV_TAIL_TEXT, 552},
    {&docs_state_set_entry, "docs.state_set", state_set_rows, 18, 72, EV_TAIL_TEXT, 552},
    {&docs_linked_entry, "docs.linked", linked_rows, 20, 104, EV_TAIL_TEXT, 552},
    {&docs_checked_entry, "docs.checked", checked_rows, 8, 40, EV_TAIL_NONE, 0},
    {&docs_doubted_entry, "docs.doubted", doubted_rows, 6, 24, EV_TAIL_NONE, 0},
    {&docs_left_entry, "docs.left", left_rows, 5, 16, EV_TAIL_NONE, 0},
    {&docs_text_wanted_entry, "docs.text_wanted", text_wanted_rows, 29, 152, EV_TAIL_TEXT, 792},
    {&docs_text_taken_entry, "docs.text_taken", text_taken_rows, 5, 48, EV_TAIL_NONE, 0},
    {&docs_paper_agreed_entry, "docs.paper_agreed", paper_agreed_rows, 24, 120, EV_TAIL_TEXT, 240},
    {&docs_paper_waits_entry, "docs.paper_waits", paper_waits_rows, 26, 128, EV_TAIL_TEXT, 240},
    {&docs_item_closed_entry, "docs.item_closed", item_closed_rows, 9, 40, EV_TAIL_NONE, 0},
    {&docs_folders_landed_entry, "docs.folders_landed", folders_landed_rows, 15, 88, EV_TAIL_TEXT, 8192},
    {&docs_refused_entry, "docs.refused", refused_rows, 11, 40, EV_TAIL_NONE, 0},
    {&docs_version_wanted_entry, "docs.version_wanted", version_wanted_rows, 8, 72, EV_TAIL_NONE, 0},
    {&docs_changed_entry, "docs.changed", changed_rows, 12, 40, EV_TAIL_TEXT, 240},
};

enum { ENTRIES = sizeof expected / sizeof expected[0] };

static uint32_t width_of(ev_scalar scalar) {
    switch (scalar) {
    case EV_U8: return sizeof(uint8_t);
    case EV_U16: return sizeof(uint16_t);
    case EV_U32: return sizeof(uint32_t);
    default: return sizeof(uint64_t);
    }
}

static void put(const docs_row_expect *row, int64_t value) {
    memcpy(payload + row->offset, &value, width_of(row->scalar));
}

static uint32_t put_all(const docs_entry_expect *want, bool largest) {
    uint32_t bytes = want->fixed_bytes;
    memset(payload, 0, sizeof payload);
    for (uint32_t index = 0; index < want->row_count; index++) {
        const docs_row_expect *row = &want->rows[index];
        int64_t value = largest ? row->high : row->low;
        if (!row->bounded) continue;
        put(row, value);
        if (row->role == EV_TAIL_PART) bytes += (uint32_t)value;
    }
    return bytes;
}

static void t_the_rows_of_every_entry_equal_the_table(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const docs_entry_expect *want = &expected[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        for (uint32_t row = 0; row < want->row_count && row < want->entry->field_count; row++) {
            const ev_field *field = &want->entry->fields[row];
            CHECK_EQ_STR(test, field->name, want->rows[row].name);
            CHECK_EQ_I64(test, field->scalar, want->rows[row].scalar);
            CHECK_EQ_I64(test, field->role, want->rows[row].role);
            CHECK_EQ_U64(test, field->offset, want->rows[row].offset);
            CHECK_EQ_U64(test, field->count, want->rows[row].count);
            CHECK_EQ_I64(test, field->bounded, want->rows[row].bounded);
            CHECK_EQ_I64(test, field->low, want->rows[row].low);
            CHECK_EQ_I64(test, field->high, want->rows[row].high);
        }
    }
}

static void t_every_entry_is_external_and_has_its_tail(ctest_t *test) {
    CHECK_EQ_U64(test, docs_library.entry_count, ENTRIES);
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const ev_entry *entry = expected[index].entry;
        CHECK(test, docs_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, expected[index].fixed_bytes);
        CHECK_EQ_I64(test, entry->tail, expected[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, expected[index].tail_most);
    }
}

static void t_smallest_and_largest_record_of_each_entry(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        const docs_entry_expect *want = &expected[index];
        for (uint32_t large = 0; large < 2; large++) {
            uint32_t bytes = put_all(want, large == 1);
            CHECK(test, bytes <= sizeof payload);
            CHECK_EQ_I64(test, evcat_layout(want->entry, payload, bytes), EVCAT_VALID);
            CHECK_EQ_I64(test, evcat_values(want->entry, payload, bytes), EVCAT_VALID);
        }
    }
}

static void expect_beyond(ctest_t *test, const docs_entry_expect *want, const docs_row_expect *row, int64_t value) {
    uint32_t bytes = put_all(want, false);
    put(row, value);
    if (row->role == EV_TAIL_PART) bytes = bytes - (uint32_t)row->low + (uint32_t)value;
    if (bytes > want->fixed_bytes + want->tail_most) return;
    CHECK_EQ_I64(test, evcat_layout(want->entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(want->entry, payload, bytes), EVCAT_OUT_OF_RANGE);
}

static void t_one_beyond_each_edge_is_refused(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        for (uint32_t field = 0; field < expected[index].row_count; field++) {
            const docs_row_expect *row = &expected[index].rows[field];
            uint32_t bits = 8 * width_of(row->scalar);
            if (!row->bounded) continue;
            if (row->low > 0 || row->scalar == EV_I64) expect_beyond(test, &expected[index], row, row->low - 1);
            if (bits < 64 && row->high < (INT64_C(1) << bits) - 1) expect_beyond(test, &expected[index], row, row->high + 1);
        }
    }
}

static void t_no_field_is_reserved(ctest_t *test) {
    uint32_t free_fields = 0;
    for (uint32_t index = 0; index < ENTRIES; index++) {
        for (uint32_t field = 0; field < expected[index].entry->field_count; field++) {
            const ev_field *row = &expected[index].entry->fields[field];
            CHECK(test, row->role != EV_RESERVED);
            if (row->bounded && row->high == 0) free_fields++;
        }
    }
    CHECK_EQ_U64(test, free_fields, 23);
}

static void t_a_spare_field_with_a_value_is_refused(ctest_t *test) {
    for (uint32_t index = 0; index < ENTRIES; index++) {
        for (uint32_t field = 0; field < expected[index].row_count; field++) {
            const docs_row_expect *row = &expected[index].rows[field];
            if (!row->bounded || row->high != 0) continue;
            for (uint32_t place = 0; place < row->count * width_of(row->scalar); place++) {
                uint32_t bytes = put_all(&expected[index], false);
                payload[row->offset + place] = 1;
                CHECK_EQ_I64(test, evcat_values(expected[index].entry, payload, bytes), EVCAT_OUT_OF_RANGE);
            }
        }
    }
}

static void t_a_piece_of_work_has_the_key_of_nodework(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(docs_item), sizeof(nodework_key));
    CHECK_EQ_U64(test, offsetof(docs_item, seq), offsetof(nodework_key, seq));
    CHECK_EQ_U64(test, offsetof(docs_item, cluster), offsetof(nodework_key, cluster));
    CHECK_EQ_U64(test, offsetof(docs_item, epoch), offsetof(nodework_key, epoch));
}

CTEST_SUITE("docs_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_has_its_tail", t_every_entry_is_external_and_has_its_tail},
            {"smallest_and_largest_record_of_each_entry", t_smallest_and_largest_record_of_each_entry},
            {"one_beyond_each_edge_is_refused", t_one_beyond_each_edge_is_refused},
            {"no_field_is_reserved", t_no_field_is_reserved},
            {"a_spare_field_with_a_value_is_refused", t_a_spare_field_with_a_value_is_refused},
            {"a_piece_of_work_has_the_key_of_nodework", t_a_piece_of_work_has_the_key_of_nodework})
