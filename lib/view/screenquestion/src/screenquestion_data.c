#include "lib/view/screenframe/screenframe_put.h"
#include "lib/view/screenquestion/src/screenquestion_work.h"

static void data_text(core_buf_t *out, core_str_t text, bool first) {
    frame_put(out, first ? "{'text':" : ",{'text':", (core_str_t){0});
    frame_put_string(out, text);
    core_buf_put_char(out, '}');
}

static core_str_t data_fact(ask_work *work, uint32_t item) {
    const screenquestion_fact *fact = &work->asks->facts[item];
    if (work->bare || !ask_needs(work, item)) return (core_str_t){0};
    if (ask_sound(work, item)) work->filled |= 1U << item;
    if (ask_sound(work, item) && fact->state == SCREENQUESTION_NONE) return core_str_from_cstr(ask_fact_of(item)->none);
    bool there = fact->state == SCREENQUESTION_THERE && !screenframe_empty(&work->asks->letters, fact->words);
    return there ? fact->words : core_str_from_cstr("could not be read");
}

static void data_facts(ask_work *work) {
    core_buf_put_char(work->out, '[');
    for (uint32_t item = 0; item < SCREENQUESTION_FACTS_MAX; item++) {
        if (item > 0) core_buf_put_char(work->out, ',');
        frame_put_string(work->out, data_fact(work, item));
    }
    core_buf_put_char(work->out, ']');
}

static void data_pictures(ask_work *work) {
    bool sound = ask_sound(work, SCREENQUESTION_PICTURES);
    core_buf_put_char(work->out, '[');
    for (uint32_t index = 0; sound && index < work->asks->picture_count; index++) {
        if (index > 0) core_buf_put_char(work->out, ',');
        frame_put_string(work->out, work->asks->pictures[index]);
    }
    core_buf_put_char(work->out, ']');
    if (sound) work->filled |= 1U << SCREENQUESTION_PICTURES;
}

static void data_pieces(ask_work *work) {
    bool sound = ask_sound(work, SCREENQUESTION_TEXT);
    core_buf_put_char(work->out, '[');
    for (uint32_t index = 0; sound && index < work->text.piece_count; index++) data_text(work->out, work->text.pieces[index], index == 0);
    core_buf_put_char(work->out, ']');
    if (sound && work->text.piece_count > 0) work->filled |= 1U << SCREENQUESTION_TEXT;
}

void ask_data(ask_work *work) {
    const screenquestion *asks = work->asks;
    frame_put(work->out, "{'_':{'number':'~'", asks->number);
    frame_put(work->out, ",'hash':'~','who':", ask_hex(asks->hash, SCREENQUESTION_HASH_LETTERS) ? asks->hash : (core_str_t){0});
    frame_put_string(work->out, asks->person);
    frame_put(work->out, ",'waits':", (core_str_t){0});
    frame_put_string(work->out, work->waits);
    frame_put(work->out, "},'says':[", (core_str_t){0});
    for (uint32_t index = 0; index < work->say_count; index++) data_text(work->out, work->says[index], index == 0);
    frame_put(work->out, "],'facts':", (core_str_t){0});
    data_facts(work);
    frame_put(work->out, ",'pictures':", (core_str_t){0});
    data_pictures(work);
    frame_put(work->out, ",'pieces':", (core_str_t){0});
    data_pieces(work);
    frame_put(work->out, ",'~':[]}", core_str_from_cstr(screendoc_answers));
}
