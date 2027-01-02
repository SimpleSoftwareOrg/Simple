#include "apps/club/clubd/press_form/press_form.h"

#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(PRESSBODY_FIELDS_MAX >= PRESSFIELDS_PAYLOAD_MAX, "pressbody holds the full pressfields payload");

enum { FORM_BYTE_BITS = 8, FORM_SEEN_BYTES = 4, FORM_NOWHERE = SCREENASKS_OPEN_MAX };

static const char FORM_NO_BUTTON[] = "This button does not work here. Load the page again.";
static const char FORM_OLD_PAGE[] = "This page is old. Load it again.";
static const char FORM_NO_QUESTION[] = "This question is no longer open. Look at the page again.";
static const char FORM_CHANGED[] = "Something changed meanwhile, so nothing was done. Press the button again to see how it stands now.";
static const char FORM_UNABLE[] = "No question could be opened just now. Try again.";
static const char FORM_FULL[] = "Too many questions are open right now. Wait a moment and try again.";

void press_form_told(press_form_desk *desk, const root_page_ports *ports, press_ask_desk *asks, clubd_screens_room *screens) {
    memset(desk, 0, offsetof(press_form_desk, room));
    desk->ports = ports;
    desk->asks = asks;
    desk->screens = screens;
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
    memset(&room->faults, 0, offsetof(pressfields_faults, work));
    room->faults.count = 1;
    room->faults.rows[0].name = field->name;
    core_buf_start(&text, room->faults.rows[0].said.text, sizeof room->faults.rows[0].said.text);
    core_buf_put_str(&text, said);
    return !core_buf_overflow(&text);
}

static press_form_step form_look_refused(press_form_room *room, press_form_out *out) {
    core_str_t words = core_buf_str(&room->words);
    if (!form_fault_named(room, words)) return form_refused(out, words);
    return press_form_faults(room, out->ready) ? PRESS_FORM_ANSWERED : form_said(out, FORM_NO_BUTTON);
}

static bool form_not_from_its_row(const front_press_name *name, const pageserve_press *press) {
    return name->opened == FRONT_PRESS_AT_ONCE && press->form == PRESSBODY_FILLED;
}

static bool form_open_room(press_form_desk *desk, press_form_looking *looking, const pageserve_press *press) {
    press_form_room *room = &desk->room;
    *looking = (press_form_looking){.ports = desk->ports, .room = room, .screens = desk->screens, .now_utc = press->now_utc, .now_ms = press->now_ms,
                                    .person = press->person.number};
    core_buf_start(&room->args, room->args_bytes, sizeof room->args_bytes);
    core_buf_start(&room->words, room->words_bytes, sizeof room->words_bytes);
    core_buf_start(&room->sets, room->sets_bytes, sizeof room->sets_bytes);
    room->sets_replaces = false;
    return core_arena_init(&room->arena, room->arena_bytes, sizeof room->arena_bytes);
}

static bool form_read_args(press_form_looking *looking) {
    press_form_room *room = looking->room;
    return json_parse(&room->arena, core_buf_str(&room->args), NULL, (json_output_t){&looking->args, NULL}) == JSON_OK;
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
    return press_form_faults(room, out->ready) ? PRESS_FORM_ANSWERED : form_said(out, FORM_NO_BUTTON);
}

static pressfields_rc form_read(press_form_looking *looking, const front_press_name *name, const pageserve_press *press) {
    press_form_room *room = looking->room;
    pressfields_given given = {.thing = press->thing, .seen = press->seen};
    if (!press_form_describe(name, &room->fields, &room->arena) || form_label_unwanted(&room->fields, press)) return PRESSFIELDS_STRANGE;
    if (press->form == PRESSBODY_FILLED &&
        json_parse(&room->arena, press->fields, NULL, (json_output_t){&given.fields, NULL}) != JSON_OK) return PRESSFIELDS_STRANGE;
    pressfields_rc found = pressfields_read(&room->fields, &given, &room->args, &room->faults);
    if (found != PRESSFIELDS_READ) return found;
    return form_read_args(looking) ? PRESSFIELDS_READ : PRESSFIELDS_STRANGE;
}

