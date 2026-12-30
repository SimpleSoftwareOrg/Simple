#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"
#include "systems/posting/editorial/switch_look/switch_look.h"

static const char SWITCH_UNAVAILABLE[] = "Refused: what would go out by itself cannot be read now; nothing was changed.\n";

typedef struct switch_room {
    goes_out_facts goes;
    posting_zone_setting zone;
} switch_room;

static bool read_room(const ev_view *view, const ev_head *head, switch_room *room) {
    const publications_book *pubs = notice_setup_read_pubs(view);
    goes_out_facts *goes = &room->goes;
    goes->content = notice_setup_read_content(view);
    goes->rules = notice_setup_read_rules(view);
    goes->refuses = rules_refuse_text;
    goes->held.alerts = notice_setup_read_alerts(view);
    goes->held.follow = notice_setup_read_follow(view);
    goes->held.now_utc = ev_time_known(head) ? head->time_us / CORE_MICROS_PER_SECOND : 0;
    if (pubs == NULL || goes->content == NULL || goes->rules == NULL) return false;
    if (goes->held.alerts == NULL || goes->held.follow == NULL || goes->held.now_utc <= 0) return false;
    goes->held.channels = pubs->channels;
    goes->keys_gone = goes_out_keys_gone(goes->held.alerts);
    if (goes->content->has_zone != 0u) memcpy(&room->zone, &goes->content->zone, sizeof room->zone);
    return true;
}

static void agree(ev_out *out, const channels_switch_asked *event, const switch_list_sum *sum) {
    editorial_switch_agreed agreed = {.conn = event->conn, .person = event->person, .count = sum->count, .channel = event->channel};
    memcpy(agreed.code, sum->code, sizeof agreed.code);
    notice_setup_emit_switch_agreed(out, &agreed);
}

void notice_setup_on_switch_asked(const ev_view *view, const ev_head *head, const channels_switch_asked *event, ev_out *out) {
    uint32_t bytes = 0u;
    notice_setup_scratch *scratch = ev_scratch(out, &bytes);
    switch_room room = {0};
    switch_list_text text = {0};
    switch_list_sum sum;
    switch_look_ask ask = {.goes = &room.goes, .zone = &room.zone, .tool = "switch_set", .from = event->from,
                           .channel = event->channel, .has_code = event->has_code};
    if (scratch == NULL || bytes < sizeof *scratch || !read_room(view, head, &room)) {
        notice_setup_send(out, event->conn, core_str_from_cstr(SWITCH_UNAVAILABLE), 1u);
        return;
    }
    text.data = scratch->switch_list;
    text.cap = sizeof scratch->switch_list;
    ask.code = (core_str_t){.ptr = memcpy(scratch->text, event->code, sizeof event->code), .len = sizeof event->code};
    if (switch_look_agrees(&ask, &text, &sum)) agree(out, event, &sum);
    else notice_setup_send(out, event->conn, (core_str_t){.ptr = text.data, .len = text.used}, 1u);
}
