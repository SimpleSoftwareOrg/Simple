#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_PUBLICATIONS_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_PUBLICATIONS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

typedef struct publications_state {
    publications_book book;
} publications_state;

typedef struct publications_move {
    int64_t time_us;
    uint8_t actor;
    uint8_t reserved[7];
} publications_move;

typedef struct publications_live_input {
    const editorial_pub_live *event;
    ev_bytes remote_id;
    ev_bytes url;
} publications_live_input;

typedef struct publications_failed_input {
    const editorial_pub_failed *event;
    ev_bytes error;
} publications_failed_input;

typedef struct publications_wait_input {
    const editorial_pub_waits_person *event;
    ev_bytes note;
} publications_wait_input;

typedef struct publications_desk_scratch {
    publications_emitted emitted;
    posting_desk_json_result desk_result;
    posting_desk_json_ticket tickets[POSTING_DESK_JSON_TICKETS_MAX];
    char work[POSTING_DESK_JSON_TEXT_MAX];
    char note[POSTING_DESK_JSON_NOTE_MAX];
} publications_desk_scratch;

_Static_assert(sizeof(publications_state) == PUBLICATIONS_BOOK_BYTES, "the module state is the book");
_Static_assert(PUBLICATIONS_BOOK_BYTES <= EV_MAX_STATE_BYTES, "the state fits the runtime cap");

extern const ev_module publications_module;

__attribute__((warn_unused_result)) publications_reason publications_apply_due(const publications_book *book, const publications_move *move,
                                                                               const editorial_pub_due *event, publications_emitted *out);
__attribute__((warn_unused_result)) publications_reason publications_apply_in_flight(const publications_book *book, const publications_move *move,
                                                                                     const editorial_pub_in_flight *event, publications_emitted *out);
__attribute__((warn_unused_result)) publications_reason publications_apply_live(const publications_book *book, const publications_move *move,
                                                                                const publications_live_input *input, publications_emitted *out);
__attribute__((warn_unused_result)) publications_reason publications_apply_failed(const publications_book *book, const publications_move *move,
                                                                                  const publications_failed_input *input, publications_emitted *out);
__attribute__((warn_unused_result)) publications_reason publications_apply_unknown(const publications_book *book, const publications_move *move,
                                                                                   const editorial_pub_unknown *event, publications_emitted *out);
__attribute__((warn_unused_result)) publications_reason publications_apply_waits_person(const publications_book *book, const publications_move *move,
                                                                                        const publications_wait_input *input, publications_emitted *out);

typedef struct publications_desk_sources {
    const posts_state *posts;
    const drafting_state *drafting;
    const rules_state *rules;
    char *work;
    size_t work_cap;
    posting_desk_json_ticket *tickets;
} publications_desk_sources;

__attribute__((warn_unused_result)) bool publications_check_desk_post(const publications_desk_sources *sources, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                      posting_desk_json_result *out_result, uint8_t *out_images);

#endif
