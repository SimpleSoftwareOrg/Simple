#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_worlds.h"
#include "ctest/ctest.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { KEY_BYTES_MAX = 16, NUMBER_KEY = 4, WALLET_KEY = 8, ID_KEY = 16 };

typedef struct states {
    const front_people_people *front_people;
    const venue_people_people *people;
    const venue_calendar_calendar *calendar;
    const venue_money_money *venue_money;
    const resv_book *reservations;
    const money_venue_venue *money_venue;
    const money_sales_shared_sales *sales;
    const money_bank_bank *bank;
    const wallet_book *wallet;
    const fiscal_book *fiscal;
    const items_menu *menu;
    const outside_venue_venue *outside_venue;
    const outside_money_money *outside_money;
} states;

typedef struct rows {
    const void *first;
    uint32_t count;
    uint32_t stride;
} rows;

typedef struct part {
    uint32_t key_at;
    uint32_t key_bytes;
    uint32_t copy_at;
    uint32_t owner_at;
    uint32_t bytes;
} part;

typedef struct copy_case {
    const char *name;
    uint32_t (*same)(void);
    uint32_t expected[CLUB_WORLDS];
} copy_case;

typedef struct count_pair {
    int64_t copy;
    int64_t owner;
} count_pair;

static const uint32_t DIFFERENT = UINT32_MAX;

static states held;

static bool hold_venue(void) {
    held.front_people = club_worlds_state("front.people", sizeof *held.front_people);
    held.people = club_worlds_state("venue.people", sizeof *held.people);
    held.calendar = club_worlds_state("venue.calendar", sizeof *held.calendar);
    held.venue_money = club_worlds_state("venue.money", sizeof *held.venue_money);
    held.reservations = club_worlds_state("reservations.book", sizeof *held.reservations);
    held.outside_venue = club_worlds_state("outside.venue", sizeof *held.outside_venue);
    return held.front_people != NULL && held.people != NULL && held.calendar != NULL && held.venue_money != NULL &&
           held.reservations != NULL && held.outside_venue != NULL;
}

static bool hold_money(void) {
    held.money_venue = club_worlds_state("money.venue", sizeof *held.money_venue);
    held.sales = club_worlds_state("money.sales_shared", sizeof *held.sales);
    held.bank = club_worlds_state("money.bank", sizeof *held.bank);
    held.wallet = club_worlds_state("bank.wallet", sizeof *held.wallet);
    held.fiscal = club_worlds_state("books.fiscal", sizeof *held.fiscal);
    held.menu = club_worlds_state("pos.menu", sizeof *held.menu);
    held.outside_money = club_worlds_state("outside.money", sizeof *held.outside_money);
    return held.money_venue != NULL && held.sales != NULL && held.bank != NULL && held.wallet != NULL && held.fiscal != NULL &&
           held.menu != NULL && held.outside_money != NULL;
}

static const unsigned char *row_of(const rows *table, uint32_t row) {
    return (const unsigned char *)table->first + (size_t)row * table->stride;
}

static bool empty(const unsigned char *key, uint32_t bytes) {
    static const unsigned char zero[KEY_BYTES_MAX];
    return memcmp(key, zero, bytes) == 0;
}

static const unsigned char *with_key(const rows *table, const part *compared, const unsigned char *key) {
    for (uint32_t row = 0; row < table->count; row++) {
        const unsigned char *found = row_of(table, row);
        if (memcmp(found + compared->key_at, key, compared->key_bytes) == 0) return found;
    }
    return NULL;
}

static uint32_t used_rows(const rows *table, const part *compared) {
    uint32_t used = 0;
    for (uint32_t row = 0; row < table->count; row++) {
        used += empty(row_of(table, row) + compared->key_at, compared->key_bytes) ? 0u : 1u;
    }
    return used;
}

