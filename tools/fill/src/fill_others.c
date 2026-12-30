#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "tools/fill/fill_tables.h"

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
    {"front", "notify.list", "records", sizeof(alerts_list), offsetof(alerts_list, records),
     sizeof(((const alerts_list *)0)->records[0]), sizeof(((const alerts_list *)0)->records), FILL_PLACES, NULL},
    {"front", "notify.list", "note_used", sizeof(alerts_list), offsetof(alerts_list, note_used),
     sizeof(((const alerts_list *)0)->note_used), ALERTS_NOTE_POOL, FILL_NUMBER, NULL},
    {"outside", "d1.brands", "brand", sizeof(d1_parse_brands), offsetof(d1_parse_brands, brand),
     sizeof(((const d1_parse_brands *)0)->brand[0]), sizeof(((const d1_parse_brands *)0)->brand), FILL_PLACES, NULL},
    {"inbox", "mail.inbox_access", "grants", sizeof(inbox_view_access_book), offsetof(inbox_view_access_book, grants),
     sizeof(((const inbox_view_access_book *)0)->grants[0]), sizeof(((const inbox_view_access_book *)0)->grants), FILL_PLACES, NULL},
    {"inbox", "mail.inbox_access", "erased", sizeof(inbox_view_access_book), offsetof(inbox_view_access_book, erased),
     sizeof(((const inbox_view_access_book *)0)->erased[0]), sizeof(((const inbox_view_access_book *)0)->erased), FILL_PLACES, NULL},
    {"inbox", "sources.telegram_in", "allow_count", sizeof(telegram_in_poll), offsetof(telegram_in_poll, allow_count),
     sizeof(((const telegram_in_poll *)0)->allow_count), SOURCES_ALLOW_CAP, FILL_NUMBER, NULL},
    {"inbox", "sources.hooks_in", "account_count", sizeof(hooks_in_book), offsetof(hooks_in_book, account_count),
     sizeof(((const hooks_in_book *)0)->account_count), SOURCES_HOOK_ACCOUNTS_MAX, FILL_NUMBER, NULL},
    {"inbox", "sources.submit_ask", "site_count", sizeof(submit_ask_book), offsetof(submit_ask_book, site_count),
     sizeof(((const submit_ask_book *)0)->site_count), SOURCES_SUBMIT_SITES_MAX, FILL_NUMBER, NULL},
    {"inbox", "sources.submit_ask", "worker_count", sizeof(submit_ask_book), offsetof(submit_ask_book, worker_count),
     sizeof(((const submit_ask_book *)0)->worker_count), SOURCES_SUBMIT_WORKERS_MAX, FILL_NUMBER, NULL},
    {"screens", "screenbook.book", "documents", sizeof(screenbook_book), offsetof(screenbook_book, documents),
     sizeof(((const screenbook_book *)0)->documents[0]), sizeof(((const screenbook_book *)0)->documents), FILL_PLACES, NULL},
    {"screens", "screenbook.book", "versions", sizeof(screenbook_book), offsetof(screenbook_book, versions),
     sizeof(((const screenbook_book *)0)->versions[0]), sizeof(((const screenbook_book *)0)->versions), FILL_PLACES, NULL},
    {"screens", "screenbook.book", "store_used", sizeof(screenbook_book), offsetof(screenbook_book, store_used),
     sizeof(((const screenbook_book *)0)->store_used), SCREENBOOK_STORE_BYTES, FILL_NUMBER, NULL},
};

const fill_list fill_others = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
