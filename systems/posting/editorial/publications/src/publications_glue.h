#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_SRC_PUBLICATIONS_GLUE_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_SRC_PUBLICATIONS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/publications/publications.h"

enum { PUBLICATIONS_NO_SLOT = 0xFFFF };

bool publications_all_zero(const void *bytes, size_t count);
uint32_t publications_safe_count(const publications_book *book);
bool publications_slot_valid(const publications_book *book, size_t slot);
uint32_t publications_find_slot(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool publications_index_insert(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot);
bool publications_key_matches(const editorial_pub_due *event, uint8_t out_key[EDITORIAL_ID_BYTES]);

publications_reason publications_check_due_fields(const editorial_pub_due *event);
publications_reason publications_check_flight_fields(const editorial_pub_in_flight *event);
publications_reason publications_check_live_fields(const editorial_pub_live *event, uint32_t tail_bytes);
publications_reason publications_check_failed_fields(const editorial_pub_failed *event, uint32_t tail_bytes);
publications_reason publications_check_unknown_fields(const editorial_pub_unknown *event);
publications_reason publications_check_wait_fields(const editorial_pub_waits_person *event, uint32_t tail_bytes);

void publications_book_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void publications_book_on_pub_in_flight(void *state, const ev_head *head, const editorial_pub_in_flight *event);
void publications_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);
void publications_book_on_pub_failed(void *state, const ev_head *head, const editorial_pub_failed *event, ev_bytes tail);
void publications_book_on_pub_unknown(void *state, const ev_head *head, const editorial_pub_unknown *event);
void publications_book_on_pub_waits_person(void *state, const ev_head *head,
                                           const editorial_pub_waits_person *event, ev_bytes tail);
void publications_book_on_rejected(void *state, const ev_head *head, const editorial_rejected *event);
void publications_book_on_channel_set(void *state, const ev_head *head, const editorial_channel_set *event);
void publications_book_on_channel_desc(void *state, const ev_head *head, const editorial_channel_desc *event);

#endif
