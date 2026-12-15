#include <stddef.h>
#include <string.h>

#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

static void supply_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    supply_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit supply_ask_call_asked_emits[] = {
    {.kind = SUPPLY_SUPPLIER_SET, .most = 1, .entry = &supply_supplier_set_entry},
    {.kind = SUPPLY_ARTICLE_SET, .most = 1, .entry = &supply_article_set_entry},
    {.kind = SUPPLY_PRICES_SET, .most = 1, .entry = &supply_prices_set_entry},
    {.kind = SUPPLY_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler supply_ask_handlers[] = {
    {.kind = SUPPLY_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = supply_ask_thunk_call_asked,
     .emits = supply_ask_call_asked_emits,
     .emit_count = sizeof supply_ask_call_asked_emits / sizeof supply_ask_call_asked_emits[0]},
};

static const ev_read supply_ask_reads[] = {
    {.selector = "supply.book", .bytes = sizeof(supply_book)},
};

const ev_module supply_ask_module = {
    .name = "supply.ask",
    .handlers = supply_ask_handlers,
    .handler_count = sizeof supply_ask_handlers / sizeof supply_ask_handlers[0],
    .reads = supply_ask_reads,
    .read_count = sizeof supply_ask_reads / sizeof supply_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(supply_ask_scratch),
};

unsigned char *supply_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SUPPLY_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool supply_ask_emit_supplier_set(ev_out *out, const supply_supplier_set *event) {
    unsigned char *payload = ev_reserve(out, SUPPLY_SUPPLIER_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool supply_ask_emit_article_set(ev_out *out, const supply_article_set *event) {
    unsigned char *payload = ev_reserve(out, SUPPLY_ARTICLE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *supply_ask_emit_prices_set(ev_out *out, const supply_prices_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SUPPLY_PRICES_SET, SUPPLY_ASK_PRICES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const supply_book *supply_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(supply_book));
}
