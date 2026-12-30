#include "apps/factory/loop/read/loopevent.h"

#include <stddef.h>

#include "apps/factory/loop/read/looptext.h"
#include "lib/fmt/jdom/jdom.h"

static const char *const loopevent_whats[LOOPEVENT_WHATS] = {
    [LOOPEVENT_ASKED] = "asked",
    [LOOPEVENT_STARTED] = "started",
    [LOOPEVENT_ENDED] = "ended",
    [LOOPEVENT_ASKED_READING] = "asked_reading",
    [LOOPEVENT_ASIDE] = "aside",
    [LOOPEVENT_DONE] = "done",
    [LOOPEVENT_YES] = "yes",
    [LOOPEVENT_NO] = "no",
    [LOOPEVENT_PRESSED] = "pressed",
    [LOOPEVENT_QUEUED] = "queued",
    [LOOPEVENT_PULL] = "pull",
    [LOOPEVENT_RERUN] = "rerun",
    [LOOPEVENT_STOPPING] = "stopping",
    [LOOPEVENT_RETRY] = "retry",
    [LOOPEVENT_LABELS] = "labels",
    [LOOPEVENT_LABELLED] = "labelled",
    [LOOPEVENT_WORD] = "word",
    [LOOPEVENT_HALT] = "halt",
    [LOOPEVENT_GO] = "go",
    [LOOPEVENT_REST] = "rest",
    [LOOPEVENT_TIDIED] = "tidied",
    [LOOPEVENT_REFUSED] = "refused",
    [LOOPEVENT_PUBLISHED] = "published",
    [LOOPEVENT_DISCARDED] = "discarded",
    [LOOPEVENT_RED] = "red",
    [LOOPEVENT_LEAVES] = "leaves",
    [LOOPEVENT_LEFT] = "left",
    [LOOPEVENT_BESIDE] = "beside",
    [LOOPEVENT_KEPT] = "kept",
    [LOOPEVENT_TAKEN_BACK] = "taken_back",
};

static const char *const loopevent_texts[LOOPEVENT_TEXTS] = {
    [LOOPEVENT_WORD_TEXT] = "word", [LOOPEVENT_KIND] = "kind",   [LOOPEVENT_THEN] = "then",     [LOOPEVENT_STATE] = "state",
    [LOOPEVENT_CAUSE] = "cause",    [LOOPEVENT_WHY] = "why",     [LOOPEVENT_DIGEST] = "digest", [LOOPEVENT_TREE] = "tree",
    [LOOPEVENT_BASE] = "base",      [LOOPEVENT_HEAD] = "head",   [LOOPEVENT_NOTE] = "note",     [LOOPEVENT_NAMES] = "names",
    [LOOPEVENT_WORDS] = "words",    [LOOPEVENT_BY] = "by",
};

static const char *const loopevent_numbers[LOOPEVENT_NUMBERS] = {
    [LOOPEVENT_ISSUE] = "issue",     [LOOPEVENT_FOR] = "for",         [LOOPEVENT_RUN] = "run",          [LOOPEVENT_WAIT] = "wait",
    [LOOPEVENT_SECONDS] = "seconds", [LOOPEVENT_READERS] = "readers", [LOOPEVENT_PULL_NUMBER] = "pull", [LOOPEVENT_UNTIL] = "until",
    [LOOPEVENT_BYTES] = "bytes",
};

static const char *const loopevent_flags[LOOPEVENT_FLAGS] = {
    [LOOPEVENT_BAD] = "bad", [LOOPEVENT_CLOSES] = "closes", [LOOPEVENT_ON] = "on", [LOOPEVENT_FOUND] = "found", [LOOPEVENT_AGENT] = "agent"};

