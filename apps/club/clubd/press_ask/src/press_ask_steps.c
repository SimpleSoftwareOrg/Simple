#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

typedef struct press_ask_cut {
    const char *row;
    const char *words;
    const char *instead;
} press_ask_cut;

typedef struct press_ask_closed {
    const char *row;
    const char *words;
} press_ask_closed;

static const char PRESS_ASK_ONLINE[] = "An earlier text of this post is online, or may still be. Look at the post.";
static const char PRESS_ASK_SETTLE[] = "Something about this post has to be settled first. Look at the post.";
static const char PRESS_ASK_KEEP_ONLINE[] = " If the text online is right, do not approve this one.";

static const press_ask_cut PRESS_ASK_CUTS[] = {
    {.row = "online: ", .words = " If the text online is right, refuse this one.", .instead = PRESS_ASK_KEEP_ONLINE},
    {.row = "online: ", .words = PRESS_ASK_KEEP_ONLINE, .instead = PRESS_ASK_KEEP_ONLINE},
    {.row = "online: ", .words = " To take it down after all, call withdraw.", .instead = ""},
    {.row = "online: ", .words = ": if it is right, approve it again; if it is wrong, call edit, then approve.", .instead = "."},
    {.row = "not sent: ", .words = " To post it after all, approve it again, then call schedule.", .instead = ""},
    {.row = "not sent: ", .words = " To post it after all, approve it again; `schedule` is not needed.", .instead = ""},
    {.row = "not sent: ", .words = " To post it after all, approve it again; every day", .instead = " Every day"},
    {.row = "hidden: ", .words = " To take it down, call withdraw.", .instead = ""},
    {.row = "picture: ", .words = " To replace the picture too, write a new post with compose.", .instead = ""},
    {.row = "picture: ", .words = " To replace the picture too, withdraw the post and send it as a new one.", .instead = ""},
    {.row = "proposed: ", .words = "; after the approval, call schedule with at \"now\"", .instead = ""},
    {.row = "week: ", .words = ", not watched any more: look at it in the calendar", .instead = ", not watched any more"},
    {.row = "week: ",
     .words = " It is planned for after these days: read its text again before it goes.",
     .instead = " It is planned for after these days."},
    {.row = "after approve: ", .words = ", `alerts` says what to do", .instead = ""},
    {.row = "after approve: ", .words = ", `alerts` says why", .instead = ""},
    {.row = "after approve: ", .words = ", `route_ids_set` sets one", .instead = ""},
};

static const char *const PRESS_ASK_FACTS[] = {"channel_name: ", "title: ", "button: ", "starts: ", "ends: ", "date: ",
                                              "lang: ", "revision: ", "images: ", "image: ", "week: "};

static const char *const PRESS_ASK_SAID[] = {
    "after approve: ",
    "state: ",
    "needs: ",
    "proposed: ",
    "place: ",
    "plan lost, ",
    "plan lost: ",
    "hidden: ",
    "picture: stays as it is online",
    "This post has no text, as the form of its route says: ",
    "online: this post is live. After the approval the message online changes to the text below; ",
    "online: the post was withdrawn and its message is being taken down.",
    "online: this post was withdrawn and is wanted again ",
    "online: this post was to be taken down and is wanted again ",
    "online: this post is live and stays online as it is. Changed since then: after this post was approved, an event that it follows was changed.",
    "not sent: after this post was approved, an event that it follows was changed.",
};

static const char *const PRESS_ASK_STEPS[] = {
    "`",       "call",   "withdraw", "reject", "refuse", "look at", "look first", "approve this", "approve it", "change it by", "compose",
    "edit",    "resolve", "settle",  "check",  "Check",  "Change",  "Publish",    "Take",         "Give",
    "Tell",    "delete it",
};

static const press_ask_closed PRESS_ASK_CLOSED[] = {
    {.row = "online: ", .words = PRESS_ASK_ONLINE},
    {.row = "picture: the format of a picture could not be judged", .words = "Look at the picture with Claude first."},
};

