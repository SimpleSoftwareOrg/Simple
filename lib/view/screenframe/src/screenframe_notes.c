#include "lib/view/screenframe/src/screenframe_work.h"

enum { NOTES_BEFORE_GIVEN = 2, NOTES_NAME_BYTES = 40 };

typedef struct frame_note {
    bool (*shown)(const frame_work *work);
    core_str_t (*says)(frame_work *work);
    const char *name;
    const char *button;
    const char *event;
    bool warns;
    uint8_t reserved[7];
} frame_note;

typedef struct frame_card {
    core_str_t name;
    core_str_t button;
    core_str_t action;
    const frame_note *own;
    const screenframe_note *given;
    char bytes[NOTES_NAME_BYTES];
    bool warns;
    uint8_t reserved[7];
} frame_card;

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
    return frame_alerts_unsure(work->page);
}

static core_str_t notes_unsure_words(frame_work *work) {
    return frame_words(work, "The alerts could not be read just now. So this page does not know if something is stuck. Load it again.", (core_str_t){0});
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
    frame_begin_words(work, "This version was made by ~, ", work->page->maker);
    core_buf_put_str(&work->words, work->page->made);
    core_buf_put_char(&work->words, '.');
    return core_buf_str(&work->words);
}

static const frame_note notes_all[] = {
    {.shown = notes_alerts, .says = notes_alerts_words, .name = "alerts", .button = "Show", .event = "_alerts", .warns = true},
    {.shown = notes_unsure, .says = notes_unsure_words, .name = "unsure", .warns = true},
    {.shown = notes_try, .says = notes_try_words, .name = "try", .button = "Throw it away", .event = "_drop"},
    {.shown = notes_said, .says = notes_said_words, .name = "said"},
    {.shown = notes_made, .says = notes_made_words, .name = "made"},
};
enum { NOTES_COUNT = sizeof notes_all / sizeof *notes_all };

bool frame_notes_sound(const screenframe_page *page) {
    if (page->note_count > SCREENFRAME_NOTES_MAX || (page->note_count > 0 && page->notes == NULL)) return false;
    for (uint32_t index = 0; index < page->note_count; index++) {
        const screenframe_note *note = &page->notes[index];
        if (!screendoc_name_sound(note->name, SCREENFRAME_NOTE_NAME_MAX)) return false;
        if (note->words.len == 0 || (note->button.len > 0) != (note->action.len > 0)) return false;
    }
    return true;
}

static bool notes_own(const frame_work *work, frame_card *card, const frame_note *note) {
    bool drawn_here = note->shown == notes_alerts && work->page->alerts.drawn_here;
    if (!note->shown(work)) return false;
    card->own = note;
    card->name = core_str_from_cstr(note->name);
    card->warns = note->warns;
    if (note->button == NULL || drawn_here) return true;
    card->button = core_str_from_cstr(note->button);
    card->action = core_str_from_cstr(note->event);
    return true;
}

static bool notes_given(frame_card *card, const screenframe_note *note) {
    core_buf_t name;
    if (!core_buf_init(&name, card->bytes, sizeof card->bytes)) return false;
    core_buf_put_str(&name, core_str_from_cstr("note__"));
    core_buf_put_str(&name, note->name);
    card->given = note;
    card->name = core_buf_str(&name);
    card->button = note->button;
    card->action = note->action;
    card->warns = note->warns;
    return !core_buf_overflow(&name);
}

static uint32_t notes_places(const frame_work *work) {
    return NOTES_COUNT + work->page->note_count;
}

static bool notes_card_at(const frame_work *work, uint32_t place, frame_card *card) {
    uint32_t given = work->page->note_count;
    *card = (frame_card){0};
    if (place < NOTES_BEFORE_GIVEN) return notes_own(work, card, &notes_all[place]);
    if (place >= NOTES_BEFORE_GIVEN + given) return notes_own(work, card, &notes_all[place - given]);
    return notes_given(card, &work->page->notes[place - NOTES_BEFORE_GIVEN]);
}