static const uint32_t loopevent_needs[LOOPEVENT_WHATS] = {
    [LOOPEVENT_ASKED] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_STARTED] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_RUN,
    [LOOPEVENT_ENDED] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_RUN,
    [LOOPEVENT_ASKED_READING] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_ASIDE] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_DONE] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_YES] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_NO] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_PRESSED] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_QUEUED] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_PULL] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_PULL_NUMBER,
    [LOOPEVENT_RERUN] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_STOPPING] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_RETRY] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_LABELS] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_LABELLED] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_WORD] = 1u << LOOPEVENT_FOR,
    [LOOPEVENT_TIDIED] = 1u << LOOPEVENT_RUN,
    [LOOPEVENT_REFUSED] = 1u << LOOPEVENT_ISSUE,
    [LOOPEVENT_PUBLISHED] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_PULL_NUMBER,
    [LOOPEVENT_DISCARDED] = 1u << LOOPEVENT_RUN,
    [LOOPEVENT_RED] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_PULL_NUMBER,
    [LOOPEVENT_LEAVES] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_PULL_NUMBER,
    [LOOPEVENT_LEFT] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_PULL_NUMBER,
    [LOOPEVENT_BESIDE] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_RUN,
    [LOOPEVENT_KEPT] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_RUN,
    [LOOPEVENT_TAKEN_BACK] = 1u << LOOPEVENT_ISSUE | 1u << LOOPEVENT_RUN,
};

const char *loopevent_name(loopevent_what what) {
    return what < LOOPEVENT_WHATS ? loopevent_whats[what] : "other";
}

loopevent_answer loopevent_flag_of(bool value) {
    return value ? LOOPEVENT_TRUE : LOOPEVENT_FALSE;
}

static const json_value_t *loopevent_get(const json_value_t *root, const char *name) {
    return json_obj_get(root, core_str_from_cstr(name));
}

static loopevent_what loopevent_what_of(core_str_t name) {
    loopevent_what what = LOOPEVENT_ASKED;
    while (what < LOOPEVENT_WHATS && !looptext_is(name, loopevent_whats[what])) what++;
    return what;
}

static bool loopevent_read_numbers(const json_value_t *root, loopevent *event) {
    for (size_t index = 0; index < LOOPEVENT_NUMBERS; index++) {
        const json_value_t *value = loopevent_get(root, loopevent_numbers[index]);
        if (value != NULL && (!json_get_i64(value, &event->number[index]) || event->number[index] < 0)) return false;
    }
    return true;
}

static bool loopevent_read_flags(const json_value_t *root, loopevent *event) {
    for (size_t index = 0; index < LOOPEVENT_FLAGS; index++) {
        const json_value_t *value = loopevent_get(root, loopevent_flags[index]);
        bool said = false;
        if (value == NULL) continue;
        if (!json_get_bool(value, &said)) return false;
        event->flag[index] = loopevent_flag_of(said);
    }
    return true;
}

static void loopevent_read_texts(const json_value_t *root, loopevent *event) {
    for (size_t index = 0; index < LOOPEVENT_TEXTS; index++) {
        event->text[index] = json_str_or(loopevent_get(root, loopevent_texts[index]), event->text[index]);
    }
}

static bool loopevent_complete(const loopevent *event) {
    const uint32_t needs = event->what < LOOPEVENT_WHATS ? loopevent_needs[event->what] : 0;
    for (uint32_t index = 0; index < LOOPEVENT_NUMBERS; index++) {
        if ((needs >> index & 1u) != 0 && event->number[index] <= 0) return false;
    }
    if (event->what != LOOPEVENT_ENDED) return true;
    return event->text[LOOPEVENT_KIND].len > 0 && event->text[LOOPEVENT_THEN].len > 0;
}

bool loopevent_read_order(core_arena_t *arena, core_str_t line, loopevent *event) {
    const json_value_t *root = NULL;
    const json_value_t *when = NULL;
    core_str_t what;
    *event = (loopevent){.what = LOOPEVENT_WHATS};
    if (json_parse(arena, line, NULL, (json_output_t){&root, NULL}) != JSON_OK || !json_get_str(loopevent_get(root, "what"), &what)) return false;
    when = loopevent_get(root, "at");
    if (when != NULL && (!json_get_i64(when, &event->when) || event->when <= 0)) return false;
    event->what = loopevent_what_of(what);
    loopevent_read_texts(root, event);
    return loopevent_read_numbers(root, event) && loopevent_read_flags(root, event) && loopevent_complete(event);
}

