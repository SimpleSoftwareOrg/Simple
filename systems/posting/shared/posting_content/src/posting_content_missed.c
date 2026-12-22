#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

void posting_content_book_on_missed(void *raw, const ev_head *head, const editorial_post_missed *event) {
    posting_content_state *state = raw;
    uint32_t slot = pc_find_post(state, event->post_id);
    (void)head;
    if (slot != PC_NO_SLOT && state->posts[slot].revision == event->revision) state->posts[slot].missed = 1u;
}
