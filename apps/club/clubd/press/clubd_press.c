#include "apps/club/clubd/press/clubd_press_desk.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/press/press.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_press.h"

typedef struct press_say {
    const char *outcome;
    const char *words;
} press_say;

_Static_assert((int)CLUBD_PRESS_KNOWHOW + 1 == (int)FRONT_PRESS_KNOWHOW, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_POSTING + 1 == (int)FRONT_PRESS_POSTING, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_NOTIFICATIONS + 1 == (int)FRONT_PRESS_NOTIFICATIONS, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_MONEY + 1 == (int)FRONT_PRESS_MONEY, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_SCREENS + 1 == (int)FRONT_PRESS_SCREENS, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_SALES + 1 == (int)FRONT_PRESS_SALES, "the switch and the table name the same families");
_Static_assert(CLUBD_PRESS_ARGS_BYTES >= PRESS_ASK_ARGS_MAX, "a seat has room for the arguments of a post");
_Static_assert(offsetof(clubd_press_seat, args) >= sizeof(press_asked), "a seat keeps the event and its arguments");

static const char SEAT_NO_QUESTION[] = "This question is no longer open. Look at the page again.";
static const char SEAT_NO_BUTTON[] = "This button does not work here. Load the page again.";
static const char SEAT_STILL[] = "Your last press is still at work. Wait a moment and look at the page.";
static const char SEAT_OTHER[] = "Somebody else is signed in on this phone now. Load the page again.";
static const char SEAT_FORM_EARLY[] = "Wait a moment, look at the question, then press.";
static const char SEAT_EARLY[] = "Wait a moment before you press Approve.";
static const char SEAT_UNKNOWN[] = "Not known whether it was done. Load the page again.";
static const char SEAT_CLOSED[] = "{\"outcome\":\"closed\"}";
static const char SEAT_BOOK[] = "press.book";
static const char SEAT_POSTING_APPROVE[] = "posting.approve";

static const press_say seat_says[] = {
    [PRESS_STATUS_DONE] = {"done", "Done."},
    [PRESS_STATUS_REFUSED] = {"refused", "Not done. It may have changed meanwhile: load the page again."},
    [PRESS_STATUS_NOT_KNOWN] = {"unknown", "Not known whether it was done. Load the page again."},
    [PRESS_STATUS_WAITS] = {"waits", "On its way."},
};

void clubd_press_desk_told(clubd_press_desk *desk, const clubd_press_facts *facts) {
    memset(desk->seats, 0, sizeof desk->seats);
    desk->ports = facts->ports;
    desk->rules = facts->rules;
    press_ask_desk_clear(&desk->asks);
    press_form_told(&desk->form, facts->ports, &desk->asks, facts->screens);
}

void clubd_press_desk_ports(clubd_press_desk *desk, const ports_clock_t *mono, const ports_random_t *random) {
    press_ask_desk_ports(&desk->asks, mono, random);
}

static void seat_clear(clubd_press_seat *seat) {
    if (seat->ready.len > 0 && seat->ready.len <= sizeof seat->ready.bytes) memset(seat->ready.bytes, 0, seat->ready.len);
    memset(seat, 0, offsetof(clubd_press_seat, ready));
    seat->ready.len = 0;
}

const press_book *clubd_press_desk_book(const clubd_press_desk *desk) {
    uint32_t bytes = 0;
    const root_page_ports *ports = desk->ports;
    const void *state = ports == NULL ? NULL : ports->state(ports->context, CLUB_FRONT, SEAT_BOOK, &bytes);
    return bytes == sizeof(press_book) ? state : NULL;
}

static bool seat_same(const clubd_press_seat *seat, const pageserve_press_handle *handle) {
    return seat->taken && seat->handle.ticket == handle->ticket && seat->handle.person == handle->person && seat->handle.place == handle->place;
}

static bool seat_family_on(const clubd_press_desk *desk, clubd_press_family family) {
    return desk->rules.is_on != NULL && desk->rules.is_on(desk->rules.context, family);
}

bool clubd_press_desk_on(const clubd_press_desk *desk, clubd_press_family family) {
    return seat_family_on(desk, family);
}

