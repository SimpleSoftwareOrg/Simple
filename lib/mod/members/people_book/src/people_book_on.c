#include <stddef.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

typedef struct desk {
    people_lists lists;
    const people_agreed *agreed;
    const people_run *run;
    people_book_scratch *room;
} desk;

static people_book_scratch *room_of(ev_out *out) {
    uint32_t bytes = 0;
    people_book_scratch *room = ev_scratch(out, &bytes);
    return bytes < sizeof *room ? NULL : room;
}

static bool sit_down(const ev_view *view, ev_out *out, desk *own) {
    own->agreed = people_book_read_agreed(view);
    own->run = people_book_read_run(view);
    own->room = room_of(out);
    return people_read_lists(view, &own->lists) && own->agreed != NULL && own->run != NULL && own->room != NULL;
}

static bool say_removed(ev_out *out, uint32_t person) {
    people_person_removed removed = {.person = person, .by_person = person, .why = PEOPLE_TAKEN_OUT};
    return people_book_emit_person_removed(out, &removed);
}

static void say_news(const desk *own, const people_person *row, bool is_owner, ev_out *out) {
    people_news news = {.conn = people_news_conn(own->run), .is_owner = is_owner ? CALLER_IS_OWNER : CALLER_IS_NO_OWNER};
    if (news.conn != 0u) (void)people_say_known(out, row, &news);
}

void people_book_on_owners_set(const ev_view *view, const ev_head *head, const people_owners_set *event, ev_out *out) {
    ev_bytes tail = {.bytes = NULL};
    people_owners owners;
    people_run run;
    people_open open;
    desk own;
    if (!sit_down(view, out, &own)) return;
    tail.bytes = ev_view_tail(view, &tail.len);
    people_owners_take(&owners, event, tail);
    run = *own.run;
    people_book_run_on_owners_set(&run, head, event, tail);
    run.told = people_tell(own.lists.members, &owners, &run, out);
    open = (people_open){own.lists.members, own.lists.invites, own.agreed, &run};
    clockwake_after_step(out, PEOPLE_BOOK_SLOT_WAKE, people_book_need(&open, head->time_us), run.wake_s);
}

static bool touch_was_agreed(const desk *own, const people_owner_accepted *event) {
    const people_yes *yes = people_yes_for(own->agreed, event->act, ACTS_NEW_OWNER);
    return event->how != PEOPLE_BY_TOUCH || (yes != NULL && yes->accepted.whose == event->person);
}

void people_book_on_owner_accepted(const ev_view *view, const ev_head *head, const people_owner_accepted *event, ev_out *out) {
    desk own;
    (void)head;
    if (!sit_down(view, out, &own) || !people_acceptance_counts(own.lists.members, event)) return;
    if (people_may_own(&own.lists, event->person, event->how) != PEOPLE_ALLOWED || !touch_was_agreed(&own, event)) {
        (void)say_removed(out, event->person);
        return;
    }
    if (event->person <= own.run->told) say_news(&own, people_person_of(own.lists.members, event->person), true, out);
}

void people_book_on_person_added(const ev_view *view, const ev_head *head, const people_person_added *event, ev_out *out) {
    people_text text = {.address_bytes = event->address_bytes, .name_bytes = event->name_bytes};
    people_invite_ended used = {.invite = event->invite, .how = PEOPLE_INVITE_USED};
    desk own;
    text.bytes = ev_view_tail(view, &text.length);
    if (!sit_down(view, out, &own) || !people_text_fits(&text)) return;
    if (people_room_for(own.lists.members, event) != PEOPLE_ALLOWED) return;
    if (people_may_come(&own.lists, event, head->time_us) != PEOPLE_ALLOWED) {
        (void)say_removed(out, event->person);
        return;
    }
    if (event->invite != 0u && !people_book_emit_invite_ended(out, &used)) return;
    if (!people_all_told(own.lists.members, own.run)) return;
    people_write_person(&own.room->row, event, &text);
    say_news(&own, &own.room->row, false, out);
}

static bool leave_teams(const people_teams *teams, const people_person_removed *event, ev_out *out) {
    people_team_left left = {.person = event->person, .by_person = event->by_person, .why = PEOPLE_TEAM_REMOVED};
    for (uint32_t index = 0; index < people_team_rows_held(teams); index++) {
        if (teams->rows[index].person != event->person) continue;
        left.project = teams->rows[index].project;
        if (!people_book_emit_team_left(out, &left)) return false;
    }
    return true;
}

