#ifndef SYSTEMS_POSTING_SHARED_POSTING_SEND_CHECK_SRC_POSTING_SEND_STEPS_H
#define SYSTEMS_POSTING_SHARED_POSTING_SEND_CHECK_SRC_POSTING_SEND_STEPS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_send_check/posting_send_check.h"

static const uint32_t PC_NO_SLOT = 0xFFFFFFFFu;

__attribute__((warn_unused_result)) const posting_event_book_event *posting_send_event_of(const posting_send_facts *facts, const posting_book_post *post);
void posting_send_note_button(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest);
__attribute__((warn_unused_result)) const posting_route_ids *posting_send_ids_for(const posting_send_facts *facts, const posting_book_post *post);
__attribute__((warn_unused_result)) uint8_t posting_send_is_test(const posting_send_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_send_replaces_live(const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t posting_send_new_why(const posting_send_facts *facts, const posting_book_post *post,
                                                                 const posting_content_approval *found);
void posting_send_judge_route(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest);

#endif
