#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(POSTING_ROLES_HIGHEST == POSTING_ROLE_EDITOR, "the table holds every role of the catalog");

void posting_content_book_on_role(void *raw, const ev_head *head, const editorial_posting_editor_set *event) {
    posting_content_state *state = raw;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!pc_all_zero(event->reserved, sizeof event->reserved) || !posting_roles_set(state->roles, event->person, event->role)) {
        pc_bump_unapplied(state);
    }
}

uint8_t posting_content_role_of(const posting_content_state *state, uint32_t person) {
    return state == NULL ? POSTING_ROLE_NONE : posting_roles_of(state->roles, person);
}
