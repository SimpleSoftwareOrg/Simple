#include "apps/club/clubd/press_form/press_form.h"

#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { FORM_BYTE_BITS = 8, FORM_SEEN_BYTES = 4, FORM_NIBBLE_BITS = 4, FORM_NIBBLE = 15, FORM_NOWHERE = SCREENASKS_OPEN_MAX };

static const char FORM_NO_BUTTON[] = "This button does not work here. Load the page again.";
static const char FORM_OLD_PAGE[] = "This page is old. Load it again.";
static const char FORM_NO_QUESTION[] = "This question is no longer open. Look at the page again.";
static const char FORM_CHANGED[] = "Something changed meanwhile, so nothing was done. Press the button again to see how it stands now.";
static const char FORM_UNABLE[] = "No question could be opened just now. Try again.";
static const char FORM_FULL[] = "Too many questions are open right now. Wait a moment and try again.";

typedef struct form_kept {
    screenasks_number number;
    const front_press_name *name;
    uint32_t person;
    uint32_t args_bytes;
    char args[PRESS_FORM_ARGS_MAX];
} form_kept;

typedef struct form_desk {
    const press_form_host *host;
    const root_memory *memory;
    ports_clock_t mono;
    ports_random_t random;
    bool has_ports;
    uint8_t reserved[7];
    screenasks_book book;
    screenasks_question question;
    form_kept kept[SCREENASKS_OPEN_MAX];
    press_form_room room;
} form_desk;

static form_desk form_place;

void press_form_told(const press_form_host *host, const root_memory *memory) {
    memset(&form_place, 0, offsetof(form_desk, room));
    form_place.host = host;
    form_place.memory = memory;
}

void press_form_ports(const ports_clock_t *mono, const ports_random_t *random) {
    bool has_mono = mono != NULL && mono->ops != NULL && mono->ops->now_ms != NULL;
    form_place.has_ports = has_mono && random != NULL && random->ops != NULL && random->ops->fill != NULL;
    form_place.mono = form_place.has_ports ? *mono : (ports_clock_t){0};
    form_place.random = form_place.has_ports ? *random : (ports_random_t){0};
}

static uint64_t form_now(void) {
    return form_place.mono.ops->now_ms(form_place.mono.ctx);
}

static press_form_step form_said(press_form_out *out, const char *words) {
    out->words = words;
    return PRESS_FORM_SAID;
}

static press_form_step form_refused(press_form_out *out, core_str_t words) {
    return press_form_refusal(words, out->ready) ? PRESS_FORM_ANSWERED : form_said(out, FORM_NO_BUTTON);
}

static bool form_fault_named(press_form_room *room, core_str_t words) {
    core_str_t name = {0};
    core_str_t said = {0};
    const pressfields_field *field;
    core_buf_t text;
    if (!core_str_split_once(words, core_str_from_cstr(": "), &name, &said)) return false;
    field = pressfields_named(&room->fields, name);
    if (field == NULL || field->filled == PRESSFIELDS_SERVER || said.len >= sizeof room->faults.rows[0].said.text) return false;
    room->faults = (pressfields_faults){.count = 1};
    room->faults.rows[0].name = field->name;
    core_buf_start(&text, room->faults.rows[0].said.text, sizeof room->faults.rows[0].said.text);
    core_buf_put_str(&text, said);
    return !core_buf_overflow(&text);
}

static press_form_step form_look_refused(press_form_room *room, press_form_out *out) {
    core_str_t words = core_buf_str(&room->words);
    if (!form_fault_named(room, words)) return form_refused(out, words);
    return press_form_faults(&room->faults, out->ready) ? PRESS_FORM_ANSWERED : form_said(out, FORM_NO_BUTTON);
}

static bool form_open_room(press_form_looking *looking, const pageserve_press *press) {
    press_form_room *room = &form_place.room;
    *looking = (press_form_looking){.host = form_place.host, .memory = form_place.memory, .room = room, .now_utc = press->now_utc,
                                    .person = press->person.number};
    core_buf_start(&room->args, room->args_bytes, sizeof room->args_bytes);
    core_buf_start(&room->words, room->words_bytes, sizeof room->words_bytes);
    core_buf_start(&room->sets, room->sets_bytes, sizeof room->sets_bytes);
    return core_arena_init(&room->arena, room->arena_bytes, sizeof room->arena_bytes);
}

static bool form_read_args(press_form_looking *looking) {
    press_form_room *room = looking->room;
    return json_parse(&room->arena, core_buf_str(&room->args), NULL, &looking->args, NULL) == JSON_OK;
}

static bool form_takes(const pressfields *fields, uint8_t filled) {
    for (uint32_t index = 0; index < fields->count; index++) {
        if (fields->rows[index].filled == filled) return true;
    }
    return false;
}

static bool form_label_unwanted(const pressfields *fields, const pageserve_press *press) {
    if (press->form == PRESSBODY_FILLED) return false;
    return (press->thing.len > 0 && !form_takes(fields, PRESSFIELDS_THING)) || (press->seen.len > 0 && !form_takes(fields, PRESSFIELDS_SEEN));
}

