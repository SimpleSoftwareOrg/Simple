#include "lib/view/screenframe/src/screenframe_work.h"

typedef struct frame_note {
    bool (*shown)(const frame_work *work);
    core_str_t (*says)(frame_work *work);
    const char *name;
    const char *button;
    const char *event;
    bool warns;
    uint8_t reserved[7];
} frame_note;

static bool notes_alerts(const frame_work *work) {
    return work->missing > 0;
}

static core_str_t notes_alerts_words(frame_work *work) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_u64(&work->words, work->missing);
    core_buf_put_str(&work->words, core_str_from_cstr(work->missing == 1 ? " alert needs you" : " alerts need you"));
    return core_buf_str(&work->words);
}

static bool notes_unsure(const frame_work *work) {
    return work->page->alerts.state == SCREENFRAME_FAILED;
}

static core_str_t notes_unsure_words(frame_work *work) {
    return frame_words(work, "The alerts could not be read just now. So this page does not know if something is stuck. Load it again.", (core_str_t){0});
}

static bool notes_unseen(const frame_work *work) {
    return work->page->approves_unseen;
}

static core_str_t notes_unseen_words(frame_work *work) {
    return frame_words(work, "You may approve posts, but you cannot see the list. An owner can change that: ~.", work->page->owners);
}

static bool notes_said(const frame_work *work) {
    return work->page->said.len > 0;
}

static core_str_t notes_said_words(frame_work *work) {
    return work->page->said;
}

static bool notes_try(const frame_work *work) {
    return work->page->trying;
}

static core_str_t notes_try_words(frame_work *work) {
    return frame_words(work, "This is a try. Nobody else sees it, and nothing has changed yet.", (core_str_t){0});
}

static bool notes_made(const frame_work *work) {
    return work->page->maker.len > 0;
}

static core_str_t notes_made_words(frame_work *work) {
    frame_words(work, "This version was made by ~, ", work->page->maker);
    core_buf_put_str(&work->words, work->page->made);
    core_buf_put_char(&work->words, '.');
    return core_buf_str(&work->words);
}

static const frame_note notes_all[] = {
    {.shown = notes_alerts, .says = notes_alerts_words, .name = "alerts", .button = "Show", .event = "_alerts", .warns = true},
    {.shown = notes_unsure, .says = notes_unsure_words, .name = "unsure", .warns = true},
    {.shown = notes_unseen, .says = notes_unseen_words, .name = "unseen"},
    {.shown = notes_try, .says = notes_try_words, .name = "try", .button = "Throw it away", .event = "_drop"},
    {.shown = notes_said, .says = notes_said_words, .name = "said"},
    {.shown = notes_made, .says = notes_made_words, .name = "made"},
};
enum { NOTES_COUNT = sizeof notes_all / sizeof *notes_all };

static bool notes_button(const frame_work *work, const frame_note *note) {
    return note->button != NULL && !(note->shown == notes_alerts && work->page->alerts.drawn_here);
}

static void notes_source(frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    core_str_t name = work->page->doc->sources[index].name;
    if (frame_says_failed(work->page, index)) {
        frame_put(work->out, ",'state_~':", name);
        frame_put_string(work->out, frame_words(work, "~ could not be read just now. Load the page again.", source->name));
    } else if (frame_says_denied(work->page, index)) {
        frame_put(work->out, ",'state_~':", name);
        frame_words(work, "You do not have access to ~. An owner can give it to you: ", source->area);
        core_buf_put_str(&work->words, work->page->owners);
        core_buf_put_char(&work->words, '.');
        frame_put_string(work->out, core_buf_str(&work->words));
    }
}

void frame_notes_words(frame_work *work) {
    for (uint32_t index = 0; index < NOTES_COUNT; index++) {
        const frame_note *note = &notes_all[index];
        if (!note->shown(work)) continue;
        frame_put(work->out, ",'~':", core_str_from_cstr(note->name));
        frame_put_string(work->out, note->says(work));
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) notes_source(work, index);
}

static bool notes_state(const frame_work *work, uint32_t index) {
    return frame_says_failed(work->page, index) || frame_says_denied(work->page, index);
}

void frame_notes_ids(frame_work *work) {
    for (uint32_t index = 0; index < NOTES_COUNT; index++) {
        if (notes_all[index].shown(work)) frame_put(work->out, "'_~',", core_str_from_cstr(notes_all[index].name));
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        if (notes_state(work, index)) frame_put(work->out, "'_state_~',", work->page->doc->sources[index].name);
    }
}

static void notes_card(frame_work *work, core_str_t name, const frame_note *note) {
    bool warns = note->warns;
    bool button = notes_button(work, note);
    frame_put(work->out, ",{'id':'_~','component':'Card','child':'_~_b'},{'id':'_~_b','component':'Column','align':'start','children':[", name);
    if (warns) frame_put(work->out, "'_~_r',", name);
    frame_put(work->out, "'_~_t'", name);
    if (button) frame_put(work->out, ",'_~_go'", name);
    frame_put(work->out, "]},{'id':'_~_t','component':'Text','juiVerbatim':true,'text':{'@path':'/_/~'}}", name);
    if (warns) frame_put(work->out, ",{'id':'_~_r','component':'Row','align':'center','children':['_~_i','_~_h']}", name);
    if (warns) frame_put(work->out, ",{'id':'_~_i','component':'Icon','name':'warning'},{'id':'_~_h','component':'Text','text':'Attention','weight':1}", name);
    if (!button) return;
    frame_put(work->out, ",{'id':'_~_go','component':'Button','child':'_~_go_t','action':{'event':", name);
    frame_put(work->out, "{'name':'~','context':{}}}}", core_str_from_cstr(note->event));
    frame_put(work->out, ",{'id':'_~_go_t','component':'Text','text':", name);
    frame_put(work->out, "'~'}", core_str_from_cstr(note->button));
}

static void notes_state_card(frame_work *work, core_str_t name) {
    frame_put(work->out, ",{'id':'_state_~','component':'Card','child':'_state_~_t'}", name);
    frame_put(work->out, ",{'id':'_state_~_t','component':'Text','juiVerbatim':true,'text':{'@path':'/_/state_~'}}", name);
}

void frame_notes_parts(frame_work *work) {
    for (uint32_t index = 0; index < NOTES_COUNT; index++) {
        if (notes_all[index].shown(work)) notes_card(work, core_str_from_cstr(notes_all[index].name), &notes_all[index]);
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        if (notes_state(work, index)) notes_state_card(work, work->page->doc->sources[index].name);
    }
}