static bool seat_is_on(const clubd_press_desk *desk, uint16_t family) {
    switch (family) {
    case FRONT_PRESS_KNOWHOW: return seat_family_on(desk, CLUBD_PRESS_KNOWHOW);
    case FRONT_PRESS_POSTING: return seat_family_on(desk, CLUBD_PRESS_POSTING);
    case FRONT_PRESS_NOTIFICATIONS: return seat_family_on(desk, CLUBD_PRESS_NOTIFICATIONS);
    case FRONT_PRESS_MONEY: return seat_family_on(desk, CLUBD_PRESS_MONEY);
    case FRONT_PRESS_SCREENS: return seat_family_on(desk, CLUBD_PRESS_SCREENS);
    case FRONT_PRESS_SALES: return seat_family_on(desk, CLUBD_PRESS_SALES);
    default: return false;
    }
}

static bool seat_is_posting_approve(const pageserve_press *press) {
    return press->form == PRESSBODY_TAP && core_str_eq(press->tap, core_str_from_cstr(SEAT_POSTING_APPROVE));
}

static uint64_t seat_conn(const pageserve_press *press) {
    return (uint64_t)PRESS_CONN_MARK << PRESS_CONN_MARK_BIT | press->starts << PRESS_CONN_STARTS_BIT | press->handle.ticket;
}

static bool seat_fill(const clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press, uint8_t kind) {
    uint64_t conn = seat_conn(press);
    const press_form_command *command = &desk->command;
    if (press->handle.ticket > UINT32_MAX || !press_conn_valid(conn, press->starts) || command->args_bytes > sizeof seat->args) return false;
    memcpy(seat->asked.number, press->number, sizeof seat->asked.number);
    memcpy(seat->asked.shown, command->shown, sizeof seat->asked.shown);
    memcpy(seat->args, command->args, command->args_bytes);
    seat->args_bytes = command->args_bytes;
    seat->asked.conn = conn;
    seat->asked.starts = press->starts;
    seat->asked.person = press->person.number;
    seat->asked.args_bytes = seat->args_bytes;
    seat->asked.family = command->family;
    seat->asked.action = command->action;
    seat->asked.kind = kind;
    return true;
}

static press_status seat_status(const clubd_press_seat *seat, const press_book *book) {
    const press_wanted wanted = {.number = seat->asked.number, .shown = seat->asked.shown,
                                 .args = (const unsigned char *)seat->args, .args_bytes = seat->args_bytes,
                                 .person = seat->asked.person, .family = seat->asked.family, .action = seat->asked.action};
    return press_lookup(book, &wanted);
}

static bool seat_is_of_another(const clubd_press_desk *desk, const pageserve_press *press) {
    if (press->has_who == 0) return false;
    return desk->rules.is_marked_for == NULL || !desk->rules.is_marked_for(desk->rules.context, press->person.number, press->who);
}

static bool seat_push(clubd_press_desk *desk, const clubd_press_seat *seat) {
    evhost_input input = {.system = CLUB_FRONT, .kind = MCP_PRESS_ASKED, .payload = desk->event};
    memcpy(desk->event, &seat->asked, sizeof seat->asked);
    memcpy(desk->event + sizeof seat->asked, seat->args, seat->args_bytes);
    input.len = core_at_most_u32(sizeof seat->asked + seat->args_bytes, sizeof desk->event);
    return desk->ports->push(desk->ports->context, &input);
}

static const char *seat_send(clubd_press_desk *desk, const clubd_press_seat *seat) {
    const press_book *book = clubd_press_desk_book(desk);
    if (book == NULL) return SEAT_NO_BUTTON;
    if (seat_status(seat, book) != PRESS_STATUS_UNKNOWN) return NULL;
    if (!seat_is_on(desk, seat->asked.family)) return SEAT_NO_BUTTON;
    if (press_person_waits(book, seat->asked.person)) return SEAT_STILL;
    if (!press_has_room(book)) return press_full_message();
    return seat_push(desk, seat) ? NULL : SEAT_NO_BUTTON;
}

static void seat_mark_unknown(clubd_press_seat *seat) {
    seat->outcome = "unknown";
    seat->closed = SEAT_UNKNOWN;
}

static bool seat_fill_post(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press, const screenasks_question *held) {
    uint32_t expected = press_ask_action_of(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE);
    if (held->action != expected || held->argument_bytes == 0 || held->argument_bytes > SCREENASKS_ARGUMENT_MAX) return false;
    desk->command = (press_form_command){.args_bytes = held->argument_bytes, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE};
    memcpy(desk->command.shown, held->shown, sizeof desk->command.shown);
    memcpy(desk->command.args, held->arguments, held->argument_bytes);
    return seat_fill(desk, seat, press, PRESS_KIND_ASKED);
}

