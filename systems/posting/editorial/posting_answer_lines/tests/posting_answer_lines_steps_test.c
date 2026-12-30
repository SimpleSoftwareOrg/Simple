#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static char steps_room[512];
static posting_content_state steps_content;
static posts_entry steps_entry;
static posting_alert_record steps_record;

static void steps_reset_content(void) {
    memset(&steps_content, 0, sizeof steps_content);
}

static void steps_seed_post(const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t state, uint8_t older_live) {
    posting_content_post *post = &steps_content.posts[0];
    memset(post, 0, sizeof *post);
    memcpy(post->post_id, post_id, EDITORIAL_ID_BYTES);
    post->used = 1u;
    post->channel = 1u;
    post->revision = 1u;
    post->state = state;
    post->older_live = older_live;
}

static void t_steps_put_step_and_missed_mark(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = steps_room, .cap = sizeof steps_room - 1u, .parts = &parts};
    const uint8_t post_id[EDITORIAL_ID_BYTES] = {0x11u};
    const lost_words_step step = {.action = "withdraw", .todo = "take it back"};
    posting_alert_record record = {.kind = POSTING_ALERT_POST_FAILED, .reason = 0u};
    memset(steps_room, 0, sizeof steps_room);
    posting_answer_lines_put_step(&buf, &step, post_id);
    CHECK(test, !buf.overflow);
    CHECK(test, strstr(steps_room, "action=withdraw") != NULL);
    CHECK(test, strstr(steps_room, "do=take it back") != NULL);
    CHECK_EQ_U64(test, parts.against_yes, POSTING_STEP_AGAINST_YES);
    memset(steps_room, 0, sizeof steps_room);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = steps_room, .cap = sizeof steps_room - 1u, .parts = &parts};
    CHECK(test, !posting_answer_lines_mark_missed(&buf, &record));
    record.kind = POSTING_ALERT_POST_MISSED;
    memcpy(record.post_id, post_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_answer_lines_mark_missed(&buf, &record));
    CHECK(test, strstr(steps_room, "action=schedule") != NULL);
    CHECK_EQ_U64(test, parts.against_yes, POSTING_STEP_AGAINST_YES);
}

static void t_steps_message_and_refused_predicates(ctest_t *test) {
    static const uint8_t msg_kinds[3] = {
        POSTING_ALERT_UNKNOWN_GAVE_UP, POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_POST_FAILED};
    static const bool msg_want[3] = {true, true, false};
    posting_alert_record record = {0};
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        record.kind = msg_kinds[idx];
        CHECK_EQ_I64(test, posting_answer_lines_about_message(&record) ? 1 : 0, msg_want[idx] ? 1 : 0);
    }
    record.kind = POSTING_ALERT_PUB_ATTENTION;
    record.reason = POSTING_ALERT_REASON_CHANGE_REFUSED;
    CHECK(test, posting_answer_lines_is_refused_change(&record));
    record.reason = POSTING_ALERT_REASON_EVENT;
    CHECK(test, !posting_answer_lines_is_refused_change(&record));
    record.kind = POSTING_ALERT_POST_FAILED;
    record.reason = POSTING_ALERT_REASON_CHANGE_REFUSED;
    CHECK(test, !posting_answer_lines_is_refused_change(&record));
}

static void t_steps_draft_text_predicates(ctest_t *test) {
    static posting_alert_record record;
    static posts_entry entry;
    static const uint8_t text_kinds[5] = {
        POSTING_ALERT_POST_FAILED, POSTING_ALERT_POST_MISSED, POSTING_ALERT_APPROVAL_LOST,
        POSTING_ALERT_DRAFT_WAIT, POSTING_ALERT_CHANNEL_HALTED};
    static const bool text_want[5] = {true, true, true, true, false};
    record.kind = POSTING_ALERT_DRAFT_WAIT;
    entry.state = EDITORIAL_POST_DRAFT;
    CHECK(test, posting_answer_lines_is_waiting_draft(&record, &entry));
    entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, !posting_answer_lines_is_waiting_draft(&record, &entry));
    record.kind = POSTING_ALERT_POST_FAILED;
    entry.state = EDITORIAL_POST_DRAFT;
    CHECK(test, !posting_answer_lines_is_waiting_draft(&record, &entry));
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        record.kind = text_kinds[idx];
        CHECK_EQ_I64(test, posting_answer_lines_about_text(&record, &entry) ? 1 : 0, text_want[idx] ? 1 : 0);
    }
}

static void t_steps_changed_event_predicate(ctest_t *test) {
    posting_alert_record record = {.kind = POSTING_ALERT_PUB_ATTENTION};
    record.reason = POSTING_ALERT_REASON_EVENT;
    CHECK(test, posting_answer_lines_tells_a_changed_event(&record));
    record.reason = POSTING_ALERT_REASON_ADDRESS;
    CHECK(test, !posting_answer_lines_tells_a_changed_event(&record));
    record.kind = POSTING_ALERT_POST_FAILED;
    record.reason = POSTING_ALERT_REASON_EVENT;
    CHECK(test, !posting_answer_lines_tells_a_changed_event(&record));
}

