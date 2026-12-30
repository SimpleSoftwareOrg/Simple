#include <string.h>

#include "lib/ds/shrun/src/shrun_internal.h"

static const char g_stop_prefix[] = "the line was stopped: ";
static const char g_stop_suffix[] = "; nothing was changed\n";
static const char g_behind_prefix[] = "a change stands behind ";
static const char g_behind_suffix[] = ", which must be the last";

static void put_part(shrun *run, const char *bytes, size_t length) {
    size_t room = SHRUN_TEXT - run->text_length;
    if (length > room) length = room;
    if (length != 0) memcpy(run->text + run->text_length, bytes, length);
    run->text_length += length;
}

bool shrun_other(shrun *run) {
    run->answer = SHRUN_NOT_OURS;
    return false;
}

bool shrun_stop(shrun *run, const char *reason) {
    run->answer = SHRUN_STOPPED;
    run->stopped = reason;
    run->text_length = 0;
    put_part(run, g_stop_prefix, sizeof g_stop_prefix - 1u);
    put_part(run, reason, strlen(reason));
    put_part(run, g_stop_suffix, sizeof g_stop_suffix - 1u);
    return false;
}

bool shrun_stop_behind(shrun *run) {
    run->answer = SHRUN_STOPPED;
    run->stopped = "a change stands behind a note";
    run->text_length = 0;
    put_part(run, g_stop_prefix, sizeof g_stop_prefix - 1u);
    put_part(run, g_behind_prefix, sizeof g_behind_prefix - 1u);
    put_part(run, run->last_word.ptr, run->last_word.len);
    put_part(run, g_behind_suffix, sizeof g_behind_suffix - 1u);
    put_part(run, g_stop_suffix, sizeof g_stop_suffix - 1u);
    return false;
}

void shrun_spend(shrun *run, size_t cost) {
    run->left = cost >= run->left ? 0 : run->left - cost;
}

static void reset_core(shrun *run, const shrun_call *call) {
    run->call = *call;
    run->answer = SHRUN_MORE;
    run->status = 0;
    run->left = 0;
    run->turns = 0;
    run->stopped = NULL;
    run->depth = 0;
    run->capture_count = 0;
    run->low = 0;
    run->high = SHRUN_POOL;
    run->spoken[0] = (shrun_text){run->chunk[0], SHRUN_CHUNK, 0};
    run->spoken[1] = (shrun_text){run->chunk[1], SHRUN_CHUNK, 0};
}

static void reset_tables(shrun *run) {
    run->variable_count = 0;
    run->mark = 0;
    run->value_bytes = 0;
    run->word_count = 0;
    run->letter_count = 0;
    run->text_length = 0;
    run->folder_count = 0;
    run->note_count = 0;
    run->last_word = (core_str_t){0};
    run->overlay.count = 0;
    run->overlay.zero = 0;
    run->made_count = 0;
    run->defer_drop = false;
    run->made_bytes = 0;
    memset(run->chosen, 0, sizeof run->chosen);
}

void shrun_begin(shrun *run, const shrun_call *call) {
    shrun_frame *root = &run->frames[0];
    reset_core(run, call);
    reset_tables(run);
    shrun_tree_init(run);
    if (call->line == NULL || call->line->answer != SHLINE_READ || call->line->count == 0 || call->tree == NULL) {
        run->answer = SHRUN_NOT_OURS;
        return;
    }
    run->captures[0] = (shrun_capture){0};
    run->captures[1] = (shrun_capture){0};
    run->capture_count = SHRUN_CHANNELS;
    *root = (shrun_frame){.stage = SHRUN_OPEN, .node = 0, .at = 1, .sinks = {0, 1}, .high = SHRUN_POOL};
    run->depth = 1;
    if (call->has_input && !shrun_take_input(run, root, call->input, false)) return;
}

shrun_answer shrun_turn(shrun *run, size_t budget) {
    if (run->answer != SHRUN_MORE) return run->answer;
    run->left = budget != 0 ? budget : 1u;
    while (run->answer == SHRUN_MORE && run->left > 0) {
        if (run->depth == 0) {
            run->answer = SHRUN_DONE;
            break;
        }
        shrun_spend(run, SHRUN_STEP);
        if (!shrun_step(run)) break;
    }
    if (run->answer == SHRUN_MORE && run->depth == 0) run->answer = SHRUN_DONE;
    return run->answer;
}

shrun_said shrun_result(const shrun *run) {
    if (run->answer == SHRUN_DONE) {
        return (shrun_said){run->status, shrun_capture_text(run, 0), shrun_capture_text(run, 1)};
    }
    if (run->answer == SHRUN_STOPPED) {
        return (shrun_said){1, {NULL, 0}, {run->text, run->text_length}};
    }
    return (shrun_said){0};
}