static bool end_invites_of(const people_lists *lists, const ev_head *head, const people_person_removed *event, ev_out *out) {
    const people_person *gone = people_person_of(lists->members, event->person);
    people_address address = {gone->address_digest, gone->digest_key};
    bool taken_back = people_takes_back(gone, head, event);
    people_invite_ended ended = {.by_person = event->by_person, .how = PEOPLE_INVITE_WITHDRAWN};
    for (uint32_t index = 0; index < people_invites_held(lists->invites); index++) {
        const people_invite *row = &lists->invites->rows[index];
        bool made = row->by_person == event->person;
        bool same = people_address_same((people_address){row->address_digest, row->digest_key}, address);
        if (!made && (!same || taken_back)) continue;
        ended.invite = row->invite;
        ended.why = made ? PEOPLE_INVITE_INVITER_GONE : PEOPLE_INVITE_BY_HAND;
        if (!people_book_emit_invite_ended(out, &ended)) return false;
    }
    return true;
}

void people_book_on_person_removed(const ev_view *view, const ev_head *head, const people_person_removed *event, ev_out *out) {
    caller_gone gone = {.person = event->person};
    people_lists lists;
    if (!people_read_lists(view, &lists) || !people_removal_counts(lists.members, head, event)) return;
    if (!leave_teams(lists.teams, event, out) || !end_invites_of(&lists, head, event, out)) return;
    people_book_emit_gone(out, &gone);
}

void people_book_on_team_joined(const ev_view *view, const ev_head *head, const people_team_joined *event, ev_out *out) {
    people_team_left left = {
        .person = event->person, .project = event->project, .by_person = event->person, .why = PEOPLE_TEAM_TAKEN_OUT};
    const people_yes *yes;
    desk own;
    (void)head;
    if (!sit_down(view, out, &own) || people_team_row_of(own.lists.teams, event->person, event->project) != NULL) return;
    yes = people_yes_for(own.agreed, event->act, ACTS_INTO_TEAM);
    if (yes != NULL && yes->accepted.reference == ((uint64_t)event->project << CORE_BITS_OF_32 | event->person) &&
        people_may_join(&own.lists, event->person, event->project) == PEOPLE_ALLOWED) return;
    (void)people_book_emit_team_left(out, &left);
}

static bool end_replaced(const people_invites *invites, const people_invite_made *event, int64_t now_us, ev_out *out) {
    people_address address = {event->address_digest, event->digest_key};
    for (uint32_t index = 0; index < people_invites_held(invites); index++) {
        const people_invite *row = &invites->rows[index];
        people_invite_ended ended = {.invite = row->invite, .how = PEOPLE_INVITE_LATE};
        if (people_invite_good(row, now_us)) {
            if (!people_address_same((people_address){row->address_digest, row->digest_key}, address)) continue;
            ended = (people_invite_ended){.invite = row->invite, .by_person = event->by_person,
                                          .how = PEOPLE_INVITE_WITHDRAWN, .why = PEOPLE_INVITE_REPLACED};
        }
        if (!people_book_emit_invite_ended(out, &ended)) return false;
    }
    return true;
}

static void ask_for_clock(const desk *own, const ev_head *head, ev_out *out) {
    people_open open = {own->lists.members, &own->room->invites, &own->room->agreed, own->run};
    clockwake_after_step(out, PEOPLE_BOOK_SLOT_WAKE, people_book_need(&open, head->time_us), own->run->wake_s);
}

void people_book_on_invite_made(const ev_view *view, const ev_head *head, const people_invite_made *event, ev_out *out) {
    people_text text = {.address_bytes = event->address_bytes, .name_bytes = event->name_bytes};
    people_invite_ended refused = {.invite = event->invite, .by_person = event->by_person,
                                   .how = PEOPLE_INVITE_WITHDRAWN, .why = PEOPLE_INVITE_INVITER_GONE};
    const people_person *inviter;
    desk own;
    text.bytes = ev_view_tail(view, &text.length);
    if (!sit_down(view, out, &own) || !people_text_fits(&text)) return;
    if (people_room_for_invite(own.lists.invites, event, head->time_us) != PEOPLE_ALLOWED) return;
    if (!end_replaced(own.lists.invites, event, head->time_us, out)) return;
    own.room->invites = *own.lists.invites;
    own.room->agreed = *own.agreed;
    people_book_invites_on_made(&own.room->invites, head, event, (ev_bytes){.bytes = text.bytes, .len = text.length});
    inviter = people_person_of(own.lists.members, event->by_person);
    if (inviter == NULL || inviter->owner == 0u) {
        if (!people_book_emit_invite_ended(out, &refused)) return;
        people_book_invites_on_ended(&own.room->invites, head, &refused);
    }
    ask_for_clock(&own, head, out);
}

