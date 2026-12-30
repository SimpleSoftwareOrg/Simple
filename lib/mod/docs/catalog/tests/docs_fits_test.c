#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/docs/catalog/docs_read.h"

enum { ROOM = 512, CHANGES = 6 };

typedef struct docs_good {
    const ev_entry *entry;
    const void *event;
    const char *text;
    uint32_t text_bytes;
} docs_good;

typedef struct docs_change {
    int64_t value;
    uint32_t place;
    uint32_t width;
} docs_change;

typedef struct docs_case {
    uint32_t good;
    bool fits;
    docs_change changes[CHANGES];
} docs_case;

static _Alignas(8) unsigned char room[ROOM];

static const docs_opened good_opened = {
    .call = 1, .document = 1, .project = 3, .person = 2, .title_bytes = 4, .kind = DOCS_PLAN, .class = DOCS_FOR_TEAM,
    .author_kind = DOCS_BY_USER,
};

static const docs_version_set good_version_set = {
    .call = 1, .digest = {1}, .document = 1, .version = 1, .bytes = 9, .person = 2, .why_bytes = 4, .author_kind = DOCS_BY_USER,
    .origin = DOCS_FROM_FOREIGN,
};

static const docs_state_set good_state_set = {
    .call = 1, .document = 1, .version = 1, .person = 2, .reason_bytes = 4, .state = DOCS_CURRENT, .before = DOCS_DRAFT,
    .cause = DOCS_CAUSE_CALL, .author_kind = DOCS_BY_USER,
};

static const docs_linked good_linked = {
    .call = 1, .document = 1, .target_project = 3, .person = 2, .target_bytes = 4, .relation = DOCS_DESCRIBES, .target_kind = DOCS_TARGET_FOLDER,
    .is_on = 1, .made_by = DOCS_MADE_BY_CALL, .author_kind = DOCS_BY_USER,
};

static const docs_left good_left = {.since_us = 5, .document = 1, .why = DOCS_LEFT_REPLACED};

static const docs_text_wanted good_text_wanted = {
    .call = 1, .answer_to = 1, .project = 3, .person = 2, .title_bytes = 4, .way = DOCS_WAY_IN_THE_CALL, .kind = DOCS_PLAN,
    .class = DOCS_FOR_TEAM, .state = DOCS_DRAFT, .author_kind = DOCS_BY_USER, .origin = DOCS_FROM_FOREIGN,
};

static const docs_text_taken good_text_taken = {.wanted = 1, .digest = {1}, .bytes = 9, .result = DOCS_TAKEN};

static const docs_paper_agreed good_paper_agreed = {
    .item = {.seq = 9, .cluster = 1, .epoch = 1}, .settled = 5, .paper = 6, .digest = {1}, .bytes = 9, .project = 3, .item_number = 9,
    .person = 2, .title_bytes = 4, .place = 1, .papers = 1, .kind = DOCS_PAPER_DESIGN, .class = DOCS_FOR_TEAM, .author_kind = DOCS_BY_USER,
    .how = DOCS_HOW_APPROVED, .origin = DOCS_FROM_FACTORY,
};

static const docs_paper_waits good_paper_waits = {
    .agreed = 1, .item = {.seq = 9, .cluster = 1, .epoch = 1}, .settled = 5, .paper = 6, .digest = {1}, .bytes = 9, .project = 3,
    .item_number = 9, .person = 2, .title_bytes = 4, .place = 1, .papers = 1, .kind = DOCS_PAPER_DESIGN, .class = DOCS_FOR_TEAM,
    .author_kind = DOCS_BY_USER, .how = DOCS_HOW_APPROVED, .origin = DOCS_FROM_FACTORY, .why = DOCS_WAITS_FOR_ROOM,
};

static const docs_folders_landed good_folders_landed = {
    .commit = {1}, .project = 3, .folders_bytes = 9, .folders = 2, .id_bytes = DOCS_SHORT_ID_BYTES, .source = DOCS_LANDED_BY_PROGRAM,
};

