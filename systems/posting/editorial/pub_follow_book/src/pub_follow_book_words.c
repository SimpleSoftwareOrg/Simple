#include <stddef.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

enum { WORDS_STATUSES = 8 };

static const char *const EDIT_WORDS[WORDS_STATUSES] = {
    NULL, "follow=edit_pending", "follow=edit_in_flight", "follow=edit_applied",
    "follow=edit_failed", "follow=edit_unknown", "follow=manual_remove", "follow=edit_withdrawn"
};

static const char *const DELETE_WORDS[WORDS_STATUSES] = {
    NULL, "follow=delete_pending", "follow=delete_in_flight", "follow=delete_applied",
    "follow=delete_failed", "follow=delete_unknown", "follow=manual_remove", "follow=withdrawn"
};

static bool says_nothing(const pub_follow_action *action) {
    return action == NULL || (action->operation == 0 && action->wanted_again != 0);
}

static const char *action_word(const pub_follow_action *action) {
    if (action->status >= WORDS_STATUSES) return "follow=unknown";
    return action->operation == EDITORIAL_FOLLOW_OP_DELETE ? DELETE_WORDS[action->status] : EDIT_WORDS[action->status];
}

const char *pub_follow_word(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, pub_id, channel);
    const pub_follow_action *action;
    if (mark != NULL) return mark->state == PUB_FOLLOW_MARK_SUPERSEDED ? "superseded=1" : NULL;
    action = pub_follow_action_for(state, pub_id, channel);
    if (says_nothing(action)) action = pub_follow_action_for_old(state, pub_id, channel);
    return action == NULL ? NULL : action_word(action);
}