void people_book_on_person_sealed(const ev_view *view, const ev_head *head, const people_person_sealed *event, ev_out *out) {
    people_text text = {.address_bytes = event->address_bytes, .name_bytes = event->name_bytes};
    const people_person *before;
    desk own;
    (void)head;
    text.bytes = ev_view_tail(view, &text.length);
    if (!sit_down(view, out, &own) || !people_text_fits(&text) || event->person > own.run->told) return;
    before = people_person_of(own.lists.members, event->person);
    if (before == NULL || people_may_seal(own.lists.members, event) != PEOPLE_ALLOWED) return;
    own.room->row = *before;
    people_reseal_person(&own.room->row, event, &text);
    say_news(&own, &own.room->row, before->owner != 0u, out);
}

void people_book_on_invite_sealed(const ev_view *view, const ev_head *head, const people_invite_sealed *event, ev_out *out) {
    people_text text = {.address_bytes = event->address_bytes, .name_bytes = event->name_bytes};
    people_invite_ended refused = {.invite = event->invite, .by_person = event->by_person,
                                   .how = PEOPLE_INVITE_WITHDRAWN, .why = PEOPLE_INVITE_BY_HAND};
    people_lists lists;
    (void)head;
    text.bytes = ev_view_tail(view, &text.length);
    if (!people_read_lists(view, &lists) || !people_text_fits(&text)) return;
    if (people_may_seal_invite(&lists, event) == PEOPLE_NOT_AN_OWNER) (void)people_book_emit_invite_ended(out, &refused);
}

void people_book_on_act_accepted(const ev_view *view, const ev_head *head, const acts_accepted *event, ev_out *out) {
    acts_ended failed = {.act = event->act, .reference = event->reference, .how = ACTS_FAILED, .asking_part = event->asking_part};
    const people_person *agreer;
    desk own;
    if (!sit_down(view, out, &own)) return;
    own.room->invites = *own.lists.invites;
    own.room->agreed = *own.agreed;
    people_book_agreed_on_accepted(&own.room->agreed, head, event);
    if (own.room->agreed.count == own.agreed->count) return;
    agreer = people_person_of(own.lists.members, event->person);
    if (agreer == NULL || agreer->owner == 0u) {
        if (!people_book_emit_act_ended(out, &failed)) return;
        people_book_agreed_on_ended(&own.room->agreed, head, &failed);
    }
    ask_for_clock(&own, head, out);
}

static bool end_late(people_invites *after, const ev_head *head, ev_out *out) {
    uint32_t place = 0;
    while (ev_time_known(head) && place < people_invites_held(after)) {
        people_invite_ended ended = {.invite = after->rows[place].invite, .how = PEOPLE_INVITE_LATE};
        if (people_invite_good(&after->rows[place], head->time_us)) {
            place++;
            continue;
        }
        if (!people_book_emit_invite_ended(out, &ended)) return false;
        people_book_invites_on_ended(after, head, &ended);
    }
    return true;
}

void people_book_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    people_open open;
    people_run run;
    desk own;
    if (!sit_down(view, out, &own)) return;
    own.room->invites = *own.lists.invites;
    own.room->agreed = *own.agreed;
    run = *own.run;
    if (!end_late(&own.room->invites, head, out)) return;
    run.told = people_tell(own.lists.members, own.lists.owners, &run, out);
    if (run.heard != 0u) (void)people_do_one(&own.lists, &own.room->agreed, head, out);
    people_book_agreed_on_tick(&own.room->agreed, head, event);
    open = (people_open){own.lists.members, &own.room->invites, &own.room->agreed, &run};
    clockwake_after_tick(out, PEOPLE_BOOK_SLOT_WAKE, people_book_need(&open, head->time_us), event);
}