static void notes_closed(core_buf_t *words, const screenframe_page *page, core_str_t area) {
    bool person = page->closed.len == 0;
    core_buf_put_str(words, person ? core_str_from_cstr("You do not have access to ") : page->closed);
    frame_name(words, area);
    if (person && page->owners.len > 0) {
        core_buf_put_str(words, core_str_from_cstr(". "));
        frame_name(words, page->owners);
        core_buf_put_str(words, core_str_from_cstr(" can give it to you."));
        return;
    }
    core_buf_put_str(words, core_str_from_cstr(person ? ". Ask an owner of the club." : "."));
}

bool frame_source_words(core_buf_t *words, const screenframe_page *page, uint32_t index) {
    const screenframe_source *source = &page->sources[index];
    if (frame_says_failed(page, index)) {
        frame_name(words, source->name);
        core_buf_put_str(words, core_str_from_cstr(" could not be read just now. Load the page again."));
        return true;
    }
    if (!frame_says_denied(page, index)) return false;
    notes_closed(words, page, source->area);
    return true;
}

static void notes_source(frame_work *work, uint32_t index) {
    core_buf_truncate(&work->words, 0);
    if (!frame_source_words(&work->words, work->page, index)) return;
    frame_put(work->out, ",'state__~':", work->page->doc->sources[index].name);
    frame_put_string(work->out, core_buf_str(&work->words));
}

void frame_notes_words(frame_work *work) {
    frame_card card;
    for (uint32_t place = 0; place < notes_places(work); place++) {
        if (!notes_card_at(work, place, &card)) continue;
        frame_put(work->out, ",'~':", card.name);
        frame_put_string(work->out, card.own != NULL ? card.own->says(work) : card.given->words);
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) notes_source(work, index);
}

static bool notes_state(const frame_work *work, uint32_t index) {
    return frame_says_failed(work->page, index) || frame_says_denied(work->page, index);
}

void frame_notes_ids(frame_work *work) {
    frame_card card;
    for (uint32_t place = 0; place < notes_places(work); place++) {
        if (notes_card_at(work, place, &card)) frame_put(work->out, "'_~',", card.name);
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        if (notes_state(work, index)) frame_put(work->out, "'_state__~',", work->page->doc->sources[index].name);
    }
}

static void notes_warning(core_buf_t *out, core_str_t name) {
    frame_put(out, ",{'id':'_~__top','component':'Row','align':'center','children':['_~__icon','_~__head']}", name);
    frame_put(out, ",{'id':'_~__icon','component':'Icon','name':'warning'}", name);
    frame_put(out, ",{'id':'_~__head','component':'Text','text':'Attention','weight':1}", name);
}

static void notes_button(core_buf_t *out, const frame_card *card) {
    frame_put(out, ",{'id':'_~__button','component':'Button','child':'_~__label','action':{'event':{'name':", card->name);
    frame_put_string(out, card->action);
    frame_put(out, ",'context':{}}}},{'id':'_~__label','component':'Text','text':", card->name);
    frame_put_string(out, card->button);
    core_buf_put_char(out, '}');
}

static void notes_card(core_buf_t *out, const frame_card *card) {
    bool button = card->button.len > 0;
    frame_put(out, ",{'id':'_~','component':'Card','child':'_~__body'}", card->name);
    frame_put(out, ",{'id':'_~__body','component':'Column','align':'start','children':[", card->name);
    if (card->warns) frame_put(out, "'_~__top',", card->name);
    frame_put(out, "'_~__text'", card->name);
    if (button) frame_put(out, ",'_~__button'", card->name);
    frame_put(out, "]},{'id':'_~__text','component':'Text','juiVerbatim':true,'text':{'@path':'/_/~'}}", card->name);
    if (card->warns) notes_warning(out, card->name);
    if (button) notes_button(out, card);
}

static void notes_state_card(frame_work *work, core_str_t name) {
    frame_put(work->out, ",{'id':'_state__~','component':'Card','child':'_state__~__text'}", name);
    frame_put(work->out, ",{'id':'_state__~__text','component':'Text','juiVerbatim':true,'text':{'@path':'/_/state__~'}}", name);
}

void frame_notes_parts(frame_work *work) {
    frame_card card;
    for (uint32_t place = 0; place < notes_places(work); place++) {
        if (notes_card_at(work, place, &card)) notes_card(work->out, &card);
    }
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        if (notes_state(work, index)) notes_state_card(work, work->page->doc->sources[index].name);
    }
}