static void t_steps_put_proposed(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = steps_room, .cap = sizeof steps_room - 1u, .parts = &parts};
    posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_NONE};
    memset(steps_room, 0, sizeof steps_room);
    posting_answer_lines_put_proposed(&buf, &plan);
    CHECK_EQ_U64(test, buf.used, 0u);
    plan.kind = POSTING_WHEN_PLAN_TIME;
    plan.leaves.year = 2026u;
    plan.leaves.month = 6u;
    plan.leaves.day = 15u;
    plan.leaves.hour = 18u;
    plan.leaves.minute = 30u;
    posting_answer_lines_put_proposed(&buf, &plan);
    CHECK(test, strstr(steps_room, " proposed=") != NULL);
    CHECK(test, posting_view_buf_part_of(&buf, POSTING_PART_PROPOSED).len > 0u);
}

static void t_steps_on_its_way_and_may_change(ctest_t *test) {
    lost_words_step step;
    memset(&steps_entry, 0, sizeof steps_entry);
    steps_entry.post_id[0] = 0x22u;
    steps_entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    steps_reset_content();
    CHECK(test, posting_answer_lines_step_on_its_way(NULL, &steps_entry).action == NULL);
    CHECK(test, posting_answer_lines_step_on_its_way(&steps_content, &steps_entry).action == NULL);
    CHECK(test, !posting_answer_lines_may_change_what_came(NULL, &steps_entry));
    CHECK(test, !posting_answer_lines_may_change_what_came(&steps_content, &steps_entry));
    steps_seed_post(steps_entry.post_id, EDITORIAL_POST_SCHEDULED_STATE, POSTING_CONTENT_LIVE_LEAVING);
    step = posting_answer_lines_step_on_its_way(&steps_content, &steps_entry);
    CHECK_EQ_STR(test, step.action, "show");
    steps_entry.state = EDITORIAL_POST_DRAFT;
    CHECK(test, posting_answer_lines_step_on_its_way(&steps_content, &steps_entry).action == NULL);
    steps_content.posts[0].older_live = 1u;
    steps_entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, posting_answer_lines_step_on_its_way(&steps_content, &steps_entry).action == NULL);
    steps_content.posts[0].state = POSTING_BOOK_POST_STALE;
    steps_content.posts[0].lost_why = POSTING_APPROVAL_OLD_CAME;
    CHECK(test, posting_answer_lines_may_change_what_came(&steps_content, &steps_entry));
    steps_content.posts[0].lost_why = POSTING_APPROVAL_OK;
    CHECK(test, !posting_answer_lines_may_change_what_came(&steps_content, &steps_entry));
}

static void t_steps_can_go_out_beside_and_new_post(ctest_t *test) {
    memset(&steps_entry, 0, sizeof steps_entry);
    steps_entry.post_id[0] = 0x33u;
    steps_entry.state = EDITORIAL_POST_DRAFT;
    steps_reset_content();
    CHECK(test, posting_answer_lines_can_go_out_beside(NULL, NULL));
    CHECK(test, posting_answer_lines_can_go_out_beside(&steps_content, &steps_entry));
    CHECK(test, posting_answer_lines_is_for_a_new_post(NULL, NULL));
    CHECK(test, posting_answer_lines_is_for_a_new_post(&steps_content, &steps_entry));
    steps_seed_post(steps_entry.post_id, EDITORIAL_POST_DRAFT, 0u);
    steps_content.posts[0].event_id[0] = 0x44u;
    steps_content.events[0] = (posting_content_event){
        .event_id = {0x44u}, .used = 1u, .has_core = 1u, .status = POSTING_CONTENT_STATUS_CANCELLED};
    CHECK(test, !posting_answer_lines_can_go_out_beside(&steps_content, &steps_entry));
    steps_content.events[0].status = 0u;
    steps_content.posts[0].earlier_why = POSTING_APPROVAL_OLD_CAME;
    CHECK(test, !posting_answer_lines_can_go_out_beside(&steps_content, &steps_entry));
    steps_entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, posting_answer_lines_can_go_out_beside(&steps_content, &steps_entry));
    CHECK(test, posting_answer_lines_is_for_a_new_post(&steps_content, &steps_entry));
    steps_entry.state = EDITORIAL_POST_DRAFT;
    steps_content.posts[0].older_live = 1u;
    steps_content.channels[0].has_desc = 1u;
    steps_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    CHECK(test, !posting_answer_lines_is_for_a_new_post(&steps_content, &steps_entry));
}

