#include "apps/club/clubd/press/clubd_press.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/press_ask/press_ask.h"
#include "apps/club/clubd/press_form/press_form.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/press/press.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_press.h"

enum { SEAT_ARGS_BYTES = PRESS_FORM_ARGS_MAX };

typedef struct press_seat {
    pageserve_press_handle handle;
    const char *outcome;
    const char *closed;
    press_asked asked;
    uint32_t args_bytes;
    bool taken;
    uint8_t reserved[3];
    char args[SEAT_ARGS_BYTES];
    press_ask_ready ready;
} press_seat;

typedef struct press_desk {
    evhost *host;
    const clubd_press_rules *rules;
    press_seat seats[PAGESERVE_PRESS_PLACES];
} press_desk;

typedef struct press_say {
    const char *outcome;
    const char *words;
} press_say;

_Static_assert((int)CLUBD_PRESS_KNOWHOW + 1 == (int)FRONT_PRESS_KNOWHOW, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_POSTING + 1 == (int)FRONT_PRESS_POSTING, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_NOTIFICATIONS + 1 == (int)FRONT_PRESS_NOTIFICATIONS, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_MONEY + 1 == (int)FRONT_PRESS_MONEY, "the switch and the table name the same families");
_Static_assert((int)CLUBD_PRESS_SCREENS + 1 == (int)FRONT_PRESS_SCREENS, "the switch and the table name the same families");
_Static_assert(SEAT_ARGS_BYTES >= PRESS_ASK_ARGS_MAX, "a seat has room for the arguments of a post");
_Static_assert(offsetof(press_seat, args) >= sizeof(press_asked), "a seat keeps the event and its arguments");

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

static press_desk seat_desk;
static press_form_command seat_command;

void clubd_press_told(evhost *host, const clubd_press_rules *rules) {
    memset(&seat_desk, 0, sizeof seat_desk);
    seat_desk.host = host;
    seat_desk.rules = rules;
    press_ask_reset();
}

void clubd_press_ports(const ports_clock_t *mono, const ports_random_t *random) {
    press_ask_ports(mono, random);
    press_form_random(random);
}

static void seat_clear(press_seat *seat) {
    if (seat->ready.len > 0 && seat->ready.len <= sizeof seat->ready.bytes) memset(seat->ready.bytes, 0, seat->ready.len);
    memset(seat, 0, offsetof(press_seat, ready));
    seat->ready.len = 0;
}

const press_book *clubd_press_book(void) {
    uint32_t bytes = 0;
    uint16_t selector = seat_desk.host == NULL ? EVHOST_NONE : evhost_selector(seat_desk.host, CLUB_FRONT, SEAT_BOOK);
    const void *state = selector == EVHOST_NONE ? NULL : evhost_state(seat_desk.host, CLUB_FRONT, selector, &bytes);
    return bytes == sizeof(press_book) ? state : NULL;
}

static bool seat_same(const press_seat *seat, const pageserve_press_handle *handle) {
    return seat->taken && seat->handle.ticket == handle->ticket && seat->handle.person == handle->person && seat->handle.place == handle->place;
}

static bool seat_family_on(clubd_press_family family) {
    return seat_desk.rules != NULL && seat_desk.rules->is_on(family);
}

static bool seat_is_on(uint16_t family) {
    switch (family) {
    case FRONT_PRESS_KNOWHOW: return seat_family_on(CLUBD_PRESS_KNOWHOW);
    case FRONT_PRESS_POSTING: return seat_family_on(CLUBD_PRESS_POSTING);
    case FRONT_PRESS_NOTIFICATIONS: return seat_family_on(CLUBD_PRESS_NOTIFICATIONS);
    case FRONT_PRESS_MONEY: return seat_family_on(CLUBD_PRESS_MONEY);
    case FRONT_PRESS_SCREENS: return seat_family_on(CLUBD_PRESS_SCREENS);
    default: return false;
    }
}

static bool seat_is_posting_approve(const pageserve_press *press) {
    return press->form == PRESSBODY_TAP && core_str_eq(press->tap, core_str_from_cstr(SEAT_POSTING_APPROVE));
}

static uint64_t seat_conn(const pageserve_press *press) {
    return (uint64_t)PRESS_CONN_MARK << PRESS_CONN_MARK_BIT | press->starts << PRESS_CONN_STARTS_BIT | press->handle.ticket;
}

