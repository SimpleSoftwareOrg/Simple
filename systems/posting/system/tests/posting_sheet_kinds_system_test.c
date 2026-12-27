#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_rows.h"
#include "systems/posting/system/tests/posting_sheet_states.h"

enum { KINDS_MOST = 128 };

static void kinds_given(ctest_t *test, const sheet_rows_row *row, bool in_period, bool is_kept) {
    const sheet_states_given given = sheet_states_give(test, in_period);
    CHECK_EQ_STR(test, given.is_taken && !given.reads_same ? row->what : "", "");
    CHECK_EQ_STR(test, given.is_taken ? row->what : "", is_kept ? row->what : "");
}

static void kinds_play(ctest_t *test, const sheet_rows_row *row, uint16_t state, bool in_period) {
    const bool is_taken = !in_period || (state & SHEET_ROWS_LOST) == 0;
    sheet_states_open(test, state);
    sheet_states_show(test);
    row->make(test);
    kinds_given(test, row, in_period, is_taken && ((row->ends | (in_period ? 0 : row->day)) & state) == 0);
    if (row->undo == NULL) return;
    sheet_states_open(test, state);
    row->make(test);
    sheet_states_show(test);
    row->undo(test);
    kinds_given(test, row, in_period, is_taken && ((row->ends_back | (in_period ? 0 : row->day_back)) & state) == 0);
}

static void kinds_state(ctest_t *test, uint16_t state, bool in_period) {
    for (size_t index = 0; index < SHEET_ROWS_COUNT; index++) {
        const sheet_rows_row *row = &SHEET_ROWS_TABLE[index];
        if (row->only == 0 || (row->only & state) != 0) kinds_play(test, row, state, in_period);
    }
}

static const sheet_rows_kind *kinds_told(const char *name) {
    for (size_t index = 0; index < SHEET_ROWS_KIND_COUNT; index++) {
        if (strcmp(SHEET_ROWS_KINDS[index].name, name) == 0) return &SHEET_ROWS_KINDS[index];
    }
    return NULL;
}

static bool kinds_module_reads(const ev_module *module, const char *selector) {
    for (uint32_t index = 0; index < module->read_count; index++) {
        if (strcmp(module->reads[index].selector, selector) == 0) return true;
    }
    return false;
}

static void kinds_selector_told(ctest_t *test, const ev_selector *selector, bool told[]) {
    if (!kinds_module_reads(&posting_view_module, selector->name) && !kinds_module_reads(&posting_ask_module, selector->name)) return;
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        const char *name = selector->folds[index].entry->name;
        const sheet_rows_kind *kind = kinds_told(name);
        CHECK_EQ_STR(test, kind == NULL ? name : "", "");
        if (kind != NULL) told[kind - SHEET_ROWS_KINDS] = true;
    }
}

static void kinds_module_told(ctest_t *test, const ev_module *module, bool told[]) {
    for (uint32_t index = 0; index < module->selector_count; index++) kinds_selector_told(test, &module->selectors[index], told);
}

static void t_every_kind_that_is_read_has_a_row_or_a_reason(ctest_t *test) {
    static bool told[KINDS_MOST];
    CHECK(test, SHEET_ROWS_KIND_COUNT <= KINDS_MOST);
    memset(told, 0, sizeof told);
    for (uint32_t sub = 0; sub < posting_system.subsystem_count; sub++) {
        const ev_subsystem *part = &posting_system.subsystems[sub];
        for (uint32_t index = 0; index < part->instance_count; index++) kinds_module_told(test, part->instances[index].module, told);
    }
    for (uint32_t index = 0; index < posting_system.shared_count; index++) kinds_module_told(test, posting_system.shared[index].module, told);
    for (size_t index = 0; index < SHEET_ROWS_KIND_COUNT; index++) {
        const sheet_rows_kind *kind = &SHEET_ROWS_KINDS[index];
        CHECK_EQ_STR(test, told[index] ? kind->name : "", kind->name);
        CHECK(test, (kind->row != NULL) != (kind->why_not != NULL));
    }
}

static const sheet_rows_row *kinds_row(const char *what) {
    for (size_t index = 0; index < SHEET_ROWS_COUNT; index++) {
        if (strcmp(SHEET_ROWS_TABLE[index].what, what) == 0) return &SHEET_ROWS_TABLE[index];
    }
    return NULL;
}

static uint32_t kinds_in(const ev_catalog *catalog, const char *name) {
    for (uint32_t index = 0; index < catalog->entry_count; index++) {
        if (catalog->entries[index] == NULL || strcmp(catalog->entries[index]->name, name) != 0) continue;
        return approval_kit_count((uint16_t)(catalog->scope * EV_SCOPE_KINDS + index));
    }
    return 0;
}