static size_t press_ask_find_from(core_str_t row, size_t from, const char *words) {
    const size_t len = strlen(words);
    for (size_t place = from; place + len <= row.len; place++) {
        if (memcmp(row.ptr + place, words, len) == 0) return place;
    }
    return SIZE_MAX;
}

static bool press_ask_is_letter(core_str_t row, size_t place) {
    const unsigned char sign = (unsigned char)row.ptr[place];
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z');
}

static bool press_ask_is_one_word(core_str_t row, size_t place, size_t len) {
    const size_t end = place + len;
    if (place > 0u && press_ask_is_letter(row, place - 1u) && press_ask_is_letter(row, place)) return false;
    return end >= row.len || !press_ask_is_letter(row, end - 1u) || !press_ask_is_letter(row, end);
}

static bool press_ask_holds_word(core_str_t row, const char *word) {
    size_t place = press_ask_find_from(row, 0, word);
    while (place != SIZE_MAX) {
        if (press_ask_is_one_word(row, place, strlen(word))) return true;
        place = press_ask_find_from(row, place + 1u, word);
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

static bool press_ask_names_step(core_str_t words) {
    for (size_t index = 0; index < sizeof PRESS_ASK_STEPS / sizeof PRESS_ASK_STEPS[0]; index++) {
        if (press_ask_holds_word(words, PRESS_ASK_STEPS[index])) return true;
    }
    return false;
}

bool press_ask_next_piece(core_str_t row, size_t *place, press_ask_piece *piece) {
    size_t end = row.len;
    size_t next = row.len;
    core_str_t value;
    if (*place >= row.len) return false;
    piece->instead = "";
    for (size_t index = 0; index < sizeof PRESS_ASK_CUTS / sizeof PRESS_ASK_CUTS[0]; index++) {
        const press_ask_cut *cut = &PRESS_ASK_CUTS[index];
        const size_t found = press_ask_starts(row, cut->row, &value) ? press_ask_find_from(row, *place, cut->words) : SIZE_MAX;
        if (found >= end) continue;
        end = found;
        next = found + strlen(cut->words);
        piece->instead = cut->instead;
    }
    piece->words = (core_str_t){.ptr = row.ptr + *place, .len = end - *place};
    *place = next;
    return true;
}

static bool press_ask_is_said_plain(core_str_t row) {
    press_ask_piece piece;
    size_t place = 0;
    while (press_ask_next_piece(row, &place, &piece)) {
        if (press_ask_names_step(piece.words)) return false;
    }
    return true;
}

static bool press_ask_may_stand(core_str_t row) {
    if (row.len == 0u || press_ask_is_left_out(row)) return true;
    if (press_ask_begins(row, PRESS_ASK_FACTS, sizeof PRESS_ASK_FACTS / sizeof PRESS_ASK_FACTS[0])) return true;
    if (!press_ask_begins(row, PRESS_ASK_SAID, sizeof PRESS_ASK_SAID / sizeof PRESS_ASK_SAID[0])) return false;
    return press_ask_is_said_plain(row);
}

static const char *press_ask_why_closed(core_str_t row) {
    core_str_t value;
    for (size_t index = 0; index < sizeof PRESS_ASK_CLOSED / sizeof PRESS_ASK_CLOSED[0]; index++) {
        if (press_ask_starts(row, PRESS_ASK_CLOSED[index].row, &value)) return PRESS_ASK_CLOSED[index].words;
    }
    return NULL;
}

const char *press_ask_step_words(core_str_t rows) {
    size_t place = 0;
    core_str_t row;
    const char *first = NULL;
    bool is_closed = false;
    while (press_ask_next_row(rows, &place, &row)) {
        if (press_ask_may_stand(row)) continue;
        is_closed = true;
        if (first == NULL) first = press_ask_why_closed(row);
    }
    if (!is_closed) return NULL;
    return first != NULL ? first : PRESS_ASK_SETTLE;
}

const char *press_ask_online_words(core_str_t rows) {
    size_t place = 0;
    core_str_t row;
    core_str_t value;
    while (press_ask_next_row(rows, &place, &row)) {
        if (press_ask_starts(row, "online: ", &value) && !press_ask_may_stand(row)) return PRESS_ASK_ONLINE;
    }
    return NULL;
}
