#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

typedef struct press_ask_note {
    const char *row;
    const char *step;
    const char *instead;
} press_ask_note;

static const char PRESS_ASK_ONLINE[] = "It is already online. Look at the post.";
static const char PRESS_ASK_SETTLE[] = "Something about this post has to be settled first. Look at the post.";

static const press_ask_note PRESS_ASK_NOTES[] = {
    {.row = "online: this post is live. After the approval the message online changes to the text below; ",
     .step = " If the text online is right, ",
     .instead = " If the text online is right, do not approve this one."},
    {.row = "picture: stays as it is online", .step = " To replace the picture too, ", .instead = ""},
};

static const char *const PRESS_ASK_SAID[] = {"after approve: ", "state: ", "needs: ", "proposed: ", "place: ", "week: ",
                                             "This post has no text, as the form of its route says: "};

static const char *const PRESS_ASK_FACTS[] = {"channel_name: ", "title: ", "button: ", "starts: ", "ends: ", "date: ",
                                              "lang: ", "revision: ", "images: ", "image: "};

static const char *const PRESS_ASK_STEPS[] = {"`", "call ", "withdraw", "reject", "refuse", "look at", "look first", "approve this"};

static const char *const PRESS_ASK_ASIDES[] = {", `alerts` says what to do", ", `alerts` says why", ", `route_ids_set` sets one"};

static bool press_ask_holds(core_str_t row, const char *words, size_t *place) {
    const size_t len = strlen(words);
    for (size_t index = 0; index + len <= row.len; index++) {
        if (memcmp(row.ptr + index, words, len) != 0) continue;
        *place = index;
        return true;
    }
    return false;
}

static bool press_ask_begins(core_str_t row, const char *const *starts, size_t count) {
    core_str_t value;
    for (size_t index = 0; index < count; index++) {
        if (press_ask_starts(row, starts[index], &value)) return true;
    }
    return false;
}

static bool press_ask_names_step(core_str_t row) {
    size_t place;
    for (size_t index = 0; index < sizeof PRESS_ASK_STEPS / sizeof PRESS_ASK_STEPS[0]; index++) {
        if (press_ask_holds(row, PRESS_ASK_STEPS[index], &place)) return true;
    }
    return false;
}

static size_t press_ask_find_aside(core_str_t row, size_t *place) {
    size_t skipped = 0;
    size_t found;
    *place = row.len;
    for (size_t index = 0; index < sizeof PRESS_ASK_ASIDES / sizeof PRESS_ASK_ASIDES[0]; index++) {
        if (!press_ask_holds(row, PRESS_ASK_ASIDES[index], &found) || found >= *place) continue;
        *place = found;
        skipped = strlen(PRESS_ASK_ASIDES[index]);
    }
    return skipped;
}

bool press_ask_is_said(core_str_t row) {
    return press_ask_begins(row, PRESS_ASK_SAID, sizeof PRESS_ASK_SAID / sizeof PRESS_ASK_SAID[0]);
}

bool press_ask_next_piece(core_str_t *rest, core_str_t *piece) {
    size_t place;
    if (rest->len == 0u) return false;
    const size_t skipped = press_ask_find_aside(*rest, &place);
    *piece = (core_str_t){.ptr = rest->ptr, .len = place};
    *rest = (core_str_t){.ptr = rest->ptr + place + skipped, .len = rest->len - place - skipped};
    return true;
}

static bool press_ask_is_said_plain(core_str_t row) {
    core_str_t rest = row;
    core_str_t piece;
    while (press_ask_next_piece(&rest, &piece)) {
        if (press_ask_names_step(piece)) return false;
    }
    return true;
}

static bool press_ask_is_one_step(core_str_t row, size_t from) {
    const core_str_t step = {.ptr = row.ptr + from, .len = row.len - from};
    size_t place;
    return !press_ask_holds(step, ". ", &place);
}

bool press_ask_cut_step(core_str_t row, core_str_t *kept, const char **instead) {
    core_str_t value;
    size_t place;
    for (size_t index = 0; index < sizeof PRESS_ASK_NOTES / sizeof PRESS_ASK_NOTES[0]; index++) {
        const press_ask_note *note = &PRESS_ASK_NOTES[index];
        if (!press_ask_starts(row, note->row, &value) || !press_ask_holds(row, note->step, &place)) continue;
        if (!press_ask_is_one_step(row, place)) return false;
        *kept = (core_str_t){.ptr = row.ptr, .len = place};
        *instead = note->instead;
        return !press_ask_names_step(*kept);
    }
    return false;
}

static bool press_ask_may_stand(core_str_t row) {
    core_str_t kept;
    const char *instead;
    if (row.len == 0u || press_ask_is_left_out(row)) return true;
    if (press_ask_begins(row, PRESS_ASK_FACTS, sizeof PRESS_ASK_FACTS / sizeof PRESS_ASK_FACTS[0])) return true;
    if (press_ask_is_said(row)) return press_ask_is_said_plain(row);
    return press_ask_cut_step(row, &kept, &instead);
}

const char *press_ask_step_words(core_str_t rows) {
    size_t place = 0;
    core_str_t row;
    core_str_t value;
    const char *words = NULL;
    while (press_ask_next_row(rows, &place, &row)) {
        if (press_ask_may_stand(row)) continue;
        if (press_ask_starts(row, "online: ", &value)) return PRESS_ASK_ONLINE;
        words = PRESS_ASK_SETTLE;
    }
    return words;
}