static uint32_t kinds_seen(const char *name) {
    uint32_t seen = kinds_in(posting_system.foreign, name);
    if (strcmp(name, "rt.started") == 0) return approval_kit_count(EV_KIND_STARTED);
    for (uint32_t sub = 0; sub < posting_system.subsystem_count; sub++) seen += kinds_in(posting_system.subsystems[sub].catalog, name);
    return seen;
}

static bool kinds_happens(ctest_t *test, const sheet_rows_kind *kind, const sheet_rows_row *row, uint16_t state) {
    uint32_t seen;
    if (row->only != 0 && (row->only & state) == 0) return false;
    sheet_states_open(test, state);
    seen = kinds_seen(kind->name);
    row->make(test);
    if (row->undo != NULL) row->undo(test);
    return kinds_seen(kind->name) > seen;
}

static void t_every_row_makes_the_event_it_stands_for(ctest_t *test) {
    static const uint16_t states[] = {SHEET_ROWS_NEW, SHEET_ROWS_SELF, SHEET_ROWS_LIVE, SHEET_ROWS_HELD, SHEET_ROWS_CHANGING};
    for (size_t index = 0; index < SHEET_ROWS_KIND_COUNT; index++) {
        const sheet_rows_kind *kind = &SHEET_ROWS_KINDS[index];
        const sheet_rows_row *row = kind->row == NULL ? NULL : kinds_row(kind->row);
        bool is_made = kind->row == NULL;
        for (size_t state = 0; row != NULL && !is_made && state < sizeof states; state++) is_made = kinds_happens(test, kind, row, states[state]);
        CHECK_EQ_STR(test, is_made ? kind->name : "", kind->name);
    }
}

static void t_a_new_draft(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_NEW, false);
}

static void t_a_new_draft_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_NEW, true);
}

static void t_a_new_draft_with_the_week_batch(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_SELF, false);
}

static void t_a_new_draft_with_the_week_batch_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_SELF, true);
}

static void t_a_change_of_a_live_post(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_LIVE, false);
}

static void t_a_change_of_a_live_post_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_LIVE, true);
}

static void t_a_change_that_waits_for_the_week(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_HELD, false);
}

static void t_a_change_that_waits_for_the_week_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_HELD, true);
}

static void t_a_lost_approval(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_AGAIN, false);
}

static void t_a_lost_approval_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_AGAIN, true);
}

static void t_a_lost_approval_with_the_week_batch(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_AGAIN_SELF, false);
}

static void t_a_lost_approval_with_the_week_batch_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_AGAIN_SELF, true);
}

static void t_a_change_after_a_change(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_CHANGING, false);
}

static void t_a_change_after_a_change_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_CHANGING, true);
}

static void t_a_withdrawn_post_that_stays_online(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_DOWN, false);
}

static void t_a_withdrawn_post_that_stays_online_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_DOWN, true);
}

static void t_a_post_withdrawn_while_it_goes_out(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_SENDING, false);
}

static void t_a_post_withdrawn_while_it_goes_out_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_SENDING, true);
}

static void t_a_withdrawn_post_whose_deletion_is_on_its_way(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_TAKING, false);
}

static void t_a_withdrawn_post_whose_deletion_is_on_its_way_in_a_period(ctest_t *test) {
    kinds_state(test, SHEET_ROWS_TAKING, true);
}

static const char KINDS_SETTLE_FULL[] =
    "settle first: an earlier change of this post has no answer yet; "
    "call resolve with pub_id=0123456789abcdef0123456789abcdef, then decide about the new text\n";
static const char KINDS_REJECTED_FULL[] =
    "look first: the channel has rejected the message that is online "
    "and does not say whether an older version is there; "
    "open the channel and look, then decide about the new text\n";