static const docs_refused good_refused = {.about = 1, .reason = DOCS_REFUSED_STATE, .what = DOCS_WHAT_STATE};

static const docs_version_wanted good_version_wanted = {.call = 1, .digest = {1}, .document = 1, .version = 1, .bytes = 9};

static const docs_changed good_changed = {
    .document = 1, .project = 3, .person = 2, .title_bytes = 4, .kind = DOCS_PLAN, .class = DOCS_FOR_TEAM, .author_kind = DOCS_BY_USER,
    .said = DOCS_CHANGED_TITLE,
};

static const docs_checked good_checked = {.document = 1, .version = 1, .person = 2, .author_kind = DOCS_BY_USER};

static const docs_good goods[] = {
    {&docs_opened_entry, &good_opened, "Plan", 4},
    {&docs_version_set_entry, &good_version_set, "Late", 4},
    {&docs_state_set_entry, &good_state_set, "Late", 4},
    {&docs_linked_entry, &good_linked, "libs", 4},
    {&docs_left_entry, &good_left, "", 0},
    {&docs_text_wanted_entry, &good_text_wanted, "Plan", 4},
    {&docs_text_taken_entry, &good_text_taken, "", 0},
    {&docs_paper_agreed_entry, &good_paper_agreed, "till", 4},
    {&docs_paper_waits_entry, &good_paper_waits, "till", 4},
    {&docs_folders_landed_entry, &good_folders_landed, "lib\0docs\0", 9},
    {&docs_refused_entry, &good_refused, "", 0},
    {&docs_version_wanted_entry, &good_version_wanted, "", 0},
    {&docs_changed_entry, &good_changed, "Plan", 4},
    {&docs_checked_entry, &good_checked, "", 0},
};

