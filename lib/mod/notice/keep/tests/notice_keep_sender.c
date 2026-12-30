#include "lib/mod/notice/keep/tests/notice_keep_sender.h"
#include "lib/sim/testfit/testfit.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { SLOT_MANY = EV_SCOPE_SLOT * EV_SCOPE_KINDS, SLOT_RAISE, SLOT_OVER };

notice_keep_say notice_keep_sent[NOTICE_KEEP_SENT_MOST];
bool notice_keep_breaks;

static const ev_field many_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(notice_keep_many, count), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(notice_keep_many, reserved), .count = 1},
};

const ev_entry notice_keep_many_entry = {.name = "work.many", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(notice_keep_many), .fields = many_fields, .field_count = 2};

static uint32_t part_write(unsigned char *bytes, const char *text) {
    uint32_t length = testfit_u32(strlen(text));
    memcpy(bytes, text, length);
    return length;
}

uint32_t notice_keep_say_write(const notice_keep_say *say, unsigned char *bytes) {
    uint32_t used = sizeof say->raise;
    if (say->ends) {
        memcpy(bytes, &say->over, sizeof say->over);
        return sizeof say->over;
    }
    memcpy(bytes, &say->raise, sizeof say->raise);
    used += part_write(bytes + used, say->title);
    used += part_write(bytes + used, say->words);
    return used + part_write(bytes + used, say->choices);
}

static uint32_t say_length(const notice_keep_say *say) {
    if (say->ends) return sizeof say->over;
    return testfit_u32(sizeof say->raise + strlen(say->title) + strlen(say->words) + strlen(say->choices));
}

static void send_from(uint32_t first, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notice_keep_many many;
    (void)head;
    memcpy(&many, payload, sizeof many);
    for (uint32_t index = first; index < many.count && index < first + NOTICE_KEEP_SENDER_SHARE; index++) {
        const notice_keep_say *say = &notice_keep_sent[index];
        unsigned char *place = ev_reserve(out, say->ends ? SLOT_OVER : SLOT_RAISE, say_length(say));
        if (place == NULL) return;
        if (notice_keep_say_write(say, place) != say_length(say)) abort();
        ev_commit(out);
    }
}

static void send_first(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    send_from(0, head, payload, out);
}

static void send_second(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    send_from(NOTICE_KEEP_SENDER_SHARE, head, payload, out);
}

static void break_step(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (notice_keep_breaks && ev_reserve(out, SLOT_MANY, sizeof(notice_keep_many)) != NULL) abort();
}

static const ev_entry *const sender_slots[] = {&notice_keep_many_entry, &notice_raise_entry, &notice_over_entry};

static const ev_emit sender_emits[] = {
    {.kind = SLOT_RAISE, .most = NOTICE_KEEP_SENDER_MOST, .entry = &notice_raise_entry},
    {.kind = SLOT_OVER, .most = NOTICE_KEEP_SENDER_MOST, .entry = &notice_over_entry},
};

static const ev_handler first_handlers[] = {{.kind = SLOT_MANY, .least = sizeof(notice_keep_many), .entry = &notice_keep_many_entry,
                                             .handle = send_first, .emits = sender_emits, .emit_count = 2}};
static const ev_handler second_handlers[] = {
    {.kind = SLOT_MANY, .least = sizeof(notice_keep_many), .entry = &notice_keep_many_entry, .handle = send_second,
     .emits = sender_emits, .emit_count = 2},
    {.kind = SLOT_RAISE, .least = sizeof(notice_raise), .entry = &notice_raise_entry, .handle = break_step},
    {.kind = SLOT_OVER, .least = sizeof(notice_over), .entry = &notice_over_entry, .handle = break_step},
};

const ev_module notice_keep_first_sender = {
    .name = "work.first", .handlers = first_handlers, .handler_count = 1, .slots = sender_slots, .slot_count = 3};
const ev_module notice_keep_second_sender = {
    .name = "work.second", .handlers = second_handlers, .handler_count = 3, .slots = sender_slots, .slot_count = 3};
