#include "lib/mod/docs/catalog/docs_catalog.h"

static const ev_field docs_opened_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_opened, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_opened, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_opened, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_opened, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "agreed", .scalar = EV_U64, .offset = offsetof(docs_opened, agreed), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "ask", .scalar = EV_U64, .offset = offsetof(docs_opened, ask), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_opened, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "source_digest", .scalar = EV_U8, .offset = offsetof(docs_opened, source_digest), .count = DOCS_DIGEST_BYTES},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_opened, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_opened, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_opened, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_opened, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "source_part", .scalar = EV_U16, .offset = offsetof(docs_opened, source_part), .count = 1,
     .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "source_parts", .scalar = EV_U16, .offset = offsetof(docs_opened, source_parts), .count = 1,
     .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_opened, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_TITLE_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(docs_opened, kind), .count = 1, .bounded = true, .low = 1, .high = DOCS_RUNBOOK},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(docs_opened, class), .count = 1, .bounded = true, .low = 1, .high = DOCS_FOR_OWNER},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_opened, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "title_seal", .scalar = EV_U8, .offset = offsetof(docs_opened, title_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_opened, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_version_set_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_version_set, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "agreed", .scalar = EV_U64, .offset = offsetof(docs_version_set, agreed), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(docs_version_set, settled), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_version_set, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_version_set, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_version_set, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_version_set, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "written_us", .scalar = EV_I64, .offset = offsetof(docs_version_set, written_us), .count = 1,
     .bounded = true, .low = -1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_version_set, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_version_set, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_version_set, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "base", .scalar = EV_U32, .offset = offsetof(docs_version_set, base), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(docs_version_set, bytes), .count = 1, .bounded = true, .low = 1, .high = DOCS_TEXT_MOST},
    {.name = "brought_back", .scalar = EV_U32, .offset = offsetof(docs_version_set, brought_back), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "merged", .scalar = EV_U32, .offset = offsetof(docs_version_set, merged), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_version_set, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_version_set, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "why_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_version_set, why_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_WHY_MOST},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_version_set, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "why_seal", .scalar = EV_U8, .offset = offsetof(docs_version_set, why_seal), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(docs_version_set, text_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "moved_in", .scalar = EV_U8, .offset = offsetof(docs_version_set, moved_in), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "source_author", .scalar = EV_U8, .offset = offsetof(docs_version_set, source_author), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_BY_OUTSIDE},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(docs_version_set, how), .count = 1, .bounded = true, .low = 0, .high = DOCS_HOW_AGENT},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(docs_version_set, origin), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_FROM_FOREIGN},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_version_set, spare), .count = 7, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_state_set_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_state_set, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(docs_state_set, settled), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_state_set, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_state_set, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_state_set, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_state_set, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_state_set, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_document", .scalar = EV_U32, .offset = offsetof(docs_state_set, by_document), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_state_set, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_state_set, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_state_set, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_state_set, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_WHY_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(docs_state_set, state), .count = 1, .bounded = true, .low = 1, .high = DOCS_WITHDRAWN},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(docs_state_set, before), .count = 1, .bounded = true, .low = 1, .high = DOCS_WITHDRAWN},
    {.name = "cause", .scalar = EV_U8, .offset = offsetof(docs_state_set, cause), .count = 1, .bounded = true, .low = 1, .high = DOCS_CAUSE_MOVED_IN},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_state_set, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "reason_seal", .scalar = EV_U8, .offset = offsetof(docs_state_set, reason_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_state_set, spare), .count = 5, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_linked_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_linked, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_linked, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "target_item.seq", .scalar = EV_U64, .offset = offsetof(docs_linked, target_item.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "target_item.cluster", .scalar = EV_U32, .offset = offsetof(docs_linked, target_item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_item.epoch", .scalar = EV_U32, .offset = offsetof(docs_linked, target_item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_digest", .scalar = EV_U8, .offset = offsetof(docs_linked, target_digest), .count = DOCS_DIGEST_BYTES},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_linked, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_linked, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_number", .scalar = EV_U32, .offset = offsetof(docs_linked, target_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_version", .scalar = EV_U32, .offset = offsetof(docs_linked, target_version), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_project", .scalar = EV_U32, .offset = offsetof(docs_linked, target_project), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_linked, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_linked, target_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_TARGET_MOST},
    {.name = "relation", .scalar = EV_U8, .offset = offsetof(docs_linked, relation), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_WOULD_REPLACE},
    {.name = "target_kind", .scalar = EV_U8, .offset = offsetof(docs_linked, target_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_TARGET_PAGES},
    {.name = "is_on", .scalar = EV_U8, .offset = offsetof(docs_linked, is_on), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "made_by", .scalar = EV_U8, .offset = offsetof(docs_linked, made_by), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_MADE_BY_APPROVAL},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_linked, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "target_seal", .scalar = EV_U8, .offset = offsetof(docs_linked, target_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_linked, spare), .count = 8, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_checked_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_checked, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_checked, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "seen", .scalar = EV_U64, .offset = offsetof(docs_checked, seen), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_checked, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_checked, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_checked, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_checked, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_checked, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_doubted_fields[] = {
    {.name = "landed", .scalar = EV_U64, .offset = offsetof(docs_doubted, landed), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_doubted, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_doubted, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "folder", .scalar = EV_U16, .offset = offsetof(docs_doubted, folder), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(docs_doubted, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "left_out", .scalar = EV_U32, .offset = offsetof(docs_doubted, left_out), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field docs_left_fields[] = {
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(docs_left, since_us), .count = 1, .bounded = true, .low = -1, .high = INT64_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_left, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(docs_left, why), .count = 1, .bounded = true, .low = 1, .high = DOCS_LEFT_DESIGN},
    {.name = "early", .scalar = EV_U8, .offset = offsetof(docs_left, early), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(docs_left, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_text_wanted_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_text_wanted, call), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(docs_text_wanted, answer_to), .count = 1},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_text_wanted, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_text_wanted, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "written_us", .scalar = EV_I64, .offset = offsetof(docs_text_wanted, written_us), .count = 1,
     .bounded = true, .low = -1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "source_digest", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, source_digest), .count = DOCS_DIGEST_BYTES},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, document), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "base", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, base), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, project), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_text_wanted, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "source_part", .scalar = EV_U16, .offset = offsetof(docs_text_wanted, source_part), .count = 1,
     .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "source_parts", .scalar = EV_U16, .offset = offsetof(docs_text_wanted, source_parts), .count = 1,
     .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_text_wanted, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_TITLE_MOST},
    {.name = "why_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_text_wanted, why_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_WHY_MOST},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, way), .count = 1, .bounded = true, .low = 1, .high = DOCS_WAY_LAID_DOWN},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, kind), .count = 1, .bounded = true, .low = 0, .high = DOCS_RUNBOOK},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, class), .count = 1, .bounded = true, .low = 0, .high = DOCS_FOR_OWNER},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, state), .count = 1, .bounded = true, .low = 0, .high = DOCS_CURRENT},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "why_seal", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, why_seal), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "title_seal", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, title_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "moved_in", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, moved_in), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "source_author", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, source_author), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_BY_OUTSIDE},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, origin), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_FROM_FOREIGN},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_text_wanted, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_text_taken_fields[] = {
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(docs_text_taken, wanted), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_text_taken, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(docs_text_taken, bytes), .count = 1, .bounded = true, .low = 0, .high = DOCS_TEXT_MOST},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(docs_text_taken, result), .count = 1, .bounded = true, .low = 1, .high = DOCS_TAKEN_STORE},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_text_taken, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_paper_agreed_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_paper_agreed, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(docs_paper_agreed, settled), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "ask", .scalar = EV_U64, .offset = offsetof(docs_paper_agreed, ask), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "paper", .scalar = EV_U64, .offset = offsetof(docs_paper_agreed, paper), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_paper_agreed, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "agreed_us", .scalar = EV_I64, .offset = offsetof(docs_paper_agreed, agreed_us), .count = 1,
     .bounded = true, .low = -1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, bytes), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_paper_agreed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_paper_agreed, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_TITLE_MOST},
    {.name = "place", .scalar = EV_U16, .offset = offsetof(docs_paper_agreed, place), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "papers", .scalar = EV_U16, .offset = offsetof(docs_paper_agreed, papers), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, kind), .count = 1, .bounded = true, .low = 1, .high = DOCS_PAPER_PAGES},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, class), .count = 1, .bounded = true, .low = 1, .high = DOCS_FOR_OWNER},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, how), .count = 1, .bounded = true, .low = 1, .high = DOCS_HOW_AGENT},
    {.name = "variant", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, variant), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "title_seal", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, title_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, origin), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_FROM_FOREIGN},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_paper_agreed, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_paper_waits_fields[] = {
    {.name = "agreed", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, agreed), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, settled), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "ask", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, ask), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "paper", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, paper), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_paper_waits, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "agreed_us", .scalar = EV_I64, .offset = offsetof(docs_paper_waits, agreed_us), .count = 1,
     .bounded = true, .low = -1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, bytes), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_paper_waits, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_paper_waits, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_TITLE_MOST},
    {.name = "place", .scalar = EV_U16, .offset = offsetof(docs_paper_waits, place), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "papers", .scalar = EV_U16, .offset = offsetof(docs_paper_waits, papers), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, kind), .count = 1, .bounded = true, .low = 1, .high = DOCS_PAPER_PAGES},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, class), .count = 1, .bounded = true, .low = 1, .high = DOCS_FOR_OWNER},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, how), .count = 1, .bounded = true, .low = 1, .high = DOCS_HOW_AGENT},
    {.name = "variant", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, variant), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "title_seal", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, title_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, origin), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_FROM_FOREIGN},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, why), .count = 1, .bounded = true, .low = 1, .high = DOCS_WAITS_IN_THE_LOG},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_paper_waits, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_item_closed_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_item_closed, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_item_closed, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_item_closed, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "closed", .scalar = EV_U64, .offset = offsetof(docs_item_closed, closed), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_item_closed, item_number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_item_closed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_item_closed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(docs_item_closed, how), .count = 1, .bounded = true, .low = 1, .high = DOCS_CLOSED_HOW_MOST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_item_closed, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_folders_landed_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_folders_landed, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "landed_us", .scalar = EV_I64, .offset = offsetof(docs_folders_landed, landed_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "landing", .scalar = EV_U64, .offset = offsetof(docs_folders_landed, landing), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(docs_folders_landed, item.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(docs_folders_landed, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(docs_folders_landed, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(docs_folders_landed, commit), .count = DOCS_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_folders_landed, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(docs_folders_landed, item_number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_folders_landed, folders_bytes), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_FOLDERS_BYTES_MOST},
    {.name = "folders", .scalar = EV_U16, .offset = offsetof(docs_folders_landed, folders), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(docs_folders_landed, id_bytes), .count = 1,
     .bounded = true, .low = DOCS_SHORT_ID_BYTES, .high = DOCS_DIGEST_BYTES},
    {.name = "joined", .scalar = EV_U8, .offset = offsetof(docs_folders_landed, joined), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(docs_folders_landed, source), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_LANDED_BY_ORDER},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_folders_landed, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_refused_fields[] = {
    {.name = "about", .scalar = EV_U64, .offset = offsetof(docs_refused, about), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_refused, document), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "newest", .scalar = EV_U32, .offset = offsetof(docs_refused, newest), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "other", .scalar = EV_U32, .offset = offsetof(docs_refused, other), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(docs_refused, line), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(docs_refused, reason), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_REFUSED_SAME_TEXT},
    {.name = "form_reason", .scalar = EV_U8, .offset = offsetof(docs_refused, form_reason), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_FORM_REASON_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(docs_refused, what), .count = 1, .bounded = true, .low = 1, .high = DOCS_WHAT_LANDING},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(docs_refused, held), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_refused, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_refused, spare), .count = 8, .bounded = true, .low = 0, .high = 0},
};

