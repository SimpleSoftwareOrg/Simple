#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"

static const uint16_t hear_wakes[FOLLOW_CLOCKS] = {EDITORIAL_CLOCK_WAKE, CHANNELS_CLOCK_WAKE, ASSIST_CLOCK_WAKE};

static void name_id(char hex[FOLLOW_HEX], const uint8_t bytes[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3, "%02x", bytes[index]);
}

static void hear_wake(const rawfile_record *record) {
    follow_world *world = follow_now();
    const uint32_t now_s = approval_kit_bench()->tick_at_s;
    uint32_t from_s;
    clock_wake wake;
    if (record->head.len != sizeof wake) return;
    memcpy(&wake, record->payload, sizeof wake);
    from_s = wake.from_s != 0 && wake.from_s <= now_s ? wake.from_s : now_s;
    for (uint32_t clock = 0; clock < FOLLOW_CLOCKS; clock++) {
        const uint32_t at_s = from_s + (wake.after_s > 0 ? wake.after_s : 1u);
        if (record->head.kind == hear_wakes[clock] && at_s < world->wake_at_s[clock]) world->wake_at_s[clock] = at_s;
    }
}

static void hear_draft(const rawfile_record *record) {
    follow_world *world = follow_now();
    editorial_post_drafted draft;
    follow_text text;
    if (record->head.len < sizeof draft) return;
    memcpy(&draft, record->payload, sizeof draft);
    text = follow_read_text((const char *)record->payload + sizeof draft, posting_kit_u32(record->head.len - sizeof draft));
    name_id(world->post, draft.post_id);
    follow_tell("drafted: revision, night", draft.revision, text.night);
    if (draft.origin != EDITORIAL_ORIGIN_PERSON && world->has_draft != 0 && world->draft.own != 0) {
        follow_break(FOLLOW_RULE_PERSON_OVERWRITTEN, "a text of the machine replaces the text of a person");
    }
    world->draft = text;
    world->has_draft = 1;
}

static void hear_started(const rawfile_record *record) {
    follow_world *world = follow_now();
    channels_started started;
    if (record->head.len != sizeof started) return;
    memcpy(&started, record->payload, sizeof started);
    world->started = (follow_call){.operation = started.operation, .is_out = 1, .is_wished_gone = world->is_withdrawn,
                                    .rights = world->flags, .is_by_hand = world->is_by_hand};
    name_id(world->started.pub, started.pub_id);
}

static void hear_request(const rawfile_record *record) {
    follow_world *world = follow_now();
    follow_call *call;
    if (world->call_count >= FOLLOW_CALLS) return;
    call = &world->calls[world->call_count];
    *call = world->started;
    follow_read_request(call, (const char *)record->payload, record->head.len);
    world->call_count++;
    follow_tell("a call leaves: operation, message", call->operation, call->number);
    if (call->carries.own != 0) call->carries.night = world->approved.night;
    world->turn++;
    call->left_at = world->turn;
    follow_judge_leaving(call);
}

static void hear_alert(const rawfile_record *record) {
    editorial_pub_follow_alert alert;
    if (record->head.len != sizeof alert) return;
    memcpy(&alert, record->payload, sizeof alert);
    follow_tell("alert: reason, revision", alert.reason, alert.revision);
}

static void hear_closed(const rawfile_record *record) {
    editorial_pub_follow_closed closed;
    char pub[FOLLOW_HEX];
    const follow_call *call;
    const follow_message *message;
    if (record->head.len != sizeof closed) return;
    memcpy(&closed, record->payload, sizeof closed);
    name_id(pub, closed.pub_id);
    follow_tell("closed: reason", closed.reason, 0);
    call = follow_call_of(pub);
    message = call == NULL ? NULL : follow_message_of(call->number);
    if (closed.reason != EDITORIAL_FOLLOW_CLOSED_WITHDRAWN || message == NULL || message->is_online == 0) return;
    follow_break(FOLLOW_RULE_UNTRUE_WORD, "a message is noted as gone and it is online");
}

static void hear_one(const rawfile_record *record) {
    if (record->head.kind == EDITORIAL_POST_DRAFTED) hear_draft(record);
    if (record->head.kind == CHANNELS_STARTED) hear_started(record);
    if (record->head.kind == CHANNELS_OUTCALL_REQUEST) hear_request(record);
    if (record->head.kind == EDITORIAL_PUB_FOLLOW_ALERT) hear_alert(record);
    if (record->head.kind == EDITORIAL_PUB_FOLLOW_CLOSED) hear_closed(record);
    if (record->head.kind == EDITORIAL_PUB_ATTENTION_NEEDED) follow_tell("attention", 0, 0);
    if (record->head.kind == EDITORIAL_POST_STALE) follow_tell("stale", 0, 0);
    if (record->head.kind == EDITORIAL_POST_WITHDRAWN) follow_tell("withdrawn", 0, 0);
    hear_wake(record);
}

void follow_hear(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    follow_world *world = follow_now();
    rawfile_record record;
    while (world->read_to < area->used && rawfile_parse(area->bytes + world->read_to, area->used - world->read_to, world->read_to, &record)) {
        hear_one(&record);
        world->read_to += record.size;
    }
}
