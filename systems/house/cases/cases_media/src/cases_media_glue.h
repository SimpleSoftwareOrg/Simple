#ifndef SYSTEMS_HOUSE_CASES_CASES_MEDIA_SRC_CASES_MEDIA_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_MEDIA_SRC_CASES_MEDIA_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_media/cases_media.h"

void cases_media_book_on_media_set(cases_media_book *state, const ev_head *head, const cases_media_set *event, ev_bytes tail);
void cases_media_book_on_erased(cases_media_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail);
void cases_media_desk_on_started(cases_media_desk *state, const ev_head *head, const ev_started *event);
void cases_media_desk_on_upload_opened(cases_media_desk *state, const ev_head *head, const cases_upload_opened *event);
void cases_media_desk_on_media_set(cases_media_desk *state, const ev_head *head, const cases_media_set *event, ev_bytes tail);
void cases_media_desk_on_media_seen(cases_media_desk *state, const ev_head *head, const cases_media_seen *event);
void cases_media_desk_on_upload_sent(cases_media_desk *state, const ev_head *head, const upload_sent *event);
void cases_media_desk_on_upload_revoked(cases_media_desk *state, const ev_head *head, const upload_revoked *event);
void cases_media_book_on_media_removed(cases_media_book *state, const ev_head *head, const cases_media_removed *event);
void cases_media_desk_on_article_upload(cases_media_desk *state, const ev_head *head, const cases_article_upload *event);

uint32_t cases_media_bucket(const uint8_t hash[CASES_HASH_BYTES]);
uint32_t cases_media_bounded(uint32_t count, uint32_t most);

#endif