static const ev_field docs_version_wanted_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_version_wanted, call), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(docs_version_wanted, answer_to), .count = 1},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(docs_version_wanted, digest), .count = DOCS_DIGEST_BYTES},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_version_wanted, document), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(docs_version_wanted, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(docs_version_wanted, offset), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_TEXT_MOST - 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(docs_version_wanted, bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_TEXT_MOST},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_version_wanted, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
};

static const ev_field docs_changed_fields[] = {
    {.name = "call", .scalar = EV_U64, .offset = offsetof(docs_changed, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(docs_changed, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "document", .scalar = EV_U32, .offset = offsetof(docs_changed, document), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(docs_changed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(docs_changed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(docs_changed, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DOCS_TITLE_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(docs_changed, kind), .count = 1, .bounded = true, .low = 1, .high = DOCS_RUNBOOK},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(docs_changed, class), .count = 1, .bounded = true, .low = 1, .high = DOCS_FOR_OWNER},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(docs_changed, author_kind), .count = 1,
     .bounded = true, .low = 1, .high = DOCS_BY_PROGRAM},
    {.name = "said", .scalar = EV_U8, .offset = offsetof(docs_changed, said), .count = 1, .bounded = true, .low = 1, .high = DOCS_CHANGED_ALL},
    {.name = "title_seal", .scalar = EV_U8, .offset = offsetof(docs_changed, title_seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(docs_changed, spare), .count = 5, .bounded = true, .low = 0, .high = 0},
};

const ev_entry docs_opened_entry = {
    .name = "docs.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_opened),
    .fields = docs_opened_fields, .field_count = sizeof docs_opened_fields / sizeof docs_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_TITLE_TAIL_MOST};

const ev_entry docs_version_set_entry = {
    .name = "docs.version_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_version_set),
    .fields = docs_version_set_fields, .field_count = sizeof docs_version_set_fields / sizeof docs_version_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_WHY_TAIL_MOST};

const ev_entry docs_state_set_entry = {
    .name = "docs.state_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_state_set),
    .fields = docs_state_set_fields, .field_count = sizeof docs_state_set_fields / sizeof docs_state_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_WHY_TAIL_MOST};

const ev_entry docs_linked_entry = {
    .name = "docs.linked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_linked),
    .fields = docs_linked_fields, .field_count = sizeof docs_linked_fields / sizeof docs_linked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_TARGET_TAIL_MOST};

const ev_entry docs_checked_entry = {
    .name = "docs.checked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_checked),
    .fields = docs_checked_fields, .field_count = sizeof docs_checked_fields / sizeof docs_checked_fields[0]};

const ev_entry docs_doubted_entry = {
    .name = "docs.doubted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_doubted),
    .fields = docs_doubted_fields, .field_count = sizeof docs_doubted_fields / sizeof docs_doubted_fields[0]};

const ev_entry docs_left_entry = {
    .name = "docs.left", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_left),
    .fields = docs_left_fields, .field_count = sizeof docs_left_fields / sizeof docs_left_fields[0]};

const ev_entry docs_text_wanted_entry = {
    .name = "docs.text_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_text_wanted),
    .fields = docs_text_wanted_fields, .field_count = sizeof docs_text_wanted_fields / sizeof docs_text_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_WANTED_TAIL_MOST};

const ev_entry docs_text_taken_entry = {
    .name = "docs.text_taken", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_text_taken),
    .fields = docs_text_taken_fields, .field_count = sizeof docs_text_taken_fields / sizeof docs_text_taken_fields[0]};

const ev_entry docs_paper_agreed_entry = {
    .name = "docs.paper_agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_paper_agreed),
    .fields = docs_paper_agreed_fields, .field_count = sizeof docs_paper_agreed_fields / sizeof docs_paper_agreed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_TITLE_TAIL_MOST};

const ev_entry docs_paper_waits_entry = {
    .name = "docs.paper_waits", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_paper_waits),
    .fields = docs_paper_waits_fields, .field_count = sizeof docs_paper_waits_fields / sizeof docs_paper_waits_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_TITLE_TAIL_MOST};

const ev_entry docs_item_closed_entry = {
    .name = "docs.item_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_item_closed),
    .fields = docs_item_closed_fields, .field_count = sizeof docs_item_closed_fields / sizeof docs_item_closed_fields[0]};

const ev_entry docs_folders_landed_entry = {
    .name = "docs.folders_landed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_folders_landed),
    .fields = docs_folders_landed_fields, .field_count = sizeof docs_folders_landed_fields / sizeof docs_folders_landed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_FOLDERS_BYTES_MOST};

const ev_entry docs_refused_entry = {
    .name = "docs.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_refused),
    .fields = docs_refused_fields, .field_count = sizeof docs_refused_fields / sizeof docs_refused_fields[0]};

const ev_entry docs_version_wanted_entry = {
    .name = "docs.version_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_version_wanted),
    .fields = docs_version_wanted_fields, .field_count = sizeof docs_version_wanted_fields / sizeof docs_version_wanted_fields[0]};

const ev_entry docs_changed_entry = {
    .name = "docs.changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(docs_changed),
    .fields = docs_changed_fields, .field_count = sizeof docs_changed_fields / sizeof docs_changed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DOCS_TITLE_TAIL_MOST};

static const ev_entry *const docs_entries[] = {
    &docs_opened_entry,
    &docs_version_set_entry,
    &docs_state_set_entry,
    &docs_linked_entry,
    &docs_checked_entry,
    &docs_doubted_entry,
    &docs_left_entry,
    &docs_text_wanted_entry,
    &docs_text_taken_entry,
    &docs_paper_agreed_entry,
    &docs_paper_waits_entry,
    &docs_item_closed_entry,
    &docs_folders_landed_entry,
    &docs_refused_entry,
    &docs_version_wanted_entry,
    &docs_changed_entry,
};

const ev_catalog docs_library = {
    .name = "docs",
    .scope = EV_SCOPE_LIBRARY,
    .entries = docs_entries,
    .entry_count = sizeof docs_entries / sizeof docs_entries[0],
};