static const docs_case cases[] = {
    {0, true, {{9, offsetof(docs_opened, item.seq), 8}, {1, offsetof(docs_opened, item.cluster), 4}, {1, offsetof(docs_opened, item.epoch), 4}}},
    {0, false, {{9, offsetof(docs_opened, item.seq), 8}, {1, offsetof(docs_opened, item.cluster), 4}}},
    {0, false, {{1, offsetof(docs_opened, item.epoch), 4}}},
    {1, true,
     {{9, offsetof(docs_version_set, item.seq), 8}, {1, offsetof(docs_version_set, item.cluster), 4}, {1, offsetof(docs_version_set, item.epoch), 4},
      }},
    {1, false, {{9, offsetof(docs_version_set, item.seq), 8}, {1, offsetof(docs_version_set, item.cluster), 4}}},
    {1, false, {{1, offsetof(docs_version_set, item.epoch), 4}}},
    {2, true, {{9, offsetof(docs_state_set, item.seq), 8}, {1, offsetof(docs_state_set, item.cluster), 4}, {1, offsetof(docs_state_set, item.epoch), 4}}},
    {2, false, {{9, offsetof(docs_state_set, item.seq), 8}, {1, offsetof(docs_state_set, item.cluster), 4}}},
    {2, false, {{1, offsetof(docs_state_set, item.epoch), 4}}},
    {5, true,
     {{9, offsetof(docs_text_wanted, item.seq), 8}, {1, offsetof(docs_text_wanted, item.cluster), 4}, {1, offsetof(docs_text_wanted, item.epoch), 4},
      }},
    {5, false, {{9, offsetof(docs_text_wanted, item.seq), 8}, {1, offsetof(docs_text_wanted, item.cluster), 4}}},
    {5, false, {{1, offsetof(docs_text_wanted, item.epoch), 4}}},
    {9, true,
     {{9, offsetof(docs_folders_landed, item.seq), 8}, {1, offsetof(docs_folders_landed, item.cluster), 4}, {1, offsetof(docs_folders_landed, item.epoch), 4},
      }},
    {9, false, {{9, offsetof(docs_folders_landed, item.seq), 8}, {1, offsetof(docs_folders_landed, item.cluster), 4}}},
    {9, false, {{1, offsetof(docs_folders_landed, item.epoch), 4}}},
    {0, false, {{0, offsetof(docs_opened, kind), 1}}},
    {0, false, {{3, offsetof(docs_opened, title_bytes), 2}}},
    {0, false, {{5, offsetof(docs_opened, title_bytes), 2}}},
    {0, false, {{1, offsetof(docs_opened, source_part), 2}}},
    {0, false, {{1, offsetof(docs_opened, source_part), 2}, {2, offsetof(docs_opened, source_parts), 2}}},
    {0, true, {{1, offsetof(docs_opened, source_part), 2}, {2, offsetof(docs_opened, source_parts), 2}, {7, offsetof(docs_opened, source_digest), 1}}},
    {0, false, {{3, offsetof(docs_opened, source_part), 2}, {2, offsetof(docs_opened, source_parts), 2}, {7, offsetof(docs_opened, source_digest), 1}}},
    {1, false, {{1, offsetof(docs_version_set, base), 4}}},
    {1, false, {{2, offsetof(docs_version_set, version), 4}}},
    {1, true, {{1, offsetof(docs_version_set, base), 4}, {2, offsetof(docs_version_set, version), 4}}},
    {1, true, {{1, offsetof(docs_version_set, base), 4}, {2, offsetof(docs_version_set, version), 4}, {1, offsetof(docs_version_set, brought_back), 4}}},
    {1, false, {{1, offsetof(docs_version_set, base), 4}, {2, offsetof(docs_version_set, version), 4}, {2, offsetof(docs_version_set, brought_back), 4}}},
    {1, false, {{0, offsetof(docs_version_set, digest), 1}}},
    {1, false, {{1, offsetof(docs_version_set, how), 1}}},
    {1, false, {{4, offsetof(docs_version_set, agreed), 8}}},
    {1, true, {{4, offsetof(docs_version_set, agreed), 8}, {1, offsetof(docs_version_set, how), 1}, {3, offsetof(docs_version_set, settled), 8}}},
    {1, false, {{1, offsetof(docs_version_set, why_seal), 1}}},
    {1, false, {{1, offsetof(docs_version_set, source_author), 1}}},
    {1, true, {{1, offsetof(docs_version_set, source_author), 1}, {1, offsetof(docs_version_set, moved_in), 1}}},
    {1, false, {{1, offsetof(docs_version_set, moved_in), 1}, {3, offsetof(docs_version_set, origin), 1}}},
    {2, false, {{3, offsetof(docs_state_set, state), 1}}},
    {2, true, {{3, offsetof(docs_state_set, state), 1}, {2, offsetof(docs_state_set, by_document), 4}}},
    {2, false, {{2, offsetof(docs_state_set, by_document), 4}}},
    {2, true, {{3, offsetof(docs_state_set, state), 1}, {2, offsetof(docs_state_set, by_document), 4}, {7, offsetof(docs_state_set, cause), 1}}},
    {2, false, {{4, offsetof(docs_state_set, state), 1}, {7, offsetof(docs_state_set, cause), 1}}},
    {2, false, {{2, offsetof(docs_state_set, state), 1}, {7, offsetof(docs_state_set, cause), 1}}},
    {2, false,
     {{4, offsetof(docs_state_set, author_kind), 1}, {2, offsetof(docs_state_set, cause), 1}, {4, offsetof(docs_state_set, settled), 8},
      {0, offsetof(docs_state_set, call), 8}, {0, offsetof(docs_state_set, person), 4}}},
    {2, false,
     {{4, offsetof(docs_state_set, author_kind), 1}, {3, offsetof(docs_state_set, cause), 1}, {4, offsetof(docs_state_set, settled), 8},
      {0, offsetof(docs_state_set, call), 8}, {0, offsetof(docs_state_set, person), 4}}},
    {2, true,
     {{4, offsetof(docs_state_set, author_kind), 1}, {4, offsetof(docs_state_set, cause), 1}, {4, offsetof(docs_state_set, settled), 8},
      {0, offsetof(docs_state_set, call), 8}, {0, offsetof(docs_state_set, person), 4}}},
    {2, false, {{1, offsetof(docs_state_set, reason_seal), 1}}},
    {3, false, {{1, offsetof(docs_linked, target_version), 4}}},
    {3, false, {{1, offsetof(docs_linked, version), 4}}},
    {3, true, {{1, offsetof(docs_linked, version), 4}, {2, offsetof(docs_linked, made_by), 1}}},
    {3, false, {{2, offsetof(docs_linked, made_by), 1}}},
    {3, false, {{0, offsetof(docs_linked, target_project), 4}}},
    {3, false, {{3, offsetof(docs_linked, target_number), 4}}},
    {3, false, {{1, offsetof(docs_linked, target_digest), 1}}},
    {3, false, {{4, offsetof(docs_linked, target_kind), 1}}},
    {3, true, {{4, offsetof(docs_linked, target_kind), 1}, {0, offsetof(docs_linked, target_project), 4}}},
    {3, true, {{5, offsetof(docs_linked, target_kind), 1}, {0, offsetof(docs_linked, target_project), 4}, {1, offsetof(docs_linked, target_digest), 1}}},
    {3, false, {{5, offsetof(docs_linked, target_kind), 1}, {0, offsetof(docs_linked, target_project), 4}}},
    {3, false, {{1, offsetof(docs_linked, target_kind), 1}}},
    {3, false, {{2, offsetof(docs_linked, target_kind), 1}}},
    {3, false, {{9, offsetof(docs_linked, target_item.seq), 8}}},
    {3, false, {{1, offsetof(docs_linked, target_item.cluster), 4}}},
    {4, false, {{0, offsetof(docs_left, since_us), 8}}},
    {4, false, {{-1, offsetof(docs_left, since_us), 8}}},
    {4, true, {{-1, offsetof(docs_left, since_us), 8}, {1, offsetof(docs_left, early), 1}}},
    {5, false, {{1, offsetof(docs_text_wanted, document), 4}}},
    {5, false, {{1, offsetof(docs_text_wanted, base), 4}}},
    {5, false, {{0, offsetof(docs_text_wanted, project), 4}}},
    {5, false, {{0, offsetof(docs_text_wanted, kind), 1}}},
    {5, false, {{0, offsetof(docs_text_wanted, class), 1}}},
    {5, false, {{1, offsetof(docs_text_wanted, digest), 1}}},
    {5, false, {{2, offsetof(docs_text_wanted, way), 1}}},
    {5, true, {{2, offsetof(docs_text_wanted, way), 1}, {1, offsetof(docs_text_wanted, digest), 1}}},
    {5, false,
     {{1, offsetof(docs_text_wanted, document), 4}, {1, offsetof(docs_text_wanted, base), 4}, {0, offsetof(docs_text_wanted, project), 4},
      {0, offsetof(docs_text_wanted, kind), 1}, {0, offsetof(docs_text_wanted, class), 1}}},
    {5, false, {{1, offsetof(docs_text_wanted, moved_in), 1}, {3, offsetof(docs_text_wanted, origin), 1}}},
    {5, false, {{1, offsetof(docs_text_wanted, why_seal), 1}}},
    {5, false, {{1, offsetof(docs_text_wanted, source_parts), 2}}},
    {6, false, {{0, offsetof(docs_text_taken, digest), 1}}},
    {6, false, {{0, offsetof(docs_text_taken, bytes), 4}}},
    {6, false, {{2, offsetof(docs_text_taken, result), 1}}},
    {6, true, {{2, offsetof(docs_text_taken, result), 1}, {0, offsetof(docs_text_taken, bytes), 4}}},
    {7, false, {{0, offsetof(docs_paper_agreed, item.cluster), 4}}},
    {7, false, {{0, offsetof(docs_paper_agreed, item_number), 4}}},
    {7, false,
     {{0, offsetof(docs_paper_agreed, item.seq), 8}, {0, offsetof(docs_paper_agreed, item.cluster), 4}, {0, offsetof(docs_paper_agreed, item.epoch), 4},
      {0, offsetof(docs_paper_agreed, item_number), 4}}},
    {7, true,
     {{0, offsetof(docs_paper_agreed, item.seq), 8}, {0, offsetof(docs_paper_agreed, item.cluster), 4}, {0, offsetof(docs_paper_agreed, item.epoch), 4},
      {0, offsetof(docs_paper_agreed, item_number), 4}, {2, offsetof(docs_paper_agreed, kind), 1}, {4, offsetof(docs_paper_agreed, ask), 8}}},
    {7, false, {{2, offsetof(docs_paper_agreed, kind), 1}}},
    {7, false, {{4, offsetof(docs_paper_agreed, ask), 8}}},
    {7, false, {{65537, offsetof(docs_paper_agreed, bytes), 4}}},
    {7, true, {{65537, offsetof(docs_paper_agreed, bytes), 4}, {3, offsetof(docs_paper_agreed, kind), 1}}},
    {7, false, {{2, offsetof(docs_paper_agreed, place), 2}}},
    {7, true, {{2, offsetof(docs_paper_agreed, place), 2}, {2, offsetof(docs_paper_agreed, papers), 2}}},
    {7, false, {{0, offsetof(docs_paper_agreed, digest), 1}}},
    {7, false, {{0, offsetof(docs_paper_agreed, person), 4}}},
    {7, false, {{4, offsetof(docs_paper_agreed, author_kind), 1}}},
    {7, false, {{3, offsetof(docs_paper_agreed, how), 1}}},
    {7, true, {{3, offsetof(docs_paper_agreed, how), 1}, {0, offsetof(docs_paper_agreed, person), 4}, {4, offsetof(docs_paper_agreed, author_kind), 1}}},
    {7, false, {{3, offsetof(docs_paper_agreed, how), 1}, {0, offsetof(docs_paper_agreed, person), 4}, {3, offsetof(docs_paper_agreed, author_kind), 1}}},
    {7, true, {{5, offsetof(docs_paper_agreed, how), 1}, {0, offsetof(docs_paper_agreed, person), 4}, {3, offsetof(docs_paper_agreed, author_kind), 1}}},
    {7, false, {{5, offsetof(docs_paper_agreed, how), 1}, {0, offsetof(docs_paper_agreed, person), 4}, {4, offsetof(docs_paper_agreed, author_kind), 1}}},
    {8, false, {{0, offsetof(docs_paper_waits, item.cluster), 4}}},
    {8, false, {{0, offsetof(docs_paper_waits, item_number), 4}}},
    {8, false,
     {{0, offsetof(docs_paper_waits, item.seq), 8}, {0, offsetof(docs_paper_waits, item.cluster), 4}, {0, offsetof(docs_paper_waits, item.epoch), 4},
      {0, offsetof(docs_paper_waits, item_number), 4}}},
    {8, true,
     {{0, offsetof(docs_paper_waits, item.seq), 8}, {0, offsetof(docs_paper_waits, item.cluster), 4}, {0, offsetof(docs_paper_waits, item.epoch), 4},
      {0, offsetof(docs_paper_waits, item_number), 4}, {2, offsetof(docs_paper_waits, kind), 1}, {4, offsetof(docs_paper_waits, ask), 8}}},
    {8, false, {{2, offsetof(docs_paper_waits, kind), 1}}},
    {8, false, {{4, offsetof(docs_paper_waits, ask), 8}}},
    {8, false, {{65537, offsetof(docs_paper_waits, bytes), 4}}},
    {8, true, {{65537, offsetof(docs_paper_waits, bytes), 4}, {3, offsetof(docs_paper_waits, kind), 1}}},
    {8, false, {{2, offsetof(docs_paper_waits, place), 2}}},
    {8, true, {{2, offsetof(docs_paper_waits, place), 2}, {2, offsetof(docs_paper_waits, papers), 2}}},
    {8, false, {{0, offsetof(docs_paper_waits, digest), 1}}},
    {8, false, {{0, offsetof(docs_paper_waits, person), 4}}},
    {8, false, {{4, offsetof(docs_paper_waits, author_kind), 1}}},
    {8, false, {{3, offsetof(docs_paper_waits, how), 1}}},
    {8, true, {{3, offsetof(docs_paper_waits, how), 1}, {0, offsetof(docs_paper_waits, person), 4}, {4, offsetof(docs_paper_waits, author_kind), 1}}},
    {8, false, {{3, offsetof(docs_paper_waits, how), 1}, {0, offsetof(docs_paper_waits, person), 4}, {3, offsetof(docs_paper_waits, author_kind), 1}}},
    {8, true, {{5, offsetof(docs_paper_waits, how), 1}, {0, offsetof(docs_paper_waits, person), 4}, {3, offsetof(docs_paper_waits, author_kind), 1}}},
    {8, false, {{5, offsetof(docs_paper_waits, how), 1}, {0, offsetof(docs_paper_waits, person), 4}, {4, offsetof(docs_paper_waits, author_kind), 1}}},
    {8, false, {{2, offsetof(docs_paper_waits, why), 1}}},
    {8, true, {{2, offsetof(docs_paper_waits, why), 1}, {3, offsetof(docs_paper_waits, kind), 1}}},
    {9, false, {{1, offsetof(docs_folders_landed, folders), 2}}},
    {9, false, {{3, offsetof(docs_folders_landed, folders), 2}}},
    {9, false, {{0, offsetof(docs_folders_landed, commit), 1}}},
    {9, false, {{21, offsetof(docs_folders_landed, id_bytes), 1}}},
    {9, true, {{32, offsetof(docs_folders_landed, id_bytes), 1}}},
    {9, false, {{1, offsetof(docs_folders_landed, commit[24]), 1}}},
    {9, true, {{32, offsetof(docs_folders_landed, id_bytes), 1}, {1, offsetof(docs_folders_landed, commit[24]), 1}}},
    {10, false, {{3, offsetof(docs_refused, line), 4}}},
    {10, true, {{3, offsetof(docs_refused, line), 4}, {10, offsetof(docs_refused, reason), 1}}},
    {10, true, {{3, offsetof(docs_refused, line), 4}, {15, offsetof(docs_refused, reason), 1}}},
    {10, false, {{2, offsetof(docs_refused, form_reason), 1}}},
    {10, true, {{2, offsetof(docs_refused, form_reason), 1}, {15, offsetof(docs_refused, reason), 1}}},
    {10, false, {{1, offsetof(docs_refused, version), 4}}},
    {10, false, {{21, offsetof(docs_refused, reason), 1}}},
    {10, true, {{21, offsetof(docs_refused, reason), 1}, {1, offsetof(docs_refused, version), 4}}},
    {11, false, {{0, offsetof(docs_version_wanted, digest), 1}}},
    {11, false, {{9, offsetof(docs_version_wanted, offset), 4}}},
    {11, true, {{8, offsetof(docs_version_wanted, offset), 4}}},
    {11, true, {{70, offsetof(docs_version_wanted, offset), 4}, {0, offsetof(docs_version_wanted, bytes), 4}}},
    {12, false, {{0, offsetof(docs_changed, said), 1}}},
    {12, false, {{1, offsetof(docs_changed, spare), 1}}},
    {13, false, {{0, offsetof(docs_checked, document), 4}}},
};