static bool seat_fill(press_seat *seat, const pageserve_press *press, uint8_t kind) {
    uint64_t conn = seat_conn(press);
    const press_form_command *command = &seat_command;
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

static press_status seat_status(const press_seat *seat, const press_book *book) {
    const press_wanted wanted = {.number = seat->asked.number, .shown = seat->asked.shown,
                                 .args = (const unsigned char *)seat->args, .args_bytes = seat->args_bytes,
                                 .person = seat->asked.person, .family = seat->asked.family, .action = seat->asked.action};
    return press_lookup(book, &wanted);
}

static bool seat_is_of_another(const pageserve_press *press) {
    if (press->has_who == 0) return false;
    return seat_desk.rules == NULL || !seat_desk.rules->is_marked_for(press);
}

static bool seat_push(const press_seat *seat) {
    static unsigned char event[sizeof(press_asked) + SEAT_ARGS_BYTES];
    evhost_input input = {.system = CLUB_FRONT, .kind = MCP_PRESS_ASKED, .payload = event};
    memcpy(event, &seat->asked, sizeof seat->asked);
    memcpy(event + sizeof seat->asked, seat->args, seat->args_bytes);
    input.len = (sizeof seat->asked + seat->args_bytes) & UINT32_MAX;
    return evhost_push(seat_desk.host, &input) == EVHOST_OK;
}

static const char *seat_send(const press_seat *seat) {
    const press_book *book = clubd_press_book();
    if (book == NULL) return SEAT_NO_BUTTON;
    if (seat_status(seat, book) != PRESS_STATUS_UNKNOWN) return NULL;
    if (!seat_is_on(seat->asked.family)) return SEAT_NO_BUTTON;
    if (press_person_waits(book, seat->asked.person)) return SEAT_STILL;
    if (!press_has_room(book)) return press_full_message();
    return seat_push(seat) ? NULL : SEAT_NO_BUTTON;
}

static void seat_mark_unknown(press_seat *seat) {
    seat->outcome = "unknown";
    seat->closed = SEAT_UNKNOWN;
}

static bool seat_fill_post(press_seat *seat, const pageserve_press *press, const screenasks_question *held) {
    uint32_t expected = press_ask_action_of(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE);
    if (held->action != expected || held->argument_bytes == 0 || held->argument_bytes > SCREENASKS_ARGUMENT_MAX) return false;
    seat_command = (press_form_command){.args_bytes = held->argument_bytes, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE};
    memcpy(seat_command.shown, held->shown, sizeof seat_command.shown);
    memcpy(seat_command.args, held->arguments, held->argument_bytes);
    return seat_fill(seat, press, PRESS_KIND_ASKED);
}

static void seat_say_early(press_seat *seat, const char *words) {
    seat->outcome = "early";
    seat->closed = words;
}

static void seat_take_yes(press_seat *seat, const pageserve_press *press) {
    press_ask_yes_out found;
    screenasks_answer answer = press_ask_yes(press, &found);
    if (answer == SCREENASKS_GONE) seat->closed = SEAT_NO_QUESTION;
    else if (answer == SCREENASKS_EARLY) seat_say_early(seat, SEAT_EARLY);
    else if (!seat_fill_post(seat, press, &found.held) || !seat_push(seat)) seat_mark_unknown(seat);
}

static void seat_take_form_yes(press_seat *seat, const pageserve_press *press) {
    press_form_out out = {.ready = &seat->ready, .command = &seat_command};
    press_form_step step = press_form_yes(press, &out);
    if (step == PRESS_FORM_SAID) seat->closed = out.words;
    if (step == PRESS_FORM_EARLY) seat_say_early(seat, SEAT_FORM_EARLY);
    if (step == PRESS_FORM_SENDS && (!seat_fill(seat, press, PRESS_KIND_ASKED) || !seat_push(seat))) seat_mark_unknown(seat);
}

static void seat_begin_yes(press_seat *seat, const pageserve_press *press) {
    const press_book *book = clubd_press_book();
    const front_press_name *asked = press_form_holds(press);
    uint16_t family = asked == NULL ? FRONT_PRESS_POSTING : asked->family;
    if (!seat_is_on(family) || press->person.number == 0 || book == NULL) seat->closed = SEAT_NO_QUESTION;
    else if (press_person_waits(book, press->person.number)) seat->closed = SEAT_STILL;
    else if (!press_has_room(book)) seat->closed = press_full_message();
    else if (asked != NULL) seat_take_form_yes(seat, press);
    else seat_take_yes(seat, press);
}

static screenasks_answer seat_take_no(const pageserve_press *press) {
    const front_press_name *asked = press_form_holds(press);
    if (asked != NULL) return seat_is_on(asked->family) ? press_form_no(press) : SCREENASKS_GONE;
    return seat_family_on(CLUBD_PRESS_POSTING) ? press_ask_no(press) : SCREENASKS_GONE;
}

static void seat_begin_no(press_seat *seat, const pageserve_press *press) {
    if (seat_take_no(press) != SCREENASKS_DONE) {
        seat->closed = SEAT_NO_QUESTION;
        return;
    }
    memcpy(seat->ready.bytes, SEAT_CLOSED, sizeof SEAT_CLOSED - 1u);
    seat->ready.len = sizeof SEAT_CLOSED - 1u;
}

static void seat_begin_ask(press_seat *seat, const pageserve_press *press) {
    press_ask_tap_ask ask = {.host = seat_desk.host, .press = press, .ready = &seat->ready};
    if (press_ask_tap(&ask) != PRESS_ASK_TAP_OPENED) seat->closed = ask.words;
}

static void seat_begin_form(press_seat *seat, const pageserve_press *press) {
    const front_press_name *name = press_form_named(press->tap);
    press_form_out out = {.ready = &seat->ready, .command = &seat_command};
    seat->closed = SEAT_NO_BUTTON;
    if (name == NULL || (name->opened != FRONT_PRESS_AT_ONCE && name->opened != FRONT_PRESS_ASKED)) return;
    if (name->opened == FRONT_PRESS_ASKED && !seat_is_on(name->family)) return;
    press_form_step step = press_form_tap(name, press, &out);
    if (step == PRESS_FORM_SAID) seat->closed = out.words;
    if (step == PRESS_FORM_ANSWERED) seat->closed = NULL;
    if (step == PRESS_FORM_SENDS && seat_fill(seat, press, PRESS_KIND_AT_ONCE)) seat->closed = seat_send(seat);
}

static void seat_dispatch(press_seat *seat, const pageserve_press *press) {
    if (press->form == PRESSBODY_YES) {
        seat_begin_yes(seat, press);
    } else if (press->form == PRESSBODY_NO) {
        seat_begin_no(seat, press);
    } else if (seat_is_posting_approve(press) && seat_family_on(CLUBD_PRESS_POSTING)) {
        seat_begin_ask(seat, press);
    } else if (press->form == PRESSBODY_TAP || press->form == PRESSBODY_FILLED) {
        seat_begin_form(seat, press);
    } else {
        seat->closed = SEAT_NO_QUESTION;
    }
}

bool clubd_press_begin(void *context, const pageserve_press *press) {
    press_seat *seat;
    (void)context;
    if (press->handle.place >= PAGESERVE_PRESS_PLACES || press->person.standing != PAGESERVE_KNOWN) return false;
    seat = &seat_desk.seats[press->handle.place];
    seat_clear(seat);
    seat->handle = press->handle;
    seat->taken = true;
    if (seat_is_of_another(press)) seat->closed = SEAT_OTHER;
    else seat_dispatch(seat, press);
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

static bool seat_says_why(const press_seat *seat) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const front_press_name *name = &front_press_names[index];
        if (name->family == seat->asked.family && name->action == seat->asked.action) return name->says_why;
    }
    return false;
}

