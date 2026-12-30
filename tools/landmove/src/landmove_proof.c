#include <stdio.h>
#include <string.h>

#include "tools/landmove/src/landmove_internal.h"

static const char *const result_texts[] = {
    [LANDPROOF_MISSING] = "there is no answer",
    [LANDPROOF_RED] = "the build is red",
    [LANDPROOF_OTHER_QUESTION] = "the build order or its answer is about another question",
    [LANDPROOF_NOT_PROVEN] = "the answer proves too little",
    [LANDPROOF_MACHINE_FAULT] = "the machine of the build failed",
    [LANDPROOF_LOWER_LEVEL] = "the answer comes from a rehearsal",
};

static bool names_tree(core_str_t name, const gitrun_id *tree) {
    core_str_t kind;
    core_str_t hex;
    return core_str_split_once(name, core_str_from_cstr(":"), &kind, &hex) && core_str_eq(kind, core_str_from_cstr("git"))
        && core_str_eq(hex, core_str_from_cstr(tree->hex));
}

static bool read_texts(landmove_room *room) {
    const landorder_move *move = &room->order.content.move;
    if (landquestion_read(move->question, &room->question) != LANDQUESTION_FINE) {
        return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the question cannot be read");
    }
    if (!buildask_order_read(move->order, &room->build)) return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the build order cannot be read");
    if (!buildask_answer_read(move->answer, &room->built)) return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the answer cannot be read");
    landmove_hex(room->question_hex, room->question.digest.bytes);
    return true;
}

static bool is_this_question(landmove_room *room) {
    if (room->question.use != LANDQUESTION_LATEST) {
        return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the question is not one for the line latest");
    }
    if (!names_tree(room->question.tree, &room->new_tree)) {
        return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the question is about another tree than that of the new commit");
    }
    if (!names_tree(room->question.tree_ahead, &room->old_tree)) {
        return landmove_no(room, LANDMOVE_WONT_NO_PROOF, "the question follows another tree than that of the old commit");
    }
    return true;
}

static bool say_not_proven(landmove_room *room, const landproof_view *view) {
    char said[LANDMOVE_DIGEST_HEX * 3];
    const char *reason = buildask_reason_text(view->reason);
    (void)snprintf(said, sizeof said, "%s%s%s", result_texts[view->result], reason[0] == '\0' ? "" : ": ", reason);
    return landmove_no(room, LANDMOVE_WONT_NO_PROOF, said);
}

static bool is_green(landmove_room *room) {
    buildask_engine engine = {.engine_class = BUILDASK_JUDGE};
    buildask_rules rules = {.engines = &engine, .engine_count = 1u};
    landproof_ask ask = {.question = &room->question, .order = &room->build, .rules = &rules, .answer = &room->built, .number = 1u,
                         .level = BUILDASK_SHARED_MACHINE};
    landproof_view view;
    memcpy(engine.engine.bytes, room->question.program_ahead.bytes, sizeof engine.engine.bytes);
    memcpy(rules.image.bytes, room->question.image_ahead.bytes, sizeof rules.image.bytes);
    memset(&room->proof, 0, sizeof room->proof);
    landproof_judge(&room->proof, &ask, &room->struck, &view);
    return landproof_may_land(&room->question, &view) || say_not_proven(room, &view);
}

bool landmove_prove(landmove_env *env) {
    return read_texts(env->room) && is_this_question(env->room) && is_green(env->room);
}
