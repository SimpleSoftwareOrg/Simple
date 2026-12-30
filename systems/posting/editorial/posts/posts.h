#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_POSTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_POSTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { POSTS_PICTURE_STALES_MAX = 16 };

typedef struct posts_draft_req {
    editorial_post_drafted fact;
    const char *text;
    uint8_t actor;
    uint8_t corrects_live;
    uint8_t reserved[6];
} posts_draft_req;

typedef struct posts_approve_req {
    editorial_post_approved fact;
    uint16_t cut_mask;
    uint16_t used_fields;
    uint8_t has_used_fields;
    uint8_t actor;
    uint8_t again;
    uint8_t reserved[1];
} posts_approve_req;

typedef struct posts_reject_req {
    editorial_post_rejected fact;
    const char *note;
    uint8_t actor;
    uint8_t is_held_back;
    uint8_t reserved[6];
} posts_reject_req;

typedef struct posts_withdraw_req {
    editorial_post_withdrawn fact;
    const char *note;
    uint8_t actor;
    uint8_t reserved[7];
} posts_withdraw_req;

typedef struct posts_stale_req {
    editorial_post_stale fact;
    uint8_t actor;
    uint8_t reserved[7];
} posts_stale_req;

typedef struct posts_schedule_req {
    editorial_post_scheduled fact;
    uint8_t actor;
    uint8_t reserved[7];
} posts_schedule_req;

extern const ev_module posts_module;

__attribute__((warn_unused_result)) bool posts_create(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                                                      editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_edit(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                                                    editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_approve(const posts_state *state, const posts_approve_req *request, editorial_post_approved *fact,
                                                       editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_reject(const posts_state *state, const posts_reject_req *request, editorial_post_rejected *fact,
                                                      editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_withdraw(const posts_state *state, const posts_withdraw_req *request, editorial_post_withdrawn *fact,
                                                        editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_mark_stale(const posts_state *state, const posts_stale_req *request, editorial_post_stale *fact,
                                                          editorial_rejected *rejected);
__attribute__((warn_unused_result)) bool posts_schedule(const posts_state *state, const posts_schedule_req *request, editorial_post_scheduled *fact,
                                                        editorial_rejected *rejected);

__attribute__((warn_unused_result)) bool posts_fold(posts_state *state, const ev_head *head, const void *payload);

#endif
