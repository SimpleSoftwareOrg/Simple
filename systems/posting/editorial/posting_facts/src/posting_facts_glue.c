#include <string.h>

#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static void posting_facts_messages_thunk_summary(void *state, const ev_head *head, const unsigned char *payload) {
    mail_waiting_for_posting event;
    memcpy(&event, payload, sizeof event);
    posting_facts_messages_on_summary(state, head, &event);
}

static const ev_fold posting_facts_messages_folds[] = {
    {.kind = POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, .least = sizeof(mail_waiting_for_posting),
     .entry = &mail_waiting_for_posting_entry, .fold = posting_facts_messages_thunk_summary},
};

static const ev_selector posting_facts_selectors[] = {
    {.name = "editorial.posting_view_messages", .offset = 0, .bytes = sizeof(posting_facts_state),
     .folds = posting_facts_messages_folds,
     .fold_count = sizeof posting_facts_messages_folds / sizeof posting_facts_messages_folds[0]},
};

const ev_module posting_facts_module = {
    .name = "editorial.posting_facts",
    .selectors = posting_facts_selectors,
    .selector_count = sizeof posting_facts_selectors / sizeof posting_facts_selectors[0],
    .state_bytes = sizeof(posting_facts_state),
};
