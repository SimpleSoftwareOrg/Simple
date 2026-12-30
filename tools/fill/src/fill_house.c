#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "tools/fill/fill_tables.h"

static const fill_table tables[] = {
    {"house", "knowhow.book", "articles", sizeof(knowhow_book), offsetof(knowhow_book, articles),
     sizeof(((const knowhow_book *)0)->articles[0]), sizeof(((const knowhow_book *)0)->articles), FILL_PLACES, NULL},
    {"house", "knowhow.text", "used", sizeof(knowhow_text), offsetof(knowhow_text, used),
     sizeof(((const knowhow_text *)0)->used), sizeof(((const knowhow_text *)0)->pool), FILL_NUMBER, NULL},
    {"house", "cases.book", "cases", sizeof(cases_book), offsetof(cases_book, cases),
     sizeof(((const cases_book *)0)->cases[0]), sizeof(((const cases_book *)0)->cases), FILL_PLACES, NULL},
    {"house", "cases.book", "grant_count", sizeof(cases_book), offsetof(cases_book, grant_count),
     sizeof(((const cases_book *)0)->grant_count), CASES_KEEP_GRANTS, FILL_NUMBER, NULL},
    {"house", "cases.text", "used", sizeof(cases_text), offsetof(cases_text, used),
     sizeof(((const cases_text *)0)->used), CASES_KEEP_POOL_BYTES, FILL_NUMBER, NULL},
    {"house", "cases.text", "dropped", sizeof(cases_text), offsetof(cases_text, dropped),
     sizeof(((const cases_text *)0)->dropped), 0, FILL_LOST, NULL},
    {"house", "cases.people", "count", sizeof(cases_people), offsetof(cases_people, count),
     sizeof(((const cases_people *)0)->count), CASES_FILE_PROFILES, FILL_NUMBER, NULL},
    {"house", "cases.people", "link_count", sizeof(cases_people), offsetof(cases_people, link_count),
     sizeof(((const cases_people *)0)->link_count), CASES_FILE_LINKS, FILL_NUMBER, NULL},
    {"house", "cases.people", "pair_count", sizeof(cases_people), offsetof(cases_people, pair_count),
     sizeof(((const cases_people *)0)->pair_count), CASES_FILE_PAIRS, FILL_NUMBER, NULL},
    {"house", "cases.people", "used", sizeof(cases_people), offsetof(cases_people, used),
     sizeof(((const cases_people *)0)->used), CASES_FILE_PEOPLE_POOL, FILL_NUMBER, NULL},
    {"house", "cases.people", "dropped", sizeof(cases_people), offsetof(cases_people, dropped),
     sizeof(((const cases_people *)0)->dropped), 0, FILL_LOST, NULL},
    {"house", "cases.actions", "action_count", sizeof(cases_actions), offsetof(cases_actions, action_count),
     sizeof(((const cases_actions *)0)->action_count), CASES_FILE_ACTIONS, FILL_NUMBER, NULL},
    {"house", "cases.actions", "outcome_count", sizeof(cases_actions), offsetof(cases_actions, outcome_count),
     sizeof(((const cases_actions *)0)->outcome_count), CASES_FILE_OUTCOMES, FILL_NUMBER, NULL},
    {"house", "cases.actions", "used", sizeof(cases_actions), offsetof(cases_actions, used),
     sizeof(((const cases_actions *)0)->used), CASES_FILE_ACTION_POOL, FILL_NUMBER, NULL},
    {"house", "cases.actions", "dropped", sizeof(cases_actions), offsetof(cases_actions, dropped),
     sizeof(((const cases_actions *)0)->dropped), 0, FILL_LOST, NULL},
    {"house", "cases.media", "count", sizeof(cases_media_book), offsetof(cases_media_book, count),
     sizeof(((const cases_media_book *)0)->count), CASES_MEDIA_ITEMS, FILL_NUMBER, NULL},
    {"house", "cases.media", "parts", sizeof(cases_media_book), offsetof(cases_media_book, parts),
     sizeof(((const cases_media_book *)0)->parts), CASES_MEDIA_POOL_PARTS, FILL_NUMBER, NULL},
    {"house", "cases.media", "dropped", sizeof(cases_media_book), offsetof(cases_media_book, dropped),
     sizeof(((const cases_media_book *)0)->dropped), 0, FILL_LOST, NULL},
    {"house", "knowhow.receipts", "reader_count", sizeof(knowhow_receipts), offsetof(knowhow_receipts, reader_count),
     sizeof(((const knowhow_receipts *)0)->reader_count), KNOWHOW_KEEP_READERS, FILL_NUMBER, NULL},
    {"house", "knowhow.unstored", "count", sizeof(knowhow_store_texts), offsetof(knowhow_store_texts, count),
     sizeof(((const knowhow_store_texts *)0)->count), KNOWHOW_STORE_ROWS, FILL_NUMBER, NULL},
    {"house", "knowhow.unstored", "used", sizeof(knowhow_store_texts), offsetof(knowhow_store_texts, used),
     sizeof(((const knowhow_store_texts *)0)->used), KNOWHOW_STORE_POOL_BYTES, FILL_NUMBER, NULL},
    {"house", "knowhow.unstored", "dropped", sizeof(knowhow_store_texts), offsetof(knowhow_store_texts, dropped),
     sizeof(((const knowhow_store_texts *)0)->dropped), 0, FILL_LOST, NULL},
};

const fill_list fill_house = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
