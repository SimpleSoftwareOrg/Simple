#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "tools/fill/fill.h"

static const fill_table tables[] = {
    {"front", "endpoints.table", "menu.list_bytes", sizeof(endpoints_state), offsetof(endpoints_state, menu.list_bytes),
     sizeof(((const endpoints_state *)0)->menu.list_bytes), ENDPOINTS_LIST_MAX, FILL_NUMBER, NULL},
    {"front", "endpoints.table", "texts.used", sizeof(endpoints_state), offsetof(endpoints_state, texts.used),
     sizeof(((const endpoints_state *)0)->texts.used), ENDPOINTS_TEXT_MAX, FILL_NUMBER, NULL},
    {"front", "endpoints.table", "menu.tools", sizeof(endpoints_state), offsetof(endpoints_state, menu.tools),
     sizeof(((const endpoints_state *)0)->menu.tools[0]), sizeof(((const endpoints_state *)0)->menu.tools), FILL_PLACES, NULL},
    {"front", "endpoints.table", "menu.families", sizeof(endpoints_state), offsetof(endpoints_state, menu.families),
     sizeof(((const endpoints_state *)0)->menu.families[0]), sizeof(((const endpoints_state *)0)->menu.families), FILL_PLACES, NULL},
    {"front", "endpoints.table", "menu.actions", sizeof(endpoints_state), offsetof(endpoints_state, menu.actions),
     sizeof(((const endpoints_state *)0)->menu.actions[0]), sizeof(((const endpoints_state *)0)->menu.actions), FILL_PLACES, NULL},
    {"front", "front.people", "person", sizeof(front_people_people), offsetof(front_people_people, person),
     sizeof(((const front_people_people *)0)->person[0]), sizeof(((const front_people_people *)0)->person), FILL_PLACES, NULL},
    {"outside", "icash.seen", "rows", sizeof(icash_seen_rows), offsetof(icash_seen_rows, rows),
     sizeof(((const icash_seen_rows *)0)->rows[0]), sizeof(((const icash_seen_rows *)0)->rows), FILL_PLACES, NULL},
    {"outside", "icash.seen", "groups", sizeof(icash_seen_rows), offsetof(icash_seen_rows, groups),
     sizeof(((const icash_seen_rows *)0)->groups[0]), sizeof(((const icash_seen_rows *)0)->groups), FILL_PLACES, NULL},
    {"outside", "d1.seen", "rows", sizeof(d1_seen_rows), offsetof(d1_seen_rows, rows),
     sizeof(((const d1_seen_rows *)0)->rows[0]), sizeof(((const d1_seen_rows *)0)->rows), FILL_PLACES, NULL},
    {"outside", "d1.seen", "bookings", sizeof(d1_seen_rows), offsetof(d1_seen_rows, bookings),
     sizeof(((const d1_seen_rows *)0)->bookings[0]), sizeof(((const d1_seen_rows *)0)->bookings), FILL_PLACES, NULL},
    {"outside", "d1.seen", "contents", sizeof(d1_seen_rows), offsetof(d1_seen_rows, contents),
     sizeof(((const d1_seen_rows *)0)->contents[0]), sizeof(((const d1_seen_rows *)0)->contents), FILL_PLACES, NULL},
    {"outside", "viva.config", "terminals", sizeof(viva_parse_config), offsetof(viva_parse_config, terminals),
     sizeof(((const viva_parse_config *)0)->terminals[0]), sizeof(((const viva_parse_config *)0)->terminals), FILL_PLACES, NULL},
    {"house", "knowhow.book", "articles", sizeof(knowhow_book), offsetof(knowhow_book, articles),
     sizeof(((const knowhow_book *)0)->articles[0]), sizeof(((const knowhow_book *)0)->articles), FILL_PLACES, NULL},
    {"house", "knowhow.text", "used", sizeof(knowhow_text), offsetof(knowhow_text, used),
     sizeof(((const knowhow_text *)0)->used), sizeof(((const knowhow_text *)0)->pool), FILL_NUMBER, NULL},
    {"house", "cases.book", "cases", sizeof(cases_book), offsetof(cases_book, cases),
     sizeof(((const cases_book *)0)->cases[0]), sizeof(((const cases_book *)0)->cases), FILL_PLACES, NULL},
};

const fill_list fill_others = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
