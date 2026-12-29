#ifndef LIB_MOD_MEMBERS_PEOPLE_BOOK_SRC_PEOPLE_BOOK_INNER_H
#define LIB_MOD_MEMBERS_PEOPLE_BOOK_SRC_PEOPLE_BOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/members/people_book/people_book.h"

typedef struct people_text {
    const unsigned char *bytes;
    uint32_t length;
    uint16_t address_bytes;
    uint16_t name_bytes;
} people_text;

typedef struct people_news {
    uint64_t conn;
    uint32_t waiting_free;
    uint8_t is_owner;
} people_news;

__attribute__((warn_unused_result)) bool people_read_lists(const ev_view *view, people_lists *lists);

__attribute__((warn_unused_result)) bool people_text_fits(const people_text *text);
void people_text_put(char address[PEOPLE_ADDRESS_HELD_MOST], char name[PEOPLE_NAME_HELD_MOST], const people_text *text);

void people_write_person(people_person *row, const people_person_added *event, const people_text *text);
void people_reseal_person(people_person *row, const people_person_sealed *event, const people_text *text);
void people_owners_take(people_owners *owners, const people_owners_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool people_keeps_right(const people_person *row, const people_owners *owners);
__attribute__((warn_unused_result)) bool people_acceptance_counts(const people_members *members, const people_owner_accepted *event);
__attribute__((warn_unused_result)) bool people_takes_back(const people_person *row, const ev_head *head, const people_person_removed *event);
__attribute__((warn_unused_result)) bool people_removal_counts(const people_members *members, const ev_head *head, const people_person_removed *event);

__attribute__((warn_unused_result)) const people_yes *people_yes_for(const people_agreed *agreed, uint64_t act, uint16_t kind);
__attribute__((warn_unused_result)) uint32_t people_yes_held(const people_agreed *agreed);

__attribute__((warn_unused_result)) uint64_t people_news_conn(const people_run *run);
__attribute__((warn_unused_result)) bool people_all_told(const people_members *members, const people_run *run);
__attribute__((warn_unused_result)) bool people_say_known(ev_out *out, const people_person *row, const people_news *news);
__attribute__((warn_unused_result)) uint32_t people_tell(const people_members *members, const people_owners *owners, const people_run *run, ev_out *out);
__attribute__((warn_unused_result)) bool people_do_one(const people_lists *lists, people_agreed *agreed, const ev_head *head, ev_out *out);

#endif