static uint32_t lay_down(const docs_good *good) {
    memset(room, 0, sizeof room);
    memcpy(room, good->event, good->entry->fixed_bytes);
    memcpy(room + good->entry->fixed_bytes, good->text, good->text_bytes);
    return good->entry->fixed_bytes + good->text_bytes;
}

static bool case_holds(const docs_case *row) {
    const docs_good *good = &goods[row->good];
    uint32_t bytes = lay_down(good);
    for (uint32_t index = 0; index < CHANGES; index++) memcpy(room + row->changes[index].place, &row->changes[index].value, row->changes[index].width);
    return docs_event_fits(good->entry, room, bytes) == row->fits;
}

static void t_the_good_ones_fit(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof goods / sizeof goods[0]; index++) {
        uint32_t bytes = lay_down(&goods[index]);
        CHECK_EQ_U64(test, docs_event_fits(goods[index].entry, room, bytes) ? index : ROOM, index);
        CHECK(test, !docs_event_fits(goods[index].entry, room, bytes + 1));
        CHECK(test, !docs_event_fits(goods[index].entry, room, bytes - 1));
    }
}

static void t_fields_that_contradict_are_refused(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) CHECK_EQ_U64(test, case_holds(&cases[index]) ? index : ROOM, index);
}

static bool folder_fits(const char *text, uint16_t bytes) {
    docs_linked event = good_linked;
    event.target_bytes = bytes;
    memset(room, 0, sizeof room);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, text, bytes);
    return docs_event_fits(&docs_linked_entry, room, (uint32_t)sizeof event + bytes);
}