bool loopevent_read(core_arena_t *arena, core_str_t line, loopevent *event) {
    return loopevent_read_order(arena, line, event) && event->when > 0;
}

static bool loopevent_says(const loopevent *event, uint32_t number) {
    const uint32_t needs = event->what < LOOPEVENT_WHATS ? loopevent_needs[event->what] : 0;
    if (event->what == LOOPEVENT_ENDED && (number == LOOPEVENT_WAIT || number == LOOPEVENT_SECONDS)) return true;
    if ((event->what == LOOPEVENT_TIDIED || event->what == LOOPEVENT_DISCARDED) && number == LOOPEVENT_BYTES) return true;
    return event->number[number] != 0 || (needs >> number & 1u) != 0;
}

static void loopevent_write_numbers(json_writer_t *writer, const loopevent *event) {
    for (uint32_t index = 0; index < LOOPEVENT_NUMBERS; index++) {
        if (!loopevent_says(event, index)) continue;
        json_w_key(writer, core_str_from_cstr(loopevent_numbers[index]));
        json_w_i64(writer, event->number[index]);
    }
}

static void loopevent_write_texts(json_writer_t *writer, const loopevent *event) {
    for (size_t index = 0; index < LOOPEVENT_TEXTS; index++) {
        if (event->text[index].ptr == NULL) continue;
        json_w_key(writer, core_str_from_cstr(loopevent_texts[index]));
        json_w_string(writer, event->text[index]);
    }
}

static void loopevent_write_flags(json_writer_t *writer, const loopevent *event) {
    for (size_t index = 0; index < LOOPEVENT_FLAGS; index++) {
        if (event->flag[index] == LOOPEVENT_NOT_SAID) continue;
        json_w_key(writer, core_str_from_cstr(loopevent_flags[index]));
        json_w_bool(writer, event->flag[index] == LOOPEVENT_TRUE);
    }
}

bool loopevent_write(const loopevent *event, core_buf_t *into) {
    json_writer_t writer;
    json_w_start(&writer, into);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("at"));
    json_w_i64(&writer, event->when);
    json_w_key(&writer, core_str_from_cstr("what"));
    json_w_string(&writer, core_str_from_cstr(loopevent_name(event->what)));
    loopevent_write_numbers(&writer, event);
    loopevent_write_texts(&writer, event);
    loopevent_write_flags(&writer, event);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static void loopevent_print_name(const char *name, core_buf_t *into) {
    core_buf_put_char(into, ' ');
    looptext_put(into, name);
    core_buf_put_char(into, '=');
}

static void loopevent_print_texts(const loopevent *event, core_buf_t *into) {
    for (size_t index = 0; index < LOOPEVENT_TEXTS; index++) {
        if (index == LOOPEVENT_NOTE || event->text[index].ptr == NULL) continue;
        loopevent_print_name(loopevent_texts[index], into);
        core_buf_put_str(into, event->text[index]);
    }
}

void loopevent_print(const loopevent *event, core_buf_t *into) {
    looptext_put(into, loopevent_name(event->what));
    for (uint32_t index = 0; index < LOOPEVENT_NUMBERS; index++) {
        if (!loopevent_says(event, index)) continue;
        loopevent_print_name(loopevent_numbers[index], into);
        core_buf_put_u64(into, (uint64_t)event->number[index]);
    }
    loopevent_print_texts(event, into);
    for (size_t index = 0; index < LOOPEVENT_FLAGS; index++) {
        if (event->flag[index] == LOOPEVENT_NOT_SAID) continue;
        loopevent_print_name(loopevent_flags[index], into);
        looptext_put(into, event->flag[index] == LOOPEVENT_TRUE ? "True" : "False");
    }
}
