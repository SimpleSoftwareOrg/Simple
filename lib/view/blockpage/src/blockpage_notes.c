#include "lib/view/blockpage/src/blockpage_internal.h"

enum { NOTES_DRAWN = 14 };

static const char notes_parts[] =
    ",{'id':'_notes','component':'Column','children':{'path':'/_/notes','componentId':'_note'}},{'id':'_note','component':'Card','child':'_note__in'}"
    ",{'id':'_note__top','component':'Column','children':{'path':'warns','componentId':'_note__head'}}"
    ",{'id':'_note__head','component':'Row','align':'center','children':['_note__sign','_note__look']}"
    ",{'id':'_note__sign','component':'Icon','name':'warning'},{'id':'_note__look','component':'Text','text':'Attention','weight':1}"
    ",{'id':'_note__words','component':'Text','juiVerbatim':true,'text':{'@path':'words'}}";

static const char notes_quiet[] = ",{'id':'_note__in','component':'Column','align':'start','children':['_note__top','_note__words']}";

static const char notes_pressed[] =
    ",{'id':'_note__in','component':'Column','align':'start','children':['_note__top','_note__words','_note__press']}"
    ",{'id':'_note__press','component':'Column','align':'start','children':{'path':'buttons','componentId':'_note__button'}}"
    ",{'id':'_note__button','component':'Button','child':'_note__words'"
    ",'action':{'event':{'name':'note.press','context':{'note':{'@path':'note'},'press':{'@path':'press'}}}}}";

static bool notes_action_sound(core_str_t action) {
    for (size_t place = 0; place < action.len; place++) {
        unsigned char letter = (unsigned char)action.ptr[place];
        if (letter != '_' && letter != '.' && !(letter >= 'a' && letter <= 'z') && !(letter >= '0' && letter <= '9')) return false;
    }
    return action.len > 0 && action.len <= BLOCKPAGE_ACTION_BYTES;
}

static bool notes_button_sound(const blockpage_button *button) {
    return blockpage_says(button->words) && notes_action_sound(button->action);
}

static bool notes_sound(const blockpage_page *page, uint32_t index) {
    const blockpage_note *note = &page->notes[index];
    for (uint32_t before = 0; before < index; before++) {
        if (core_str_eq(page->notes[before].name, note->name)) return false;
    }
    return screendoc_name_sound(note->name, BLOCKPAGE_NAME_BYTES) && blockpage_says(note->words);
}

static bool notes_have_button(const blockpage_page *page) {
    for (uint32_t index = 0; page->notes != NULL && index < page->note_count; index++) {
        const blockpage_button *buttons = page->notes[index].buttons;
        for (uint32_t place = 0; place < BLOCKPAGE_NOTE_BUTTONS; place++) {
            if (notes_button_sound(&buttons[place])) return true;
        }
    }
    return false;
}

void blockpage_notes_parts(blockpage_work *work) {
    frame_put(&work->parts, notes_parts, (core_str_t){0});
    frame_put(&work->parts, notes_have_button(&work->build->page) ? notes_pressed : notes_quiet, (core_str_t){0});
}

static void notes_words(blockpage_work *work, core_str_t words, size_t most) {
    core_buf_truncate(&work->words, 0);
    blockpage_clean(&work->words, words, most);
    frame_put_string(&work->data, core_buf_str(&work->words));
}

static void notes_button(blockpage_work *work, const blockpage_note *note, const blockpage_button *button) {
    core_buf_t *out = &work->data;
    if (button->words.len == 0 && button->action.len == 0) return;
    if (!notes_button_sound(button)) {
        work->buttons_lost++;
        return;
    }
    blockpage_next(out);
    frame_put(out, "{'id':'~','note':'", button->action);
    frame_put(out, "~','words':", note->name);
    notes_words(work, button->words, BLOCKPAGE_TITLE_BYTES);
    frame_put(out, ",'press':'~'}", button->action);
}

static void notes_row(blockpage_work *work, const blockpage_note *note) {
    core_buf_t *out = &work->data;
    blockpage_next(out);
    frame_put(out, "{'id':'~','words':", note->name);
    notes_words(work, note->words, BLOCKPAGE_WORDS_BYTES);
    frame_put(out, note->warns ? ",'warns':[{}],'buttons':[" : ",'warns':[],'buttons':[", note->name);
    for (uint32_t index = 0; index < BLOCKPAGE_NOTE_BUTTONS; index++) notes_button(work, note, &note->buttons[index]);
    frame_put(out, "]}", note->name);
    work->extra += NOTES_DRAWN;
}

void blockpage_notes_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    uint32_t written = 0;
    work->buttons_lost = 0;
    frame_put(&work->data, "'notes':[", (core_str_t){0});
    for (uint32_t index = 0; page->notes != NULL && written < BLOCKPAGE_NOTES && index < page->note_count; index++) {
        if (!notes_sound(page, index)) continue;
        notes_row(work, &page->notes[index]);
        written++;
    }
    core_buf_put_char(&work->data, ']');
    work->notes_lost = page->notes_left + page->note_count - written;
}