static bool form_mark(press_form_room *room, uint8_t shown[PRESS_SHOWN_BYTES]) {
    core_buf_t all;
    core_buf_start(&all, room->mark_bytes, sizeof room->mark_bytes);
    core_buf_put_str(&all, core_buf_str(&room->args));
    core_buf_put_char(&all, '\n');
    core_buf_put_str(&all, core_buf_str(&room->words));
    core_buf_put_char(&all, '\n');
    core_buf_put_str(&all, core_buf_str(&room->sets));
    return !core_buf_overflow(&all) && sha256_of(room->mark_bytes, core_buf_len(&all), shown);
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

static bool form_is_kept(const press_form_desk *desk, uint32_t place, uint64_t now_ms) {
    const press_form_kept *kept = &desk->kept[place];
    const screenasks_press press = {.number = kept->number, .person = kept->person, .now = now_ms};
    screenasks_question held;
    return kept->name != NULL && screenasks_look(&desk->book, &press, &held);
}

static void form_drop_kept(press_form_desk *desk, uint32_t place) {
    uint32_t start = desk->kept[place].args_offset;
    uint32_t len = desk->kept[place].args_bytes;
    if (len > 0u && start + len <= desk->kept_used) {
        memmove(desk->kept_args + start, desk->kept_args + start + len, desk->kept_used - (start + len));
        for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
            if (desk->kept[index].name != NULL && desk->kept[index].args_offset > start) desk->kept[index].args_offset -= len;
        }
        desk->kept_used -= len;
    }
    desk->kept[place] = (press_form_kept){0};
}

static uint32_t form_free_place(press_form_desk *desk, uint64_t now_ms) {
    uint32_t found = FORM_NOWHERE;
    for (uint32_t place = 0; place < SCREENASKS_OPEN_MAX; place++) {
        if (desk->kept[place].name != NULL && !form_is_kept(desk, place, now_ms)) form_drop_kept(desk, place);
        if (found == FORM_NOWHERE && desk->kept[place].name == NULL) found = place;
    }
    return found;
}

static bool form_merge_fits(const press_form_looking *looking) {
    press_form_command *probe = core_arena_alloc(&looking->room->arena, sizeof *probe, _Alignof(press_form_command));
    return probe != NULL && press_form_merge(looking, probe);
}

static uint32_t form_store_args(press_form_desk *desk, const char *bytes, uint32_t count) {
    uint32_t offset = desk->kept_used;
    memcpy(desk->kept_args + offset, bytes, count);
    desk->kept_used += count;
    return offset;
}

const char *press_form_keep(press_form_desk *desk, const press_form_looking *looking, const front_press_name *name, const screenasks_number *number) {
    screenasks_question *question = &desk->question;
    core_str_t args = core_buf_str(&looking->room->args);
    uint32_t args_bytes = 0u;
    *question = (screenasks_question){.person = looking->person, .action = press_ask_action_of(name->family, name->action), .part = 1, .parts = 1,
                                      .offers_yes = true};
    if (!core_narrow_u32(args.len, &args_bytes) || args_bytes > PRESS_FORM_ARGS_MAX) return FORM_UNABLE;
    if (!form_merge_fits(looking) || !form_mark(looking->room, question->shown)) return FORM_UNABLE;
    uint32_t place = form_free_place(desk, looking->now_ms);
    if (place == FORM_NOWHERE) return FORM_UNABLE;
    if (args_bytes > FORM_KEPT_BYTES - desk->kept_used) return FORM_FULL;
    screenasks_opened opened = screenasks_open(&desk->book, question, number, looking->now_ms);
    if (opened != SCREENASKS_OPENED) return opened == SCREENASKS_FULL ? FORM_FULL : FORM_UNABLE;
    uint32_t offset = form_store_args(desk, args.ptr, args_bytes);
    desk->kept[place] = (press_form_kept){.number = *number, .name = name, .person = looking->person,
                                          .args_offset = offset, .args_bytes = args_bytes};
    return NULL;
}

static press_form_step form_ask(press_form_desk *desk, press_form_looking *looking, const front_press_name *name, press_form_out *out) {
    press_ask_number opened;
    if (!press_form_look(looking, name)) return form_look_refused(looking->room, out);
    if (!press_ask_desk_open_one(desk->asks, &opened)) return form_said(out, FORM_UNABLE);
    if (!press_form_card(looking, name, opened.hex, out->ready)) return form_said(out, FORM_UNABLE);
    const char *words = press_form_keep(desk, looking, name, &opened.number);
    if (words == NULL) return PRESS_FORM_ANSWERED;
    out->ready->len = 0;
    return form_said(out, words);
}

