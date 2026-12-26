#include <string.h>

#include "lib/mod/caller/catalog/caller_checks.h"
#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

uint64_t people_news_conn(const people_run *run) {
    if (run->heard == 0u || run->starts > INT32_MAX) return 0;
    return run->starts << CALLER_START_PLACE;
}

bool people_all_told(const people_members *members, const people_run *run) {
    uint32_t count = people_held(members);
    return count == 0u || members->rows[count - 1u].person <= run->told;
}

static bool name_can_go(const people_person *row) {
    return row->held == PEOPLE_SEALED && row->seal_version != 0u && row->name_bytes > CALLER_SEAL_ADDS &&
           row->name_bytes <= CALLER_NAME_SEALED_MOST;
}

bool people_say_known(ev_out *out, const people_person *row, const people_news *news) {
    caller_known_sealed event = {.conn = news->conn, .person = row->person, .digest_key = row->digest_key,
                                 .key_sort = CALLER_KEY_OF_PERSON, .is_owner = news->is_owner, .waiting_free = news->waiting_free};
    unsigned char *tail;
    memcpy(event.address_digest, row->address_digest, sizeof event.address_digest);
    if (name_can_go(row)) {
        event.name_bytes = row->name_bytes;
        event.seal_version = row->seal_version;
    }
    tail = people_book_emit_known(out, &event, event.name_bytes);
    if (tail == NULL) return false;
    memcpy(tail, row->name, event.name_bytes);
    ev_commit(out);
    return true;
}

uint32_t people_tell(const people_members *members, const people_owners *owners, const people_run *run, ev_out *out) {
    people_news news = {.conn = people_news_conn(run)};
    uint32_t told = run->told;
    uint32_t said = 0;
    if (news.conn == 0u) return told;
    for (uint32_t index = 0; index < people_held(members) && said < PEOPLE_BOOK_TOLD_AT_ONCE; index++) {
        const people_person *row = &members->rows[index];
        if (row->person <= run->told) continue;
        news.is_owner = people_keeps_right(row, owners) ? CALLER_IS_OWNER : CALLER_IS_NO_OWNER;
        if (!people_say_known(out, row, &news)) return told;
        told = row->person;
        said++;
    }
    return told;
}

static bool all_can_be_compared(const people_lists *lists, uint16_t digest_key) {
    if (lists->owners->digest_key != digest_key) return false;
    for (uint32_t index = 0; index < people_held(lists->members); index++) {
        if (lists->members->rows[index].digest_key != digest_key) return false;
    }
    for (uint32_t index = 0; index < people_invites_held(lists->invites); index++) {
        if (lists->invites->rows[index].digest_key != digest_key) return false;
    }
    return true;
}

typedef struct question {
    people_address address;
    int64_t now_us;
    bool heard;
} question;

static uint8_t why_unknown(const people_lists *lists, const question *asked) {
    const people_invite *invite = people_invite_at(lists->invites, asked->address);
    bool on_list = asked->heard && people_on_the_list(lists->owners, asked->address);
    if (on_list && people_owner_count(lists->members) == 0u) return CALLER_NO_OWNER_YET;
    if (invite != NULL && people_invite_good(invite, asked->now_us)) return CALLER_INVITED;
    if (!asked->heard || !all_can_be_compared(lists, asked->address.digest_key)) return CALLER_NOT_COMPARED;
    return CALLER_NOT_ADDED;
}

static void refuse(ev_out *out, const caller_ask_sealed *event, uint8_t reason) {
    caller_refused_sealed refused = {
        .conn = event->conn, .waiting_free = event->waiting, .digest_key = event->digest_key, .reason = reason};
    memcpy(refused.address_digest, event->address_digest, sizeof refused.address_digest);
    if (caller_refused_sealed_sound(&refused)) (void)people_book_emit_refused(out, &refused);
}

void people_book_on_ask(const ev_view *view, const ev_head *head, const caller_ask_sealed *event, ev_out *out) {
    const people_run *run = people_book_read_run(view);
    question asked = {.address = {event->address_digest, event->digest_key}, .now_us = head->time_us};
    people_news news = {.conn = event->conn, .waiting_free = event->waiting};
    const people_person *row;
    people_lists lists;
    if (!people_read_lists(view, &lists) || run == NULL) return;
    if (!caller_ask_sealed_sound(event)) {
        refuse(out, event, CALLER_BAD_EMAIL);
        return;
    }
    asked.heard = run->heard != 0u;
    row = people_person_at(lists.members, asked.address);
    if (row == NULL) {
        refuse(out, event, why_unknown(&lists, &asked));
        return;
    }
    if (asked.heard) news.is_owner = row->owner != 0u ? CALLER_IS_OWNER : CALLER_IS_NO_OWNER;
    (void)people_say_known(out, row, &news);
}