static uint32_t held_by_owner(rows copy, rows owner, part compared) {
    uint32_t same = 0;
    for (uint32_t row = 0; row < copy.count; row++) {
        const unsigned char *mine = row_of(&copy, row);
        const unsigned char *theirs;
        if (empty(mine + compared.key_at, compared.key_bytes)) continue;
        theirs = with_key(&owner, &compared, mine + compared.key_at);
        if (theirs == NULL || memcmp(mine + compared.copy_at, theirs + compared.owner_at, compared.bytes) != 0) return DIFFERENT;
        same++;
    }
    return same;
}

static uint32_t same_rows(rows copy, rows owner, part compared) {
    uint32_t same = held_by_owner(copy, owner, compared);
    return same == used_rows(&owner, &compared) ? same : DIFFERENT;
}

static part whole(uint32_t key_at, uint32_t key_bytes, uint32_t bytes) {
    return (part){.key_at = key_at, .key_bytes = key_bytes, .bytes = bytes};
}

static uint32_t same_counts(const count_pair *pairs, uint32_t count) {
    for (uint32_t pair = 0; pair < count; pair++) {
        if (pairs[pair].copy != pairs[pair].owner) return DIFFERENT;
    }
    return count;
}

static rows venue_persons(void) {
    return (rows){held.people->person, PEOPLE_CAP, sizeof(venue_people_person)};
}

static uint32_t front_persons(void) {
    rows copy = {held.front_people->person, PEOPLE_CAP, sizeof(front_people_person)};
    return same_rows(copy, venue_persons(), whole(0, NUMBER_KEY, sizeof(front_people_person)));
}

static uint32_t money_persons(void) {
    rows copy = {held.money_venue->people.person, PEOPLE_CAP, sizeof(money_venue_person)};
    return same_rows(copy, venue_persons(), whole(0, NUMBER_KEY, sizeof(money_venue_person)));
}

static rows venue_events(void) {
    return (rows){held.calendar->events, VENUE_CALENDAR_EVENTS_CAP, sizeof(venue_calendar_entry)};
}

static uint32_t money_events(void) {
    rows copy = {held.money_venue->calendar.events, MONEY_VENUE_EVENTS_CAP, sizeof(money_venue_event)};
    return same_rows(copy, venue_events(), whole(0, ID_KEY, sizeof(money_venue_event)));
}

static uint32_t outside_events(void) {
    rows copy = {held.outside_venue->calendar.events, OUTSIDE_VENUE_EVENTS_CAP, sizeof(outside_venue_event)};
    return same_rows(copy, venue_events(), whole(0, ID_KEY, sizeof(outside_venue_event)));
}

static uint32_t outside_series(void) {
    rows copy = {held.outside_venue->calendar.series, OUTSIDE_VENUE_SERIES_CAP, sizeof(outside_venue_series)};
    rows owner = {held.calendar->series, VENUE_CALENDAR_SERIES_CAP, sizeof(venue_calendar_series_entry)};
    return same_rows(copy, owner, whole(0, ID_KEY, sizeof(outside_venue_series)));
}

static uint32_t outside_records(void) {
    rows copy = {held.outside_venue->reservations.records, OUTSIDE_VENUE_RECORDS_CAP, sizeof(outside_venue_record)};
    rows owner = {held.reservations->records, RESV_RECORDS_CAP, sizeof(resv_record)};
    return same_rows(copy, owner, whole(0, ID_KEY, sizeof(outside_venue_core)));
}

static uint32_t outside_entries(void) {
    rows copy = {held.outside_venue->reservations.entries, OUTSIDE_VENUE_ENTRIES_CAP, sizeof(outside_venue_entry)};
    rows owner = {held.reservations->entries, RESV_ENTRIES_CAP, sizeof(resv_entry)};
    return same_rows(copy, owner, whole(offsetof(outside_venue_request, change), NUMBER_KEY, sizeof(outside_venue_entry)));
}

static bool same_texts(const outside_venue_outbound *copy, const resv_outbound *owner, uint32_t *texts) {
    for (uint32_t field = 0; field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        if (!core_str_eq(copy->text[field], owner->text[field])) return false;
        *texts += copy->text[field].len > 0 ? 1u : 0u;
    }
    return true;
}