static const char KINDS_CLOSED_AHEAD[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve\n";
static const char KINDS_CLOSED_BEGUN[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "if you see the message on the channel all the same, delete it there by hand\n";

static void t_older_message_guard_exact_prefix(ctest_t *test) {
    static const char *const good[] = {KINDS_SETTLE_FULL, KINDS_REJECTED_FULL, KINDS_CLOSED_AHEAD, KINDS_CLOSED_BEGUN};
    static const char *const bad[] = {
        "look first: something new\n",
        "settle first: an earlier change of this post has no answer yet; "
        "call resolve with pub_id=01, then decide about the new text\n",
        "settle first: an earlier change of this post has no answer yet; "
        "call resolve with pub_id=0123456789ABCDEF0123456789abcdef, then decide about the new text\n",
        "look first: the channel has rejected the message that is online and does not say\n",
        "look first: the service says that it no longer has the message, and Simple has closed it; "
        "if you see the message on the channel all the same, delete it there by hand extra\n",
        "look first: a later look did not find the message on the channel; open\n",
        "note: settle first: an earlier change of this post has no answer yet; "
        "call resolve with pub_id=0123456789abcdef0123456789abcdef, then decide about the new text\n",
        "note: look first: the channel has rejected the message that is online "
        "and does not say whether an older version is there; "
        "open the channel and look, then decide about the new text\n"};
    for (size_t idx = 0u; idx < sizeof good / sizeof good[0]; idx++) {
        CHECK(test, sheet_states_tells_of_the_older_message(good[idx]));
    }
    for (size_t idx = 0u; idx < sizeof bad / sizeof bad[0]; idx++) {
        CHECK(test, !sheet_states_tells_of_the_older_message(bad[idx]));
    }
}

static void kinds_check_compare(ctest_t *test, const char *added, bool want_same) {
    static char after[512];
    static const char base[] = "state: draft\n";
    size_t base_len = strlen(base);
    size_t add_len = strlen(added);
    CHECK(test, base_len + add_len < sizeof after);
    memcpy(after, base, base_len);
    memcpy(after + base_len, added, add_len + 1u);
    CHECK(test, sheet_states_compare_texts(base, after, false) == want_same);
}

static void t_older_message_guard_compares_lines(ctest_t *test) {
    kinds_check_compare(test, KINDS_SETTLE_FULL, true);
    kinds_check_compare(test, KINDS_REJECTED_FULL, true);
    kinds_check_compare(test, KINDS_CLOSED_AHEAD, true);
    kinds_check_compare(test, KINDS_CLOSED_BEGUN, true);
    kinds_check_compare(test, "look first: something new\n", false);
    kinds_check_compare(test, "settle first: an earlier change of this post has no answer yet; x\n", false);
    kinds_check_compare(test, "look first: the channel has rejected the message that is online x\n", false);
    kinds_check_compare(test, "look first: a later look did not find the message on the channel; x\n", false);
    kinds_check_compare(test, "note: settle first: an earlier change of this post has no answer yet; x\n", false);
    kinds_check_compare(test, "note: look first: the channel has rejected the message that is online x\n", false);
}

CTEST_SUITE("posting_sheet_kinds_system",
            {"older_message_guard_exact_prefix", t_older_message_guard_exact_prefix},
            {"older_message_guard_compares_lines", t_older_message_guard_compares_lines},
            {"a_new_draft", t_a_new_draft},
            {"a_new_draft_in_a_period", t_a_new_draft_in_a_period},
            {"a_new_draft_with_the_week_batch", t_a_new_draft_with_the_week_batch},
            {"a_new_draft_with_the_week_batch_in_a_period", t_a_new_draft_with_the_week_batch_in_a_period},
            {"a_change_of_a_live_post", t_a_change_of_a_live_post},
            {"a_change_of_a_live_post_in_a_period", t_a_change_of_a_live_post_in_a_period},
            {"a_change_that_waits_for_the_week", t_a_change_that_waits_for_the_week},
            {"a_change_that_waits_for_the_week_in_a_period", t_a_change_that_waits_for_the_week_in_a_period},
            {"a_lost_approval", t_a_lost_approval},
            {"a_lost_approval_in_a_period", t_a_lost_approval_in_a_period},
            {"a_lost_approval_with_the_week_batch", t_a_lost_approval_with_the_week_batch},
            {"a_lost_approval_with_the_week_batch_in_a_period", t_a_lost_approval_with_the_week_batch_in_a_period},
            {"a_change_after_a_change", t_a_change_after_a_change},
            {"a_change_after_a_change_in_a_period", t_a_change_after_a_change_in_a_period},
            {"a_withdrawn_post_that_stays_online", t_a_withdrawn_post_that_stays_online},
            {"a_withdrawn_post_that_stays_online_in_a_period", t_a_withdrawn_post_that_stays_online_in_a_period},
            {"a_post_withdrawn_while_it_goes_out", t_a_post_withdrawn_while_it_goes_out},
            {"a_post_withdrawn_while_it_goes_out_in_a_period", t_a_post_withdrawn_while_it_goes_out_in_a_period},
            {"a_withdrawn_post_whose_deletion_is_on_its_way", t_a_withdrawn_post_whose_deletion_is_on_its_way},
            {"a_withdrawn_post_whose_deletion_is_on_its_way_in_a_period", t_a_withdrawn_post_whose_deletion_is_on_its_way_in_a_period},
            {"every_kind_that_is_read_has_a_row_or_a_reason", t_every_kind_that_is_read_has_a_row_or_a_reason},
            {"every_row_makes_the_event_it_stands_for", t_every_row_makes_the_event_it_stands_for})
