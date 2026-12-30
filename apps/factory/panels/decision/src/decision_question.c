#include "apps/factory/panels/decision/src/decision_internal.h"

enum {
    QUESTION_TITLE_OFF = 0,
    QUESTION_TITLE_ROOM = 40,
    QUESTION_RUN_OFF = 40,
    QUESTION_RUN_ROOM = 24,
    QUESTION_DIGEST_OFF = 64,
    QUESTION_DIGEST_ROOM = PANEL_DIGEST_BYTES * 2 + 1,
    QUESTION_ROOM = QUESTION_DIGEST_OFF + QUESTION_DIGEST_ROOM
};

static void question_happens(core_buf_t *line, const decision_facts *facts) {
    core_buf_truncate(line, 0);
    if (facts->asks == PANEL_ASKS_PUBLISH) {
        decision_put(line, "Publishes run ");
        core_buf_put_u64(line, facts->run);
        decision_put(line, " as a pull request. ");
        decision_put_guarded_summary(line, facts);
    } else {
        decision_put(line, "Discards run ");
        core_buf_put_u64(line, facts->run);
        decision_put(line, ". This cannot be undone.");
    }
}

static bool question_prepare(char room[QUESTION_ROOM], const decision_facts *facts, core_buf_t *line) {
    core_buf_t buf;
    bool publish = facts->asks == PANEL_ASKS_PUBLISH;
    if (!core_buf_init(&buf, room + QUESTION_RUN_OFF, QUESTION_RUN_ROOM)) return false;
    core_buf_put_u64(&buf, facts->run);
    if (!core_buf_init(&buf, room + QUESTION_DIGEST_OFF, QUESTION_DIGEST_ROOM)) return false;
    decision_put_hex(&buf, facts->change.digest);
    if (!core_buf_init(&buf, room + QUESTION_TITLE_OFF, QUESTION_TITLE_ROOM)) return false;
    decision_put(&buf, publish ? "Publish run " : "Discard run ");
    core_buf_put_u64(&buf, facts->run);
    decision_put(&buf, "?");
    question_happens(line, facts);
    return true;
}

uint32_t decision_draw_question(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    char room[QUESTION_ROOM];
    bool publish = facts->asks == PANEL_ASKS_PUBLISH;
    if (!question_prepare(room, facts, line)) return 0;
    parts_value leave_val = {.name = "run", .text = core_str_from_cstr(room + QUESTION_RUN_OFF)};
    parts_value agree_vals[] = {
        leave_val,
        {.name = "action", .text = core_str_from_cstr(publish ? "publish" : "discard")},
        {.name = "digest", .text = core_str_from_cstr(room + QUESTION_DIGEST_OFF)},
        {.name = "agreed", .text = core_str_from_cstr("1")}};
    parts_question_of question = {
        .title = room + QUESTION_TITLE_OFF, .happens = core_buf_str(line),
        .stays = core_str_from_cstr("Nothing changes when you leave it."),
        .leave = {.words = "Leave it", .press = {.word = "back", .values = &leave_val, .count = 1}, .weight = PARTS_CALM},
        .agree = {.words = publish ? "Publish" : "Discard",
                  .press = {.word = "answer", .values = agree_vals, .count = sizeof agree_vals / sizeof agree_vals[0]},
                  .weight = publish ? PARTS_MAIN : PARTS_DESTROYS},
        .number = facts->asked, .open = true};
    return parts_question(pen, &question);
}