static void t_steps_right_event_and_changes_live(ctest_t *test) {
    posting_view_buf buf = {.data = steps_room, .cap = sizeof steps_room - 1u};
    memset(&steps_record, 0, sizeof steps_record);
    steps_record.subject[0] = 0x55u;
    memset(&steps_entry, 0, sizeof steps_entry);
    steps_entry.post_id[0] = 0x66u;
    steps_entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    steps_reset_content();
    memset(steps_room, 0, sizeof steps_room);
    posting_answer_lines_put_right_event(&buf, NULL, &steps_record);
    CHECK(test, !buf.overflow);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK(test, !posting_answer_lines_changes_a_live_post(NULL, &steps_entry));
    CHECK(test, !posting_answer_lines_changes_a_live_post(&steps_content, &steps_entry));
    steps_seed_post(steps_entry.post_id, EDITORIAL_POST_SCHEDULED_STATE, 0u);
    CHECK(test, !posting_answer_lines_changes_a_live_post(&steps_content, &steps_entry));
    steps_content.posts[0].older_live = 1u;
    steps_content.channels[0].has_desc = 1u;
    steps_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    CHECK(test, posting_answer_lines_changes_a_live_post(&steps_content, &steps_entry));
}

static void t_steps_too_long_limit_and_modes(ctest_t *test) {
    posting_view_buf buf = {.data = steps_room, .cap = sizeof steps_room - 1u};
    const core_str_t long_text = core_str_from_cstr("abcdef");
    const core_str_t fit_text = core_str_from_cstr("abcde");
    steps_reset_content();
    steps_entry = (posts_entry){.channel = 1u, .state = EDITORIAL_POST_DRAFT};
    steps_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .mode = EDITORIAL_MODE_API, .service = 1u, .text_max_chars = 5u}};
    CHECK(test, posting_answer_lines_text_too_long(&steps_content, &steps_entry, long_text, EDITORIAL_MODE_API));
    CHECK(test, !posting_answer_lines_text_too_long(&steps_content, &steps_entry, fit_text, EDITORIAL_MODE_API));
    CHECK(test, !posting_answer_lines_text_too_long(&steps_content, &steps_entry, long_text, EDITORIAL_MODE_MANUAL));
    CHECK(test, !posting_answer_lines_text_too_long(&steps_content, &steps_entry, long_text, EDITORIAL_MODE_DESK));
    memset(steps_room, 0, sizeof steps_room);
    posting_answer_lines_refuse_too_long(&buf, &steps_content, &steps_entry, long_text);
    CHECK(test, strstr(steps_room, "6 characters, the channel takes 5") != NULL);
    CHECK(test, strstr(steps_room, "Call edit with a shorter text.") != NULL);
    CHECK_EQ_STR(test, posting_answer_lines_too_long_step(EDITORIAL_POST_DRAFT).action, "edit");
    CHECK_EQ_STR(test, posting_answer_lines_too_long_step(EDITORIAL_POST_STALE_STATE).action, "edit");
    CHECK_EQ_STR(test, posting_answer_lines_too_long_step(EDITORIAL_POST_APPROVED_STATE).action, "withdraw");
    CHECK_EQ_U64(test, posting_answer_lines_refuse_will(POSTING_REASON_TOO_LONG, true, true).is_channel_too_long, 1u);
    CHECK_EQ_U64(test, posting_answer_lines_refuse_will(POSTING_REASON_TOO_LONG, true, false).is_channel_too_long, 0u);
}

static void t_steps_held_day_mark_matches_the_sentence(ctest_t *test) {
    for (uint32_t index = 0u; index < HELD_WORDS_ROWS; index++) {
        const held_words_row row = (held_words_row)index;
        const held_words_step held = held_words_step_of(row);
        const bool names_a_day = held.todo != NULL && strstr(held.todo, "schedule") != NULL;
        CHECK(test, posting_answer_lines_held_names_a_day(row) == names_a_day);
    }
}

CTEST_SUITE("posting_answer_lines_steps",
            {"put_step_and_missed_mark", t_steps_put_step_and_missed_mark},
            {"message_and_refused_predicates", t_steps_message_and_refused_predicates},
            {"draft_text_predicates", t_steps_draft_text_predicates},
            {"changed_event_predicate", t_steps_changed_event_predicate},
            {"put_proposed", t_steps_put_proposed},
            {"on_its_way_and_may_change", t_steps_on_its_way_and_may_change},
            {"can_go_out_beside_and_new_post", t_steps_can_go_out_beside_and_new_post},
            {"right_event_and_changes_live", t_steps_right_event_and_changes_live},
            {"too_long_limit_and_modes", t_steps_too_long_limit_and_modes},
            {"held_day_mark_matches_the_sentence", t_steps_held_day_mark_matches_the_sentence})