static void seat_say_early(clubd_press_seat *seat, const char *words) {
    seat->outcome = "early";
    seat->closed = words;
}

static void seat_take_yes(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    press_ask_yes_out found;
    screenasks_answer answer = press_ask_desk_yes(&desk->asks, press, &found);
    if (answer == SCREENASKS_GONE) seat->closed = SEAT_NO_QUESTION;
    else if (answer == SCREENASKS_EARLY) seat_say_early(seat, SEAT_EARLY);
    else if (!seat_fill_post(desk, seat, press, &found.held) || !seat_push(desk, seat)) seat_mark_unknown(seat);
}

static void seat_take_form_yes(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    press_form_out out = {.ready = &seat->ready, .command = &desk->command};
    press_form_step step = press_form_yes(&desk->form, press, &out);
    if (step == PRESS_FORM_SAID) seat->closed = out.words;
    if (step == PRESS_FORM_EARLY) seat_say_early(seat, SEAT_FORM_EARLY);
    if (step == PRESS_FORM_SENDS && (!seat_fill(desk, seat, press, PRESS_KIND_ASKED) || !seat_push(desk, seat))) seat_mark_unknown(seat);
}

static void seat_begin_yes(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    const press_book *book = clubd_press_desk_book(desk);
    const front_press_name *asked = press_form_holds(&desk->form, press);
    uint16_t family = asked == NULL ? FRONT_PRESS_POSTING : asked->family;
    if (!seat_is_on(desk, family) || press->person.number == 0 || book == NULL) seat->closed = SEAT_NO_QUESTION;
    else if (press_person_waits(book, press->person.number)) seat->closed = SEAT_STILL;
    else if (!press_has_room(book)) seat->closed = press_full_message();
    else if (asked != NULL) seat_take_form_yes(desk, seat, press);
    else seat_take_yes(desk, seat, press);
}

static screenasks_answer seat_take_no(clubd_press_desk *desk, const pageserve_press *press) {
    const front_press_name *asked = press_form_holds(&desk->form, press);
    if (asked != NULL) return seat_is_on(desk, asked->family) ? press_form_no(&desk->form, press) : SCREENASKS_GONE;
    return seat_family_on(desk, CLUBD_PRESS_POSTING) ? press_ask_desk_no(&desk->asks, press) : SCREENASKS_GONE;
}

static void seat_begin_no(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    if (seat_take_no(desk, press) != SCREENASKS_DONE) {
        seat->closed = SEAT_NO_QUESTION;
        return;
    }
    memcpy(seat->ready.bytes, SEAT_CLOSED, sizeof SEAT_CLOSED - 1u);
    seat->ready.len = sizeof SEAT_CLOSED - 1u;
}

static void seat_begin_ask(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    press_ask_tap_ask ask = {.ports = desk->ports, .press = press, .ready = &seat->ready};
    if (press_ask_desk_tap(&desk->asks, &ask) != PRESS_ASK_TAP_OPENED) seat->closed = ask.words;
}

static void seat_begin_form(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    const front_press_name *name = press_form_named(press->tap);
    press_form_out out = {.ready = &seat->ready, .command = &desk->command};
    seat->closed = SEAT_NO_BUTTON;
    if (name == NULL || (name->opened != FRONT_PRESS_AT_ONCE && name->opened != FRONT_PRESS_ASKED)) return;
    if (name->opened == FRONT_PRESS_ASKED && !seat_is_on(desk, name->family)) return;
    press_form_step step = press_form_tap(&desk->form, name, press, &out);
    if (step == PRESS_FORM_SAID) seat->closed = out.words;
    if (step == PRESS_FORM_ANSWERED) seat->closed = NULL;
    if (step == PRESS_FORM_SENDS && seat_fill(desk, seat, press, PRESS_KIND_AT_ONCE)) seat->closed = seat_send(desk, seat);
}

