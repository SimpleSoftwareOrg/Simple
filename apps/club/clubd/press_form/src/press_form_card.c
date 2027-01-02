#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/base/core/narrow.h"

enum { CARD_FAULT_WORDS = 160 };

static bool card_start(json_writer_t *writer, core_buf_t *buffer, press_ask_ready *ready, const char *outcome) {
    ready->len = 0;
    if (!core_buf_init(buffer, ready->bytes, sizeof ready->bytes) || !json_w_init(writer, buffer)) return false;
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("outcome"));
    json_w_string(writer, core_str_from_cstr(outcome));
    return true;
}

static bool card_end(json_writer_t *writer, const core_buf_t *buffer, press_ask_ready *ready) {
    json_w_end_object(writer);
    if (!json_w_done(writer) || core_buf_len(buffer) > UINT32_MAX) return false;
    ready->len = core_at_most_u32(core_buf_len(buffer), sizeof ready->bytes);
    return true;
}

static void card_member(json_writer_t *writer, const char *name, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_string(writer, value);
}

bool press_form_refusal(core_str_t words, press_ask_ready *ready) {
    json_writer_t writer;
    core_buf_t buffer;
    if (!card_start(&writer, &buffer, ready, "not_done")) return false;
    card_member(&writer, "words", words);
    return card_end(&writer, &buffer, ready);
}

static void card_fault_key(json_writer_t *writer, const pressfields_fault *fault) {
    char key[128];
    core_buf_t out;
    if (!fault->has_row) {
        json_w_key(writer, fault->name);
        return;
    }
    CORE_BUF_START(&out, key);
    core_buf_put_str(&out, core_str_from_cstr("Row "));
    core_buf_put_u64(&out, (uint64_t)fault->row + 1u);
    if (fault->cell.len > 0) {
        core_buf_put_str(&out, core_str_from_cstr(", "));
        core_buf_put_str(&out, fault->cell);
    }
    json_w_key(writer, core_buf_overflow(&out) ? fault->name : core_buf_str(&out));
}

static bool card_of_list(const press_form_room *room, const pressfields_fault *fault) {
    const pressfields_field *field = pressfields_named(&room->fields, fault->name);
    return !fault->has_row && field != NULL && field->kind == PRESSFIELDS_ROWS;
}

__attribute__((noinline)) static void card_fault_words(json_writer_t *writer, const press_form_room *room) {
    char bytes[CARD_FAULT_WORDS];
    core_buf_t words;
    bool list = room->faults.count == 1 && card_of_list(room, &room->faults.rows[0]);
    CORE_BUF_START(&words, bytes);
    core_buf_put_str(&words, core_str_from_cstr("Nothing changed yet. "));
    core_buf_put_str(&words, core_str_from_cstr(list ? room->faults.rows[0].said.text : "Look at the marked fields."));
    card_member(writer, "words", core_buf_str(&words));
}

static void card_fault(json_writer_t *writer, const press_form_room *room, const pressfields_fault *fault) {
    if (room->faults.count == 1 && card_of_list(room, fault)) return;
    card_fault_key(writer, fault);
    json_w_string(writer, core_str_from_cstr(fault->said.text));
}

bool press_form_faults(const press_form_room *room, press_ask_ready *ready) {
    const pressfields_faults *faults = &room->faults;
    json_writer_t writer;
    core_buf_t buffer;
    if (!card_start(&writer, &buffer, ready, "faults")) return false;
    card_fault_words(&writer, room);
    json_w_key(&writer, core_str_from_cstr("faults"));
    json_w_begin_object(&writer);
    for (uint32_t index = 0; index < faults->count && index < PRESSFIELDS_FAULTS_MAX; index++) {
        card_fault(&writer, room, &faults->rows[index]);
    }
    if (faults->more > 0) card_member(&writer, "more", core_str_from_cstr("More faults were left out."));
    json_w_end_object(&writer);
    return card_end(&writer, &buffer, ready);
}