static bool form_page_is_old(const press_form_room *room) {
    for (uint32_t index = 0; index < room->faults.count; index++) {
        const pressfields_field *field = pressfields_named(&room->fields, room->faults.rows[index].name);
        if (field == NULL || (field->filled != PRESSFIELDS_THING && field->filled != PRESSFIELDS_SEEN)) return false;
    }
    return room->faults.count > 0;
}

static press_form_step form_faults(press_form_room *room, press_form_out *out) {
    if (form_page_is_old(room)) return form_said(out, FORM_OLD_PAGE);
    return press_form_faults(&room->faults, out->ready) ? PRESS_FORM_ANSWERED : form_said(out, FORM_NO_BUTTON);
}

static pressfields_rc form_read(press_form_looking *looking, const front_press_name *name, const pageserve_press *press) {
    press_form_room *room = looking->room;
    pressfields_given given = {.thing = press->thing, .seen = press->seen};
    if (!press_form_describe(name, &room->fields, &room->arena) || form_label_unwanted(&room->fields, press)) return PRESSFIELDS_STRANGE;
    if (press->form == PRESSBODY_FILLED && json_parse(&room->arena, press->fields, NULL, &given.fields, NULL) != JSON_OK) return PRESSFIELDS_STRANGE;
    pressfields_rc found = pressfields_read(&room->fields, &given, &room->args, &room->faults);
    if (found != PRESSFIELDS_READ) return found;
    return form_read_args(looking) ? PRESSFIELDS_READ : PRESSFIELDS_STRANGE;
}

static bool form_mark(const press_form_room *room, uint8_t shown[PRESS_SHOWN_BYTES]) {
    static char bytes[PRESS_FORM_ARGS_MAX + FORM_WORDS_BYTES + FORM_SETS_BYTES + 2];
    core_buf_t all;
    core_buf_start(&all, bytes, sizeof bytes);
    core_buf_put_str(&all, core_buf_str(&room->args));
    core_buf_put_char(&all, '\n');
    core_buf_put_str(&all, core_buf_str(&room->words));
    core_buf_put_char(&all, '\n');
    core_buf_put_str(&all, core_buf_str(&room->sets));
    return !core_buf_overflow(&all) && sha256_of(bytes, core_buf_len(&all), shown);
}

static bool form_seen_number(const press_form_looking *looking, uint32_t *number) {
    const pressfields *fields = &looking->room->fields;
    uint64_t found = 0;
    for (uint32_t index = 0; index < fields->count; index++) {
        if (fields->rows[index].filled != PRESSFIELDS_SEEN) continue;
        if (!json_get_u64(json_obj_get(looking->args, fields->rows[index].name), &found) || found > UINT32_MAX) return false;
        *number = found & UINT32_MAX;
        return true;
    }
    return false;
}

static bool form_shown(const press_form_looking *looking, uint8_t shown[PRESS_SHOWN_BYTES]) {
    uint32_t number = 0;
    memset(shown, 0, PRESS_SHOWN_BYTES);
    if (!form_seen_number(looking, &number)) return form_mark(looking->room, shown);
    for (uint32_t place = 0; place < FORM_SEEN_BYTES; place++) shown[place] = number >> (place * FORM_BYTE_BITS) & UINT8_MAX;
    return true;
}

static bool form_command(const press_form_looking *looking, const front_press_name *name, press_form_command *command) {
    command->family = name->family;
    command->action = name->action;
    return press_form_merge(looking, command);
}

static bool form_is_kept(uint32_t place) {
    const form_kept *kept = &form_place.kept[place];
    const screenasks_press press = {.number = kept->number, .person = kept->person, .now = form_now()};
    screenasks_question held;
    return kept->name != NULL && screenasks_look(&form_place.book, &press, &held);
}

static uint32_t form_free_place(void) {
    uint32_t place = 0;
    while (place < SCREENASKS_OPEN_MAX && form_is_kept(place)) place++;
    return place;
}

static void form_hex(const screenasks_number *number, char hex[FORM_HEX_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < SCREENASKS_NUMBER_BYTES; index++) {
        hex[index * 2u] = digits[number->bytes[index] >> FORM_NIBBLE_BITS];
        hex[index * 2u + 1u] = digits[number->bytes[index] & FORM_NIBBLE];
    }
}

static const char *form_keep(const press_form_looking *looking, const front_press_name *name, const screenasks_number *number) {
    screenasks_question *question = &form_place.question;
    core_str_t args = core_buf_str(&looking->room->args);
    *question = (screenasks_question){.person = looking->person, .action = press_ask_action_of(name->family, name->action), .part = 1, .parts = 1,
                                      .offers_yes = true};
    if (args.len > PRESS_FORM_ARGS_MAX || !form_mark(looking->room, question->shown)) return FORM_UNABLE;
    screenasks_opened opened = screenasks_open(&form_place.book, question, number, form_now());
    if (opened != SCREENASKS_OPENED) return opened == SCREENASKS_FULL ? FORM_FULL : FORM_UNABLE;
    uint32_t place = form_free_place();
    if (place == FORM_NOWHERE) return FORM_UNABLE;
    form_kept *kept = &form_place.kept[place];
    *kept = (form_kept){.number = *number, .name = name, .person = looking->person, .args_bytes = args.len & UINT32_MAX};
    memcpy(kept->args, args.ptr, args.len);
    return NULL;
}