static void seat_dispatch(clubd_press_desk *desk, clubd_press_seat *seat, const pageserve_press *press) {
    if (press->form == PRESSBODY_YES) {
        seat_begin_yes(desk, seat, press);
    } else if (press->form == PRESSBODY_NO) {
        seat_begin_no(desk, seat, press);
    } else if (seat_is_posting_approve(press) && seat_family_on(desk, CLUBD_PRESS_POSTING)) {
        seat_begin_ask(desk, seat, press);
    } else if (press->form == PRESSBODY_TAP || press->form == PRESSBODY_FILLED) {
        seat_begin_form(desk, seat, press);
    } else {
        seat->closed = SEAT_NO_QUESTION;
    }
}

bool clubd_press_desk_begin(void *context, const pageserve_press *press) {
    clubd_press_desk *desk = context;
    clubd_press_seat *seat;
    if (press->handle.place >= PAGESERVE_PRESS_PLACES || press->person.standing != PAGESERVE_KNOWN) return false;
    seat = &desk->seats[press->handle.place];
    seat_clear(seat);
    seat->handle = press->handle;
    seat->taken = true;
    if (seat_is_of_another(desk, press)) seat->closed = SEAT_OTHER;
    else seat_dispatch(desk, seat, press);
    return true;
}

static void seat_put_answer(core_buf_t *text, const char *outcome, core_str_t words) {
    json_writer_t writer;
    json_w_start(&writer, text);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("outcome"));
    json_w_string(&writer, core_str_from_cstr(outcome));
    json_w_key(&writer, core_str_from_cstr("words"));
    json_w_string(&writer, words);
    json_w_end_object(&writer);
}

static bool seat_says_why(const clubd_press_seat *seat) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const front_press_name *name = &front_press_names[index];
        if (name->family == seat->asked.family && name->action == seat->asked.action) return name->says_why;
    }
    return false;
}

static core_str_t seat_words(const clubd_press_desk *desk, const clubd_press_seat *seat, press_status status) {
    const press_row *row = NULL;
    core_str_t words = core_str_from_cstr(seat_says[status].words);
    if (status != PRESS_STATUS_REFUSED || !seat_says_why(seat)) return words;
    if (press_was(clubd_press_desk_book(desk), seat->asked.number, seat->asked.person, &row) != status || row == NULL || row->told_bytes == 0) return words;
    return (core_str_t){.ptr = row->told, .len = row->told_bytes};
}

static pageserve_step seat_finish_step(const clubd_press_desk *desk, const clubd_press_seat *seat, pageserve_press_answer *answer) {
    press_status status;
    if (seat->ready.len > 0) {
        core_buf_put_str(answer->text, (core_str_t){.ptr = seat->ready.bytes, .len = seat->ready.len});
        return PAGESERVE_DONE;
    }
    if (seat->closed != NULL) {
        seat_put_answer(answer->text, seat->outcome != NULL ? seat->outcome : "not_done", core_str_from_cstr(seat->closed));
        return PAGESERVE_DONE;
    }
    status = seat_status(seat, clubd_press_desk_book(desk));
    if (status == PRESS_STATUS_UNKNOWN || status == PRESS_STATUS_OPEN) return PAGESERVE_WAITS;
    seat_put_answer(answer->text, seat_says[status].outcome, seat_words(desk, seat, status));
    return PAGESERVE_DONE;
}

pageserve_step clubd_press_desk_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    clubd_press_desk *desk = context;
    clubd_press_seat *seat;
    pageserve_step step;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&desk->seats[handle->place], handle)) return PAGESERVE_FAILED;
    seat = &desk->seats[handle->place];
    answer->handle = seat->handle;
    step = seat_finish_step(desk, seat, answer);
    if (step == PAGESERVE_DONE) seat_clear(seat);
    return step;
}

static bool seat_waits(const clubd_press_seat *seat) {
    return seat->taken && seat->ready.len == 0 && seat->closed == NULL;
}

bool clubd_press_desk_under_way(const clubd_press_desk *desk) {
    const press_book *book = clubd_press_desk_book(desk);
    for (uint32_t place = 0; place < PAGESERVE_PRESS_PLACES; place++) {
        if (seat_waits(&desk->seats[place])) return true;
    }
    return book != NULL && book->open_count > 0;
}

void clubd_press_desk_drop(void *context, const pageserve_press_handle *handle) {
    clubd_press_desk *desk = context;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&desk->seats[handle->place], handle)) return;
    seat_clear(&desk->seats[handle->place]);
}
