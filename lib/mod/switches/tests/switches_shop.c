#include <stddef.h>
#include <string.h>

#include "lib/mod/switches/catalog/switches_book.h"
#include "lib/mod/switches/tests/switches_shop.h"

static const ev_field ordered_fields[] = {
    {.name = "customer", .scalar = EV_U64, .offset = offsetof(switches_shop_ordered, customer), .count = 1},
    {.name = "country", .scalar = EV_U64, .offset = offsetof(switches_shop_ordered, country), .count = 1},
};
static const ev_field priced_fields[] = {
    {.name = "order", .scalar = EV_U64, .offset = offsetof(switches_shop_priced, order), .count = 1},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(switches_shop_priced, cents), .count = 1},
    {.name = "less", .scalar = EV_U32, .offset = offsetof(switches_shop_priced, less), .count = 1},
};
static const ev_field paid_fields[] = {
    {.name = "order", .scalar = EV_U64, .offset = offsetof(switches_shop_paid, order), .count = 1},
};
static const ev_field charged_fields[] = {
    {.name = "order", .scalar = EV_U64, .offset = offsetof(switches_shop_charged, order), .count = 1},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(switches_shop_charged, cents), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(switches_shop_charged, reserved), .count = 1},
};

static const ev_entry ordered_entry = {.name = "shop.ordered", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(switches_shop_ordered), .fields = ordered_fields, .field_count = 2};
static const ev_entry priced_entry = {.name = "shop.priced", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(switches_shop_priced), .fields = priced_fields, .field_count = 3};
static const ev_entry paid_entry = {.name = "shop.paid", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(switches_shop_paid), .fields = paid_fields, .field_count = 1};
static const ev_entry charged_entry = {.name = "shop.charged", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(switches_shop_charged), .fields = charged_fields, .field_count = 3};

static const ev_entry *const shop_entries[] = {&switches_declared_entry, &switches_set_entry, &ordered_entry,
                                               &priced_entry, &paid_entry, &charged_entry};
static const ev_catalog *const shop_libraries[] = {&switches_library};
const ev_catalog switches_shop_catalog = {.name = "demo.shop", .scope = 1, .entries = shop_entries, .entry_count = 6,
                                          .libraries = shop_libraries, .library_count = 1};

static bool leak_planted;

void switches_shop_plant_leak(bool planted) {
    leak_planted = planted;
}

static void on_ordered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const switches_book *book = ev_view_state(view, 0, sizeof *book);
    switches_shop_ordered event;
    switches_shop_priced priced = {.order = head->seq, .cents = SWITCHES_SHOP_PRICE};
    relroute_known known = {0};
    unsigned char *place = ev_reserve(out, SWITCHES_SHOP_PRICED, sizeof priced);
    memcpy(&event, payload, sizeof event);
    if (book == NULL || place == NULL) return;
    known.customer = event.customer;
    known.properties[SWITCHES_SHOP_COUNTRY] = event.country;
    if (switches_on(book, core_str_from_cstr("cheaper_tea"), &known)) priced.cents = SWITCHES_SHOP_LESS;
    if (leak_planted || priced.cents != SWITCHES_SHOP_PRICE) priced.less = SWITCHES_SHOP_PRICE - SWITCHES_SHOP_LESS;
    memcpy(place, &priced, sizeof priced);
    ev_commit(out);
}

static void on_paid(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const switches_shop_state *state = ev_view_state(view, 1, sizeof *state);
    switches_shop_paid event;
    switches_shop_charged charged = {0};
    unsigned char *place = ev_reserve(out, SWITCHES_SHOP_CHARGED, sizeof charged);
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (state == NULL || place == NULL) return;
    charged.order = event.order;
    charged.cents = state->orders[event.order % SWITCHES_SHOP_ORDERS].cents;
    memcpy(place, &charged, sizeof charged);
    ev_commit(out);
}

static void fold_priced(void *state, const ev_head *head, const unsigned char *payload) {
    switches_shop_state *shop = state;
    switches_shop_priced event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    shop->orders[event.order % SWITCHES_SHOP_ORDERS] = event;
}

static const ev_emit ordered_emits[] = {{.kind = SWITCHES_SHOP_PRICED, .most = 1, .entry = &priced_entry}};
static const ev_emit paid_emits[] = {{.kind = SWITCHES_SHOP_CHARGED, .most = 1, .entry = &charged_entry}};
static const ev_handler shop_handlers[] = {
    {.kind = SWITCHES_SHOP_ORDERED, .least = sizeof(switches_shop_ordered), .entry = &ordered_entry, .handle = on_ordered,
     .emits = ordered_emits, .emit_count = 1},
    {.kind = SWITCHES_SHOP_PAID, .least = sizeof(switches_shop_paid), .entry = &paid_entry, .handle = on_paid,
     .emits = paid_emits, .emit_count = 1},
};
static const ev_fold shop_folds[] = {
    {.kind = SWITCHES_SHOP_PRICED, .least = sizeof(switches_shop_priced), .entry = &priced_entry, .fold = fold_priced}};
static const ev_selector shop_selectors[] = {
    {.name = "shop.orders", .bytes = sizeof(switches_shop_state), .folds = shop_folds, .fold_count = 1}};
static const ev_read shop_reads[] = {{.selector = "switches.book", .bytes = sizeof(switches_book)},
                                     {.selector = "shop.orders", .bytes = sizeof(switches_shop_state)}};
const ev_module switches_shop_module = {.name = "shop.till", .handlers = shop_handlers, .handler_count = 2,
                                        .reads = shop_reads, .read_count = 2, .selectors = shop_selectors,
                                        .selector_count = 1, .state_bytes = sizeof(switches_shop_state)};