static core_str_t seat_words(const press_seat *seat, press_status status) {
    const press_row *row = NULL;
    core_str_t words = core_str_from_cstr(seat_says[status].words);
    if (status != PRESS_STATUS_REFUSED || !seat_says_why(seat)) return words;
    if (press_was(clubd_press_book(), seat->asked.number, seat->asked.person, &row) != status || row == NULL || row->told_bytes == 0) return words;
    return (core_str_t){.ptr = row->told, .len = row->told_bytes};
}

static pageserve_step seat_finish_step(const press_seat *seat, pageserve_press_answer *answer) {
    press_status status;
    if (seat->ready.len > 0) {
        core_buf_put_str(answer->text, (core_str_t){.ptr = seat->ready.bytes, .len = seat->ready.len});
        return PAGESERVE_DONE;
    }
    if (seat->closed != NULL) {
        seat_put_answer(answer->text, seat->outcome != NULL ? seat->outcome : "not_done", core_str_from_cstr(seat->closed));
        return PAGESERVE_DONE;
    }
    status = seat_status(seat, clubd_press_book());
    if (status == PRESS_STATUS_UNKNOWN || status == PRESS_STATUS_OPEN) return PAGESERVE_WAITS;
    seat_put_answer(answer->text, seat_says[status].outcome, seat_words(seat, status));
    return PAGESERVE_DONE;
}

pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    const press_seat *seat;
    (void)context;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&seat_desk.seats[handle->place], handle)) return PAGESERVE_FAILED;
    seat = &seat_desk.seats[handle->place];
    answer->handle = seat->handle;
    return seat_finish_step(seat, answer);
}

void clubd_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)context;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&seat_desk.seats[handle->place], handle)) return;
    seat_clear(&seat_desk.seats[handle->place]);
}
