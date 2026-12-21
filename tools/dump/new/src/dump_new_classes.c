#include <string.h>

#include "tools/dump/new/dump_new.h"

const dump_new_row dump_new_rows[] = {
    {"venue.calendar", DUMP_NEW_COMPARED, "calendar.counts", NULL, NULL, NULL},
    {"venue.calendar_content", DUMP_NEW_DERIVED, "calendar_content.counts", NULL, NULL, NULL},
    {"venue.people", DUMP_NEW_COMPARED, "people.counts", NULL, NULL, NULL},
    {"reservations.book", DUMP_NEW_COMPARED, "reservations.counts", NULL, NULL, NULL},
    {"people.seed", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"people.owners", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"declare.table", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"declare.progress", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"call.starts", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"caller.emails", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"endpoints.table", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"signin.keys", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"signin.limiter", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"signin.pace", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"outcall.calls", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"outcall.blobs", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"mcpserve.calls", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"mcpserve.kept", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"feedback.book", DUMP_NEW_COMPARED, "feedback.counts", NULL, NULL, NULL},
    {"venue.money", DUMP_NEW_DERIVED, "money.venue_counts", NULL, NULL, NULL},
    {"staff.contracts", DUMP_NEW_COMPARED, "contracts.counts", NULL, NULL, NULL},
    {"staff.roster", DUMP_NEW_COMPARED, "shifts.counts", NULL, NULL, NULL},
    {"staff.labourwatch_raises", DUMP_NEW_DERIVED, "labour.counts", NULL, NULL, NULL},
    {"notify.list", DUMP_NEW_COMPARED, "notify.counts", NULL, NULL, NULL},
    {"front.people", DUMP_NEW_DERIVED, "front.people_counts", NULL, NULL, NULL},
    {"money.forecast", DUMP_NEW_COMPARED, "money.forecast_counts", NULL, NULL, NULL},
    {"pos.menu", DUMP_NEW_COMPARED, "pos.counts", NULL, NULL, NULL},
    {"bank.wallet", DUMP_NEW_COMPARED, "bank.wallet_counts", NULL, NULL, NULL},
    {"bank.payreq_raises", DUMP_NEW_DERIVED, "payreq.counts", NULL, NULL, NULL},
    {"bank.payreq_reasons", DUMP_NEW_COMPARED, "bank.request_counts", NULL, NULL, NULL},
    {"invoices.watch_raises", DUMP_NEW_DERIVED, "watch.counts", NULL, NULL, NULL},
    {"books.book", DUMP_NEW_COMPARED, "books.bank_counts", NULL, NULL, NULL},
    {"books.matches", DUMP_NEW_COMPARED, "books.recon_counts", NULL, NULL, NULL},
    {"books.fiscal", DUMP_NEW_COMPARED, "books.fiscal_counts", NULL, NULL, NULL},
    {"books.months", DUMP_NEW_COMPARED, "monthend.counts", NULL, NULL, NULL},
    {"books.monthcheck_raises", DUMP_NEW_DERIVED, "monthcheck.counts", NULL, NULL, NULL},
    {"books.monthchange_raises", DUMP_NEW_DERIVED, "monthchange.counts", NULL, NULL, NULL},
    {"money.sales_shared", DUMP_NEW_COMPARED, "money.sales_counts", NULL, NULL, NULL},
    {"money.ledger_shared", DUMP_NEW_COMPARED, "cash.counts", NULL, NULL, NULL},
    {"money.bank", DUMP_NEW_COMPARED, "bank.card_counts", NULL, NULL, NULL},
    {"money.invoices", DUMP_NEW_COMPARED, "invoices.counts", NULL, NULL, NULL},
    {"money.venue", DUMP_NEW_DERIVED, "money_venue.counts", NULL, NULL, NULL},
    {"icash.sync", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.session", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.menu", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.receipts", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.tills", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.seen", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"icash.lines", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"invoices.lines", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"d1.sync", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"d1.walk", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"d1.seen", DUMP_NEW_DERIVED, "d1_seen.counts", NULL, NULL, NULL},
    {"d1.brands", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"viva.sync", DUMP_NEW_DERIVED, "viva_sync.counts", NULL, NULL, NULL},
    {"viva.walk", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"viva.config", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"outside.venue", DUMP_NEW_DERIVED, "outside_venue.counts", NULL, NULL, NULL},
    {"outside.money", DUMP_NEW_DERIVED, "outside_money.counts", NULL, NULL, NULL},
    {"outside.status", DUMP_NEW_STARTING_EMPTY, NULL, NULL, NULL, NULL},
    {"mix.book", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/mix_sales:mix_sales_fold_test"},
    {"mix.tally", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/tally:tally_test"},
    {"mix.sold", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/mix_sold:mix_sold_book_test"},
    {"recipes.book", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/recipes/recipes_keep:recipes_keep_test"},
    {"recipes.sold", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/recipes/recipes_sold:recipes_sold_test"},
    {"recipes.drained", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/recipes/recipes_drained:recipes_drained_test"},
    {"supply.book", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/supply/supply_keep:supply_keep_test"},
    {"supply.staff", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/supply/supply_staff:supply_staff_test"},
    {"supply.nights", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/supply/supply_nights:supply_nights_test"},
    {"knowhow.tally", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/knowhow/knowhow_tally:knowhow_tally_test"},
    {"mix.backfill", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/mix_backfill:mix_backfill_book_test"},
    {"knowhow.book", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/knowhow/knowhow_keep:knowhow_keep_test"},
    {"knowhow.text", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/knowhow/knowhow_keep:knowhow_keep_test"},
    {"knowhow.receipts", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/knowhow/knowhow_keep:knowhow_keep_marks_test"},
    {"house.roles", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/shared/house_roles:house_roles_test"},
    {"mix.entries", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/mix_attend:mix_attend_set_test"},
    {"cases.book", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_keep:cases_keep_grants_test"},
    {"cases.text", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_keep:cases_keep_test"},
    {"mix.schemes", DUMP_NEW_NEW_ONLY, NULL, NULL, "trade", "//systems/trade/mix/mix_scheme:mix_scheme_book_test"},
    {"knowhow.unstored", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/knowhow/knowhow_store:knowhow_store_test"},
    {"cases.people", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_file:cases_file_people_test"},
    {"cases.entries", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_file:cases_file_actions_test"},
    {"cases.actions", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_file:cases_file_actions_test"},
    {"cases.due", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_due:cases_due_test"},
    {"cases.audit", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_audit:cases_audit_test"},
    {"cases.media", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_media:cases_media_book_test"},
    {"cases.desk", DUMP_NEW_NEW_ONLY, NULL, NULL, "house", "//systems/house/cases/cases_gate:cases_gate_upload_test"},
    {"posting.content", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/shared/posting_content:posting_content_test"},
    {"editorial.posts", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/editorial/posts:posts_transition_test"},
    {"editorial.publications", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/editorial/publications:publications_transition_test"},
    {"editorial.pub_marks", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/editorial/pub_marks:pub_marks_fold_test"},
    {"editorial.schedule", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/editorial/schedule:schedule_due_test"},
    {"editorial.rules", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/editorial/editorial_rules:rules_time_test"},
    {"editorial.drafting", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/editorial/drafting:drafting_route_test"},
    {"editorial.posting_access", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/editorial/posting_ask:posting_ask_access_test"},
    {"editorial.posting_alerts", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/editorial/posting_alerts:posting_alerts_raise_test"},
    {"editorial.setup_owners", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/editorial/posting_setup:posting_setup_access_test"},
    {"channels.sync", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/channels/chan_sync:chan_sync_flow_test"},
    {"channels.watch", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/channels/chan_watch:chan_watch_schedule_test"},
    {"channels.setup_owners", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/channels/chan_setup:chan_setup_access_test"},
    {"channels.telegram_parse", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/channels/telegram:telegram_request_build_test"},
    {"channels.viber_parse", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/channels/viber:viber_request_build_test"},
    {"channels.facebook_book", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/channels/facebook:facebook_request_test"},
    {"channels.instagram_calls", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/channels/instagram:instagram_request_test"},
    {"channels.gbp_calls", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/channels/gbp:gbp_request_build_test"},
    {"assist.desk_jobs", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/assist/desk_jobs:desk_jobs_claim_test"},
    {"assist.manual", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/assist/manual:manual_open_test"},
    {"assist.manual_ask", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/assist/manual_ask:manual_ask_access_test"},
    {"assist.desk_ask", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting", "//systems/posting/assist/desk_ask:desk_ask_access_test"},
    {"assist.setup_owners", DUMP_NEW_NEW_ONLY, NULL, NULL, "posting",
     "//systems/posting/assist/desk_setup:desk_setup_access_test"},
};

const size_t dump_new_row_count = sizeof dump_new_rows / sizeof dump_new_rows[0];

const dump_new_row *dump_new_row_of(const char *selector) {
    if (selector == NULL) return NULL;
    for (size_t index = 0; index < dump_new_row_count; index++) {
        if (strcmp(dump_new_rows[index].name, selector) == 0) return &dump_new_rows[index];
    }
    return NULL;
}

const char *const dump_new_no_old_keys[] = {
    "labour.raised",       "labour.counts",     "money.venue_night",
    "money.venue_hour",    "money.venue_device", "money.venue_counts",
    "front.person",        "front.people_counts",
    "payreq.raised",       "payreq.counts",      "watch.raised",
    "watch.counts",        "monthcheck.raised",  "monthcheck.counts", "monthchange.raised", "monthchange.counts",
    "money_venue.event",   "money_venue.person", "money_venue.counts",
    "viva_sync.raised",    "viva_sync.counts",   "outside_venue.event",
    "outside_venue.series", "outside_venue.record", "outside_venue.change",
    "outside_venue.counts", "outside_money.item", "outside_money.group",
    "outside_money.category", "outside_money.change", "outside_money.receipt",
    "outside_money.sales_night", "outside_money.card_night", "outside_money.wallet",
    "outside_money.counts", "d1_seen.counts", "calendar_content.entry", "calendar_content.counts",
};

const size_t dump_new_no_old_key_count = sizeof dump_new_no_old_keys / sizeof dump_new_no_old_keys[0];

bool dump_new_has_no_old_line(const char *line) {
    size_t length = 0;
    if (line == NULL) return false;
    while (line[length] != '\0' && line[length] != ' ') length++;
    for (size_t index = 0; index < dump_new_no_old_key_count; index++) {
        const char *key = dump_new_no_old_keys[index];
        if (strlen(key) == length && memcmp(key, line, length) == 0) return true;
    }
    return false;
}
