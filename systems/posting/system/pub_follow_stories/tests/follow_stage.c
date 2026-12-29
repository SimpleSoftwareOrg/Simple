#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

enum { STAGE_BOOKS = 2 };

static const char *const stage_names[STAGE_BOOKS] = {"editorial.pub_follow", "editorial.drafting"};
static unsigned char stage_kept_follow[PUB_FOLLOW_STATE_BYTES];
static unsigned char stage_kept_drafting[sizeof(drafting_state)];
static unsigned char *const stage_kept[STAGE_BOOKS] = {stage_kept_follow, stage_kept_drafting};

static const void *book_of(uint32_t book, uint32_t *bytes) {
    const evplan *plan = &approval_kit_bench()->plan;
    return evplan_state(plan, 0, evplan_selector_named(plan, 0, stage_names[book]), bytes);
}

static void keep_books(void) {
    for (uint32_t book = 0; book < STAGE_BOOKS; book++) {
        uint32_t bytes = 0;
        const void *state = book_of(book, &bytes);
        memcpy(stage_kept[book], state, bytes);
    }
}

static bool are_kept(void) {
    for (uint32_t book = 0; book < STAGE_BOOKS; book++) {
        uint32_t bytes = 0;
        const void *state = book_of(book, &bytes);
        if (memcmp(stage_kept[book], state, bytes) != 0) return false;
    }
    return true;
}

static void fold_again(void) {
    const posting_bench *bench = approval_kit_bench();
    uint32_t offset = 0;
    rawfile_record record;
    evplan_clear_states(&bench->plan, 0);
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &record)) {
        const ev_head head = evstep_head_of(&record);
        evstep_fold(&bench->plan, 0, &head, record.payload);
        offset += record.size;
    }
}

void follow_restart(void) {
    follow_world *world = follow_now();
    follow_call *call = follow_call_out();
    if (call != NULL) follow_lose(call, world->call_count % 2u == 0u);
    keep_books();
    fold_again();
    if (!are_kept()) follow_break(FOLLOW_RULE_BOOK_DIFFERS, "the journal folds to another book");
    approval_kit_restart(world->test);
    follow_hear();
    follow_start_clocks();
}