press_form_step press_form_tap(press_form_desk *desk, const front_press_name *name, const pageserve_press *press, press_form_out *out) {
    press_form_looking looking;
    if (form_not_from_its_row(name, press) || !form_open_room(desk, &looking, press)) return form_said(out, FORM_NO_BUTTON);
    pressfields_rc found = form_read(&looking, name, press);
    if (found == PRESSFIELDS_STRANGE) return form_said(out, FORM_NO_BUTTON);
    const char *words = press_form_right(&looking, name);
    if (words != NULL) return form_said(out, words);
    if (found == PRESSFIELDS_FAULTS) return form_faults(looking.room, out);
    if (name->opened == FRONT_PRESS_ASKED) return form_ask(desk, &looking, name, out);
    if (name->opened != FRONT_PRESS_AT_ONCE || !form_shown(&looking, out->command->shown)) return form_said(out, FORM_NO_BUTTON);
    return form_command(&looking, name, out->command) ? PRESS_FORM_SENDS : form_said(out, FORM_NO_BUTTON);
}

static uint32_t form_kept_place(const press_form_desk *desk, const pageserve_press *press) {
    uint32_t place = 0;
    while (place < SCREENASKS_OPEN_MAX) {
        const press_form_kept *kept = &desk->kept[place];
        bool same = kept->name != NULL && kept->person == press->person.number && memcmp(kept->number.bytes, press->number, sizeof kept->number.bytes) == 0;
        if (same && form_is_kept(desk, place, press->now_ms)) return place;
        place++;
    }
    return FORM_NOWHERE;
}

const front_press_name *press_form_holds(const press_form_desk *desk, const pageserve_press *press) {
    uint32_t place = form_kept_place(desk, press);
    return place == FORM_NOWHERE ? NULL : desk->kept[place].name;
}

static screenasks_press form_press_of(const pageserve_press *press) {
    screenasks_press item = {.person = press->person.number, .now = press->now_ms};
    memcpy(item.number.bytes, press->number, sizeof item.number.bytes);
    return item;
}

static press_form_step form_carry_out(press_form_desk *desk, const press_form_kept *kept, const pageserve_press *press, press_form_out *out) {
    press_form_looking looking;
    if (!form_open_room(desk, &looking, press)) return form_said(out, FORM_NO_QUESTION);
    core_buf_put(&looking.room->args, desk->kept_args + kept->args_offset, kept->args_bytes);
    if (!form_read_args(&looking)) return form_said(out, FORM_NO_QUESTION);
    const char *words = press_form_right(&looking, kept->name);
    if (words != NULL) return form_said(out, words);
    if (!press_form_look(&looking, kept->name)) return form_refused(out, core_buf_str(&looking.room->words));
    if (!form_mark(looking.room, out->command->shown)) return form_said(out, FORM_NO_QUESTION);
    if (memcmp(out->command->shown, desk->question.shown, PRESS_SHOWN_BYTES) != 0) return form_said(out, FORM_CHANGED);
    return form_command(&looking, kept->name, out->command) ? PRESS_FORM_SENDS : form_said(out, FORM_NO_QUESTION);
}

press_form_step press_form_yes(press_form_desk *desk, const pageserve_press *press, press_form_out *out) {
    uint32_t place = form_kept_place(desk, press);
    if (place == FORM_NOWHERE) return form_said(out, FORM_NO_QUESTION);
    const screenasks_press item = form_press_of(press);
    screenasks_answer answer = screenasks_yes(&desk->book, &item, &desk->question);
    if (answer == SCREENASKS_EARLY) return PRESS_FORM_EARLY;
    if (answer != SCREENASKS_DONE) return form_said(out, FORM_NO_QUESTION);
    press_form_step step = form_carry_out(desk, &desk->kept[place], press, out);
    form_drop_kept(desk, place);
    return step;
}

screenasks_answer press_form_no(press_form_desk *desk, const pageserve_press *press) {
    uint32_t place = form_kept_place(desk, press);
    if (place == FORM_NOWHERE) return SCREENASKS_GONE;
    const screenasks_press item = form_press_of(press);
    form_drop_kept(desk, place);
    return screenasks_no(&desk->book, &item, &desk->question);
}