static void t_a_folder_has_no_edge_of_its_own(ctest_t *test) {
    CHECK(test, folder_fits("lib/till", 8));
    CHECK(test, !folder_fits("/lib", 4));
    CHECK(test, !folder_fits("lib/", 4));
    CHECK(test, !folder_fits("li\0b", 4));
}

static bool why_fits(uint8_t seal, uint16_t bytes) {
    docs_version_set event = good_version_set;
    event.why_seal = seal;
    event.why_bytes = bytes;
    memset(room, 0, sizeof room);
    memcpy(room, &event, sizeof event);
    return docs_event_fits(&docs_version_set_entry, room, (uint32_t)sizeof event + bytes);
}

static void t_a_sealed_reason_is_longer_than_a_plain_one(ctest_t *test) {
    CHECK(test, why_fits(0, DOCS_WHY_PLAIN_MOST));
    CHECK(test, !why_fits(0, DOCS_WHY_PLAIN_MOST + 1));
    CHECK(test, why_fits(1, DOCS_WHY_MOST));
    CHECK(test, !why_fits(1, DOCS_SEAL_ADDS));
    CHECK(test, why_fits(1, DOCS_SEAL_ADDS + 1));
}

static void t_the_folders_of_a_landing_come_one_by_one(ctest_t *test) {
    ev_bytes list = {.bytes = (const unsigned char *)"lib\0\0docs", .len = 9};
    ev_bytes folder;
    CHECK(test, docs_folder_next(&list, &folder));
    CHECK_EQ_MEM(test, folder.bytes, folder.len, "lib", 3);
    CHECK(test, docs_folder_next(&list, &folder));
    CHECK_EQ_U64(test, folder.len, 0);
    CHECK(test, !docs_folder_next(&list, &folder));
    CHECK_EQ_U64(test, list.len, 4);
}

CTEST_SUITE("docs_fits",
            {"the_good_ones_fit", t_the_good_ones_fit},
            {"fields_that_contradict_are_refused", t_fields_that_contradict_are_refused},
            {"a_folder_has_no_edge_of_its_own", t_a_folder_has_no_edge_of_its_own},
            {"a_sealed_reason_is_longer_than_a_plain_one", t_a_sealed_reason_is_longer_than_a_plain_one},
            {"the_folders_of_a_landing_come_one_by_one", t_the_folders_of_a_landing_come_one_by_one})