static uint32_t outside_texts(void) {
    uint32_t texts = 0;
    for (uint32_t entry = 0; entry < OUTSIDE_VENUE_ENTRIES_CAP; entry++) {
        uint32_t change = held.outside_venue->reservations.entries[entry].request.change;
        outside_venue_outbound copy;
        resv_outbound owner;
        if (change == 0) continue;
        if (outside_venue_outbound_of(held.outside_venue, change, &copy) != resv_outbound_of(held.reservations, change, &owner)) {
            return DIFFERENT;
        }
        if (resv_outbound_of(held.reservations, change, &owner) && !same_texts(&copy, &owner, &texts)) return DIFFERENT;
    }
    return texts;
}

static uint32_t outside_venue_numbers(void) {
    outside_venue_tally copy;
    resv_tally owner;
    outside_venue_counts(held.outside_venue, &copy);
    resv_counts(held.reservations, &owner);
    return same_counts(
        (const count_pair[]){{held.outside_venue->calendar.n_events, held.calendar->n_events},
                             {held.outside_venue->calendar.n_series, held.calendar->n_series},
                             {copy.records, owner.records},
                             {copy.waiting, owner.waiting},
                             {copy.failed, owner.failed},
                             {copy.bookings_waiting, owner.bookings_waiting},
                             {held.outside_venue->reservations.last_change, held.reservations->last_change}},
        7);
}

static uint32_t venue_hours(void) {
    rows copy = {held.venue_money->night, VENUE_MONEY_NIGHTS_CAP, sizeof(venue_money_night)};
    rows owner = {held.sales->nights, MONEY_SALES_SHARED_NIGHTS_CAP, sizeof(money_sales_shared_night)};
    part compared = {.key_bytes = NUMBER_KEY,
                     .copy_at = offsetof(venue_money_night, hours),
                     .owner_at = offsetof(money_sales_shared_night, hours),
                     .bytes = sizeof held.venue_money->night[0].hours};
    return same_rows(copy, owner, compared);
}

static uint32_t venue_sources(void) {
    rows copy = {held.venue_money->night, VENUE_MONEY_NIGHTS_CAP, sizeof(venue_money_night)};
    rows owner = {held.sales->nights, MONEY_SALES_SHARED_NIGHTS_CAP, sizeof(money_sales_shared_night)};
    part compared = {.key_bytes = NUMBER_KEY,
                     .copy_at = offsetof(venue_money_night, source),
                     .owner_at = offsetof(money_sales_shared_night, source),
                     .bytes = 1};
    return same_rows(copy, owner, compared);
}

static uint32_t venue_finals(void) {
    uint32_t finals = 0;
    for (uint32_t row = 0; row < VENUE_MONEY_NIGHTS_CAP; row++) {
        int32_t night = held.venue_money->night[row].night;
        if (night == 0) continue;
        if (venue_money_night_final(held.venue_money, night) != money_sales_shared_night_final(held.sales, night)) return DIFFERENT;
        finals += venue_money_night_final(held.venue_money, night) ? 1u : 0u;
    }
    return finals;
}

static uint32_t venue_devices(void) {
    rows copy = {held.venue_money->device, VENUE_MONEY_DEVICES_CAP, sizeof(venue_money_device)};
    rows owner = {held.fiscal->devices, FISCAL_DEVICES_CAP, sizeof(books_fiscal_device_set)};
    return same_rows(copy, owner, whole(0, 1, sizeof(venue_money_device)));
}

static rows outside_items(void) {
    return (rows){held.outside_money->pos.items, POS_ITEMS_CAP, sizeof(outside_money_item)};
}

static rows menu_items(void) {
    return (rows){held.menu->items, POS_ITEMS_CAP, sizeof(items_item)};
}

static uint32_t item_numbers(void) {
    return same_rows(outside_items(), menu_items(),
                     (part){0, NUMBER_KEY, offsetof(outside_money_item, pos_id), offsetof(items_item, pos_id), NUMBER_KEY});
}

static uint32_t item_flags(void) {
    return same_rows(outside_items(), menu_items(),
                     (part){0, NUMBER_KEY, offsetof(outside_money_item, flags), offsetof(items_item, flags), 1});
}

