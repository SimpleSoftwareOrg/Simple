#include "lib/view/blockpage/src/blockpage_internal.h"

enum { NOTES_DRAWN = 14 };

static const char notes_parts[] =
    ",{'id':'_notes','component':'Column','children':{'path':'/_/notes','componentId':'_note'}},{'id':'_note','component':'Card','child':'_note__in'}"
    ",{'id':'_note__in','component':'Column','align':'start','children':['_note__top','_note__words','_note__press']}"
    ",{'id':'_note__top','component':'Column','children':{'path':'warns','componentId':'_note__head'}}"
    ",{'id':'_note__head','component':'Row','align':'center','children':['_note__sign','_note__look']}"
    ",{'id':'_note__sign','component':'Icon','name':'warning'},{'id':'_note__look','component':'Text','text':'Attention','weight':1}"
    ",{'id':'_note__words','component':'Text','juiVerbatim':true,'text':{'@path':'words'}}"
    ",{'id':'_note__press','component':'Column','align':'start','children':{'path':'buttons','componentId':'_note__button'}}"
    ",{'id':'_note__button','component':'Button','child':'_note__label'"
    ",'action':{'event':{'name':'_note','context':{'note':{'@path':'note'},'press':{'@path':'press'}}}}}"
    ",{'id':'_note__label','component':'Text','juiVerbatim':true,'text':{'@path':'words'}}";

static bool notes_action_sound(core_str_t action) {
    for (size_t place = 0; place < action.len; place++) {
        unsigned char letter = (unsigned char)action.ptr[place];
        if (letter != '_' && letter != '.' && !(letter >= 'a' && letter <= 'z') && !(letter >= '0' && letter <= '9')) return false;
    }
    return action.len > 0 && action.len <= BLOCKPAGE_ACTION_BYTES;
}

static bool notes_buttons_sound(const blockpage_note *note) {
    for (uint32_t index = 0; index < BLOCKPAGE_NOTE_BUTTONS; index++) {
        const blockpage_button *button = &note->buttons[index];
        if (button->words.len == 0 && button->action.len == 0) continue;
        if (!blockpage_words_sound(button->words, BLOCKPAGE_TITLE_BYTES) || !notes_action_sound(button->action)) return false;
        if (index > 0 && note->buttons[index - 1].words.len == 0) return false;
    }
    return true;
}

bool blockpage_notes_sound(const blockpage_page *page) {
    if (page->note_count > BLOCKPAGE_NOTES || (page->note_count > 0 && page->notes == NULL)) return false;
    for (uint32_t index = 0; index < page->note_count; index++) {
        const blockpage_note *note = &page->notes[index];
        if (!screendoc_name_sound(note->name, BLOCKPAGE_NAME_BYTES) || !blockpage_words_sound(note->words, BLOCKPAGE_WORDS_BYTES)) return false;
        if (!notes_buttons_sound(note)) return false;
        for (uint32_t before = 0; before < index; before++) {
            if (core_str_eq(page->notes[before].name, note->name)) return false;
        }
    }
    return true;
}

void blockpage_notes_parts(blockpage_work *work) {
    frame_put(&work->parts, notes_parts, (core_str_t){0});
}

static void notes_row(blockpage_work *work, const blockpage_note *note) {
    core_buf_t *out = &work->data;
    blockpage_next(out);
    frame_put(out, "{'id':'~','words':", note->name);
    frame_put_string(out, note->words);
    frame_put(out, note->warns ? ",'warns':[{}],'buttons':[" : ",'warns':[],'buttons':[", note->name);
    for (uint32_t index = 0; index < BLOCKPAGE_NOTE_BUTTONS && note->buttons[index].words.len > 0; index++) {
        blockpage_next(out);
        frame_put(out, "{'id':'~','note':'", note->buttons[index].action);
        frame_put(out, "~','words':", note->name);
        frame_put_string(out, note->buttons[index].words);
        frame_put(out, ",'press':'~'}", note->buttons[index].action);
    }
    frame_put(out, "]}", note->name);
    work->extra += NOTES_DRAWN;
}

void blockpage_notes_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    frame_put(&work->data, "'notes':[", (core_str_t){0});
    for (uint32_t index = 0; index < page->note_count; index++) notes_row(work, &page->notes[index]);
    core_buf_put_char(&work->data, ']');
}