static char card_capital(char letter) {
    static const char small[] = "abcdefghijklmnopqrstuvwxyz";
    static const char large[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (size_t place = 0; place < sizeof small - 1u; place++) {
        if (small[place] == letter) return large[place];
    }
    return letter;
}

static void card_label(core_buf_t *line, core_str_t name) {
    for (size_t place = 0; place < name.len; place++) {
        char letter = name.ptr[place];
        if (place == 0) letter = card_capital(letter);
        if (letter == '_') letter = ' ';
        core_buf_put_char(line, letter);
    }
    core_buf_put_str(line, core_str_from_cstr(": "));
}

static void card_value(core_buf_t *line, const pressfields_field *field, const json_value_t *value) {
    core_str_t text = {0};
    bool yes = false;
    if (json_get_str(value, &text) || json_number_text(value, &text)) core_buf_put_str(line, text);
    if (json_get_bool(value, &yes)) core_buf_put_str(line, core_str_from_cstr(yes ? "yes" : "no"));
    if (field->kind == PRESSFIELDS_MONEY) core_buf_put_str(line, core_str_from_cstr(" euro"));
}

static void card_given(json_writer_t *writer, const press_form_looking *looking) {
    press_form_room *room = looking->room;
    for (uint32_t index = 0; index < room->fields.count; index++) {
        const pressfields_field *field = &room->fields.rows[index];
        const json_value_t *value = json_obj_get(looking->args, field->name);
        core_buf_t line;
        if (value == NULL || field->kind == PRESSFIELDS_ROWS) continue;
        core_buf_start(&line, room->line_bytes, sizeof room->line_bytes);
        card_label(&line, field->name);
        card_value(&line, field, value);
        json_w_string(writer, core_buf_str(&line));
    }
}

static void card_seen(json_writer_t *writer, core_str_t words) {
    core_str_t rest = words;
    while (rest.len > 0) {
        core_str_t line = {0};
        core_str_halve(rest, core_str_from_cstr("\n"), &line, &rest);
        if (line.len > 0) json_w_string(writer, line);
    }
}

static void card_title(json_writer_t *writer, const char *verb) {
    char bytes[FACE_VERB_LETTERS * 2];
    core_buf_t title;
    core_buf_start(&title, bytes, sizeof bytes);
    core_buf_put_str(&title, core_str_from_cstr(verb));
    core_buf_put_char(&title, '?');
    card_member(writer, "title", core_buf_str(&title));
}

static bool card_has_rows(const pressfields *fields) {
    for (uint32_t index = 0; index < fields->count; index++) {
        if (fields->rows[index].kind == PRESSFIELDS_ROWS) return true;
    }
    return false;
}

static void card_lines(json_writer_t *writer, const press_form_looking *looking, bool of_a_try) {
    json_w_key(writer, core_str_from_cstr("lines"));
    json_w_begin_array(writer);
    if (!of_a_try && !card_has_rows(&looking->room->fields)) card_given(writer, looking);
    json_w_end_array(writer);
}

static void card_more(json_writer_t *writer, core_str_t seen, const char *warning) {
    json_w_key(writer, core_str_from_cstr("more"));
    json_w_begin_array(writer);
    card_seen(writer, seen);
    if (warning != NULL) json_w_string(writer, core_str_from_cstr(warning));
    json_w_end_array(writer);
}

bool press_form_card(const press_form_looking *looking, const front_press_name *name, const char *hex, press_ask_ready *ready) {
    json_writer_t writer;
    core_buf_t buffer;
    const face_deed *deed = press_form_deed(name);
    if (deed == NULL || deed->verb == NULL || !card_start(&writer, &buffer, ready, "ask")) return false;
    card_member(&writer, "number", (core_str_t){.ptr = hex, .len = PRESS_ASK_HEX_BYTES});
    card_title(&writer, deed->verb);
    card_lines(&writer, looking, name->family == FRONT_PRESS_SCREENS);
    card_more(&writer, core_buf_str(&looking->room->words), deed->warning);
    card_member(&writer, "yes", core_str_from_cstr(deed->verb));
    card_member(&writer, "no", core_str_from_cstr("Not now"));
    json_w_key(&writer, core_str_from_cstr("wait_ms"));
    json_w_u64(&writer, SCREENASKS_WAIT_MS);
    return card_end(&writer, &buffer, ready);
}