static uint32_t item_stock_numbers(void) {
    return same_rows(outside_items(), menu_items(),
                     (part){0, NUMBER_KEY, offsetof(outside_money_item, inv), offsetof(items_item, inv), POS_INV_BYTES});
}

static uint32_t groups(void) {
    rows copy = {held.outside_money->pos.groups, POS_GROUPS_CAP, sizeof(pos_group)};
    rows owner = {held.menu->groups, POS_GROUPS_CAP, sizeof(pos_group)};
    return same_rows(copy, owner, whole(0, NUMBER_KEY, sizeof(pos_group)));
}

static const items_category_entry *category_of(uint32_t group) {
    for (uint32_t row = 0; row < POS_GROUPS_CAP; row++) {
        if (held.menu->groups[row].group == group) return &held.menu->categories.entries[row];
    }
    return NULL;
}

static uint32_t categories(void) {
    uint32_t same = 0;
    for (uint32_t row = 0; row < POS_GROUPS_CAP; row++) {
        uint32_t group = held.outside_money->pos.groups[row].group;
        const items_category_entry *owner = group == 0 ? NULL : category_of(group);
        if (group == 0) continue;
        if (owner == NULL || memcmp(&held.outside_money->pos.categories[row], owner, sizeof *owner) != 0) return DIFFERENT;
        same++;
    }
    return same;
}

static uint32_t changes(void) {
    rows copy = {held.outside_money->pos.changes, POS_CHANGES_CAP, sizeof(outside_money_change)};
    rows owner = {held.menu->changes, POS_CHANGES_CAP, sizeof(items_change)};
    return same_rows(copy, owner, whole(0, NUMBER_KEY, sizeof(outside_money_change)));
}

static uint32_t receipts(void) {
    rows copy = {held.outside_money->sales.kept, OUTSIDE_MONEY_KEPT_CAP, sizeof(money_sales_receipt)};
    rows owner = {held.sales->kept, MONEY_SALES_SHARED_KEPT_CAP, sizeof(money_sales_shared_kept)};
    return same_rows(copy, owner, whole(0, NUMBER_KEY, sizeof(money_sales_receipt)));
}

static uint32_t sales_nights(void) {
    rows copy = {held.outside_money->sales.nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP, sizeof(int32_t)};
    rows owner = {held.sales->nights, MONEY_SALES_SHARED_NIGHTS_CAP, sizeof(money_sales_shared_night)};
    return held_by_owner(copy, owner, whole(0, NUMBER_KEY, NUMBER_KEY));
}

static uint32_t card_nights(void) {
    rows copy = {held.outside_money->card.nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP, sizeof(int32_t)};
    rows owner = {held.bank->night, MONEY_BANK_NIGHTS_CAP, sizeof(money_bank_night)};
    return same_rows(copy, owner, whole(0, NUMBER_KEY, NUMBER_KEY));
}

static uint32_t wallets(void) {
    rows copy = {held.outside_money->wallet.wallets, OUTSIDE_MONEY_WALLETS_CAP, sizeof(bank_wallet_balance)};
    rows owner = {held.wallet->wallets, WALLET_WALLETS_CAP, sizeof(bank_wallet_balance)};
    return same_rows(copy, owner, whole(0, WALLET_KEY, sizeof(bank_wallet_balance)));
}

static uint32_t outside_money_numbers(void) {
    const outside_money_money *copy = held.outside_money;
    return same_counts((const count_pair[]){{copy->pos.n_items, held.menu->n_items},
                                            {copy->pos.n_groups, held.menu->n_groups},
                                            {copy->pos.n_changes, held.menu->n_changes},
                                            {copy->pos.n_unapplied, held.menu->n_unapplied},
                                            {copy->sales.n_kept, held.sales->n_kept},
                                            {copy->sales.taken_up_to_utc, held.sales->taken_up_to_utc},
                                            {copy->card.taken_up_to_utc, held.bank->taken_up_to_utc},
                                            {copy->card.newest_utc, held.bank->newest_utc},
                                            {copy->wallet.n_wallets, held.wallet->n_wallets},
                                            {copy->wallet.newest_txn_utc, held.wallet->newest_txn_utc}},
                       10);
}

