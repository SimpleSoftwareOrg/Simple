#include "lib/view/blockpage/notes/blockpage_note_card.h"

#include "lib/view/screenframe/screenframe_put.h"

static const char note_parts[] =
    ",{'id':'_notes','component':'Column','children':{'path':'/_/notes','componentId':'_note'}},{'id':'_note','component':'Card','child':'_note__in'}"
    ",{'id':'_note__top','component':'Column','children':{'path':'warns','componentId':'_note__head'}}"
    ",{'id':'_note__head','component':'Row','align':'center','children':['_note__sign','_note__look']}"
    ",{'id':'_note__sign','component':'Icon','name':'warning'},{'id':'_note__look','component':'Text','text':'Attention','weight':1}"
    ",{'id':'_note__words','component':'Text','juiVerbatim':true,'text':{'@path':'words'}}";

static const char note_quiet[] = ",{'id':'_note__in','component':'Column','align':'start','children':['_note__top','_note__words']}";

static const char note_pressed[] =
    ",{'id':'_note__in','component':'Column','align':'start','children':['_note__top','_note__words','_note__press']}"
    ",{'id':'_note__press','component':'Column','align':'start','children':{'path':'buttons','componentId':'_note__button'}}"
    ",{'id':'_note__button','component':'Button','child':'_note__words'"
    ",'action':{'event':{'name':'note.press','context':{'note':{'@path':'note'},'press':{'@path':'press'}}}}}";

void blockpage_note_card_parts(core_buf_t *out, bool pressed) {
    frame_put(out, note_parts, (core_str_t){0});
    frame_put(out, pressed ? note_pressed : note_quiet, (core_str_t){0});
}

bool blockpage_note_deed_sound(core_str_t deed, size_t most) {
    for (size_t place = 0; place < deed.len; place++) {
        unsigned char letter = (unsigned char)deed.ptr[place];
        if (letter != '_' && letter != '.' && !(letter >= 'a' && letter <= 'z') && !(letter >= '0' && letter <= '9')) return false;
    }
    return deed.len > 0 && deed.len <= most;
}
