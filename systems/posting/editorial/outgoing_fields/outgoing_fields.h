#ifndef SYSTEMS_POSTING_EDITORIAL_OUTGOING_FIELDS_OUTGOING_FIELDS_H
#define SYSTEMS_POSTING_EDITORIAL_OUTGOING_FIELDS_OUTGOING_FIELDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/shared/posting_content/posting_content.h"

/* Everything of a post that people outside read, by the name it is refused with. Picture addresses are not read by people and are
 * not judged. */
typedef enum outgoing_field {
    OUTGOING_NONE = 0,
    OUTGOING_TEXT = 1,
    OUTGOING_EVENT_NAME = 2,
    OUTGOING_PAGE_ADDRESS = 3,
    OUTGOING_SHORT_TEXT = 4,
    OUTGOING_LINEUP = 5,
    OUTGOING_DRESS_CODE = 6,
    OUTGOING_TICKET_NAME = 7,
    OUTGOING_TICKET_PRICE = 8,
    OUTGOING_FIELDS_END = 9
} outgoing_field;

typedef struct outgoing_post {
    const uint8_t *event_id;
    core_str_t text;
    uint8_t channel;
    char lang[EDITORIAL_LANG_BYTES];
} outgoing_post;

typedef struct outgoing_refusal {
    uint8_t field;
    uint8_t reason;
} outgoing_refusal;

typedef struct outgoing_facts {
    const posting_content_state *content;
    const rules_state *rules;
} outgoing_facts;

/* The first field of the post that the rules of its channel refuse, with the rules_refuse_reason. false when all pass. */
bool outgoing_fields_refused(const outgoing_facts *facts, const outgoing_post *post, outgoing_refusal *out);

/* What is wrong and where it is changed, without a full stop; empty for a refusal that names no field. */
const char *outgoing_fields_words(const outgoing_refusal *refusal);

#endif