static press_form_step form_ask(press_form_looking *looking, const front_press_name *name, press_form_out *out) {
    screenasks_number number = {0};
    char hex[FORM_HEX_BYTES];
    press_form_look look = press_form_look_of(name);
    if (!form_place.has_ports) return form_said(out, FORM_UNABLE);
    if (look != NULL && !look(looking)) return form_look_refused(looking->room, out);
    if (form_place.random.ops->fill(form_place.random.ctx, number.bytes, sizeof number.bytes) != PORTS_RANDOM_OK) return form_said(out, FORM_UNABLE);
    form_hex(&number, hex);
    if (!press_form_card(looking, name, hex, out->ready)) return form_said(out, FORM_UNABLE);
    const char *words = form_keep(looking, name, &number);
    if (words == NULL) return PRESS_FORM_ANSWERED;
    out->ready->len = 0;
    return form_said(out, words);
}

press_form_step press_form_tap(const front_press_name *name, const pageserve_press *press, press_form_out *out) {
    press_form_looking looking;
    if (!form_open_room(&looking, press)) return form_said(out, FORM_NO_BUTTON);
    pressfields_rc found = form_read(&looking, name, press);
    if (found == PRESSFIELDS_STRANGE) return form_said(out, FORM_NO_BUTTON);
    const char *words = press_form_right(&looking, name);
    if (words != NULL) return form_said(out, words);
    if (found == PRESSFIELDS_FAULTS) return form_faults(looking.room, out);
    if (name->opened == FRONT_PRESS_ASKED) return form_ask(&looking, name, out);
    if (name->opened != FRONT_PRESS_AT_ONCE || !form_shown(&looking, out->command->shown)) return form_said(out, FORM_NO_BUTTON);
    return form_command(&looking, name, out->command) ? PRESS_FORM_SENDS : form_said(out, FORM_NO_BUTTON);
}

static uint32_t form_kept_place(const pageserve_press *press) {
    uint32_t place = 0;
    while (place < SCREENASKS_OPEN_MAX) {
        const form_kept *kept = &form_place.kept[place];
        bool same = kept->name != NULL && kept->person == press->person.number && memcmp(kept->number.bytes, press->number, sizeof kept->number.bytes) == 0;
        if (same && form_place.has_ports && form_is_kept(place)) return place;
        place++;
    }
    return FORM_NOWHERE;
}

const front_press_name *press_form_holds(const pageserve_press *press) {
    uint32_t place = form_kept_place(press);
    return place == FORM_NOWHERE ? NULL : form_place.kept[place].name;
}

static screenasks_press form_press_of(const pageserve_press *press) {
    screenasks_press item = {.person = press->person.number, .now = form_now()};
    memcpy(item.number.bytes, press->number, sizeof item.number.bytes);
    return item;
}

static press_form_step form_carry_out(const form_kept *kept, const pageserve_press *press, press_form_out *out) {
    press_form_looking looking;
    press_form_look look = press_form_look_of(kept->name);
    if (!form_open_room(&looking, press)) return form_said(out, FORM_NO_QUESTION);
    core_buf_put(&looking.room->args, kept->args, kept->args_bytes);
    if (!form_read_args(&looking)) return form_said(out, FORM_NO_QUESTION);
    const char *words = press_form_right(&looking, kept->name);
    if (words != NULL) return form_said(out, words);
    if (look != NULL && !look(&looking)) return form_refused(out, core_buf_str(&looking.room->words));
    if (!form_mark(looking.room, out->command->shown)) return form_said(out, FORM_NO_QUESTION);
    if (memcmp(out->command->shown, form_place.question.shown, PRESS_SHOWN_BYTES) != 0) return form_said(out, FORM_CHANGED);
    return form_command(&looking, kept->name, out->command) ? PRESS_FORM_SENDS : form_said(out, FORM_NO_QUESTION);
}

press_form_step press_form_yes(const pageserve_press *press, press_form_out *out) {
    uint32_t place = form_kept_place(press);
    if (place == FORM_NOWHERE) return form_said(out, FORM_NO_QUESTION);
    const screenasks_press item = form_press_of(press);
    screenasks_answer answer = screenasks_yes(&form_place.book, &item, &form_place.question);
    if (answer == SCREENASKS_EARLY) return PRESS_FORM_EARLY;
    if (answer != SCREENASKS_DONE) return form_said(out, FORM_NO_QUESTION);
    press_form_step step = form_carry_out(&form_place.kept[place], press, out);
    form_place.kept[place] = (form_kept){0};
    return step;
}

screenasks_answer press_form_no(const pageserve_press *press) {
    uint32_t place = form_kept_place(press);
    if (place == FORM_NOWHERE) return SCREENASKS_GONE;
    const screenasks_press item = form_press_of(press);
    form_place.kept[place] = (form_kept){0};
    return screenasks_no(&form_place.book, &item, &form_place.question);
}