static void check_copies(ctest_t *test, const copy_case *cases, uint32_t count) {
    for (uint32_t world = 0; world < CLUB_WORLDS; world++) {
        CHECK(test, club_worlds_replay((club_world)world));
        CHECK(test, hold_venue() && hold_money());
        for (uint32_t index = 0; index < count; index++) {
            uint32_t same = cases[index].same();
            if (same != cases[index].expected[world]) {
                fprintf(stderr, "%s in %s: %d rows equal\n", cases[index].name, club_worlds_name((club_world)world), (int)same);
            }
            CHECK_EQ_U64(test, same, cases[index].expected[world]);
        }
    }
}

static void t_the_people_of_front_equal_those_of_venue(ctest_t *test) {
    static const copy_case cases[] = {{"persons", front_persons, {0, 4, 4, 4, 0}}};
    check_copies(test, cases, 1);
}

static void t_the_events_and_people_of_money_equal_those_of_venue(ctest_t *test) {
    static const copy_case cases[] = {{"persons", money_persons, {0, 4, 4, 4, 0}}, {"events", money_events, {0, 0, 4, 0, 0}}};
    check_copies(test, cases, 2);
}

static void t_the_calendar_and_reservations_of_outside_equal_those_of_venue(ctest_t *test) {
    static const copy_case cases[] = {{"events", outside_events, {0, 0, 4, 0, 0}},   {"series", outside_series, {0, 0, 2, 0, 0}},
                                      {"records", outside_records, {0, 0, 4, 0, 0}}, {"changes", outside_entries, {0, 0, 4, 0, 0}},
                                      {"texts", outside_texts, {0, 0, 1, 0, 0}},     {"counts", outside_venue_numbers, {7, 7, 7, 7, 7}}};
    check_copies(test, cases, 6);
}

static void t_the_nights_and_devices_of_venue_equal_those_of_money(ctest_t *test) {
    static const copy_case cases[] = {{"hours", venue_hours, {2, 0, 0, 0, 0}},
                                      {"sources", venue_sources, {2, 0, 0, 0, 0}},
                                      {"finals", venue_finals, {1, 0, 0, 0, 0}},
                                      {"devices", venue_devices, {1, 0, 0, 0, 0}}};
    check_copies(test, cases, 4);
}

static void t_the_menu_sales_and_bank_of_outside_equal_those_of_money(ctest_t *test) {
    static const copy_case cases[] = {{"item numbers", item_numbers, {2, 0, 0, 0, 0}},
                                      {"item flags", item_flags, {2, 0, 0, 0, 0}},
                                      {"item stock numbers", item_stock_numbers, {2, 0, 0, 0, 0}},
                                      {"groups", groups, {1, 0, 0, 0, 0}},
                                      {"categories", categories, {1, 0, 0, 0, 0}},
                                      {"changes", changes, {1, 0, 0, 0, 0}},
                                      {"receipts", receipts, {3, 0, 0, 0, 0}},
                                      {"sales nights", sales_nights, {1, 0, 0, 0, 0}},
                                      {"card nights", card_nights, {1, 0, 0, 0, 0}},
                                      {"wallets", wallets, {1, 0, 0, 0, 0}},
                                      {"counts", outside_money_numbers, {10, 10, 10, 10, 10}}};
    check_copies(test, cases, 11);
}

CTEST_SUITE("club_copies", {"the_people_of_front_equal_those_of_venue", t_the_people_of_front_equal_those_of_venue},
            {"the_events_and_people_of_money_equal_those_of_venue", t_the_events_and_people_of_money_equal_those_of_venue},
            {"the_calendar_and_reservations_of_outside_equal_those_of_venue",
             t_the_calendar_and_reservations_of_outside_equal_those_of_venue},
            {"the_nights_and_devices_of_venue_equal_those_of_money", t_the_nights_and_devices_of_venue_equal_those_of_money},
            {"the_menu_sales_and_bank_of_outside_equal_those_of_money", t_the_menu_sales_and_bank_of_outside_equal_those_of_money})
