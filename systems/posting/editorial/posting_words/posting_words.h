#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WORDS_POSTING_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WORDS_POSTING_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"

__attribute__((warn_unused_result)) bool posting_view_reason_known(uint8_t reason);
__attribute__((warn_unused_result)) const char *posting_view_reason_text(uint8_t reason);
__attribute__((warn_unused_result)) const char *posting_view_post_state_name(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_view_pub_state_name(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_view_pub_action_name(uint8_t state, uint8_t reason);

#endif
