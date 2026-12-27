#include "apps/club/clubd/press/clubd_press.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/base/core/parse.h"
#include "lib/mod/press/press.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_press.h"

enum { SEAT_ARGS_BYTES = 64, SEAT_BYTE_BITS = 8, SEAT_VERSION_BYTES = 4 };

typedef struct press_seat {
    pageserve_press_handle handle;
    const char *closed;
    press_asked asked;
    uint32_t args_bytes;
    bool taken;
    uint8_t reserved[3];
    char args[SEAT_ARGS_BYTES];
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
_Static_assert(offsetof(press_seat, args) >= sizeof(press_asked), "a seat keeps the event and its arguments");

static const char SEAT_NO_QUESTION[] = "This question is no longer open. Look at the page again.";
static const char SEAT_NO_BUTTON[] = "This button does not work here. Load the page again.";
static const char SEAT_OLD_PAGE[] = "This page is old. Load it again.";
static const char SEAT_STILL[] = "Your last press is still at work. Wait a moment and look at the page.";
static const char SEAT_OTHER[] = "Somebody else is signed in on this phone now. Load the page again.";
static const char SEAT_BOOK[] = "press.book";

static const press_say seat_says[] = {
    [PRESS_STATUS_DONE] = {"done", "Done."},
    [PRESS_STATUS_REFUSED] = {"refused", "Not done. It may have changed meanwhile: load the page again."},
    [PRESS_STATUS_NOT_KNOWN] = {"unknown", "Not known whether it was done. Load the page again."},
    [PRESS_STATUS_WAITS] = {"waits", "On its way."},
};

static press_desk seat_desk;

void clubd_press_told(evhost *host, const clubd_press_rules *rules) {
    memset(&seat_desk, 0, sizeof seat_desk);
    seat_desk.host = host;
    seat_desk.rules = rules;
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

static const press_rule *seat_rule(core_str_t tap) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const press_rule *rule = &front_press_initial.settings.rows[index];
        if (core_str_eq(tap, core_str_from_cstr(front_press_names[index].deed))) return rule->at_once == 1 ? rule : NULL;
    }
    return NULL;
}

static bool seat_whole_number(core_str_t text, uint32_t *number) {
    uint64_t found = 0;
    if (!core_parse_u64(text, &found) || found == 0 || found > UINT32_MAX) return false;
    *number = found & UINT32_MAX;
    return true;
}

static bool seat_is_on(void) {
    return seat_desk.rules != NULL && seat_desk.rules->is_on(CLUBD_PRESS_KNOWHOW);
}

static bool seat_put_reading(press_seat *seat, const pageserve_press *press) {
    uint32_t article = 0;
    uint32_t version = 0;
    core_buf_t args;
    if (!seat_whole_number(press->thing, &article) || !seat_whole_number(press->seen, &version)) return false;
    if (!core_buf_init(&args, seat->args, sizeof seat->args)) return false;
    core_buf_put_str(&args, core_str_from_cstr("{\"article\":"));
    core_buf_put_u64(&args, article);
    core_buf_put_str(&args, core_str_from_cstr(",\"version\":"));
    core_buf_put_u64(&args, version);
    core_buf_put_str(&args, core_str_from_cstr("}"));
    for (uint32_t place = 0; place < SEAT_VERSION_BYTES; place++) seat->asked.shown[place] = version >> (place * SEAT_BYTE_BITS) & UINT8_MAX;
    seat->args_bytes = core_buf_len(&args) & UINT32_MAX;
    return !core_buf_overflow(&args);
}

static uint64_t seat_conn(const pageserve_press *press) {
    return (uint64_t)PRESS_CONN_MARK << PRESS_CONN_MARK_BIT | press->starts << PRESS_CONN_STARTS_BIT | press->handle.ticket;
}

static const char *seat_fill(press_seat *seat, const pageserve_press *press) {
    const press_rule *rule = seat_rule(press->tap);
    uint64_t conn = seat_conn(press);
    if (press->form != PRESSBODY_TAP) return SEAT_NO_QUESTION;
    if (rule == NULL || rule->family != FRONT_PRESS_KNOWHOW) return SEAT_NO_BUTTON;
    if (!seat_put_reading(seat, press)) return SEAT_OLD_PAGE;
    if (press->handle.ticket > UINT32_MAX || !press_conn_valid(conn, press->starts)) return SEAT_NO_BUTTON;
    memcpy(seat->asked.number, press->number, sizeof seat->asked.number);
    seat->asked.conn = conn;
    seat->asked.starts = press->starts;
    seat->asked.person = press->person.number;
    seat->asked.args_bytes = seat->args_bytes;
    seat->asked.family = rule->family;
    seat->asked.action = rule->action;
    seat->asked.kind = PRESS_KIND_AT_ONCE;
    return NULL;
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

static const char *seat_send(const press_seat *seat) {
    unsigned char event[sizeof(press_asked) + SEAT_ARGS_BYTES];
    const press_book *book = clubd_press_book();
    evhost_input input = {.system = CLUB_FRONT, .kind = MCP_PRESS_ASKED, .payload = event};
    if (book == NULL) return SEAT_NO_BUTTON;
    if (seat_status(seat, book) != PRESS_STATUS_UNKNOWN) return NULL;
    if (!seat_is_on()) return SEAT_NO_BUTTON;
    if (press_person_waits(book, seat->asked.person)) return SEAT_STILL;
    if (!press_has_room(book)) return press_full_message();
    memcpy(event, &seat->asked, sizeof seat->asked);
    memcpy(event + sizeof seat->asked, seat->args, seat->args_bytes);
    input.len = (sizeof seat->asked + seat->args_bytes) & UINT32_MAX;
    return evhost_push(seat_desk.host, &input) == EVHOST_OK ? NULL : SEAT_NO_BUTTON;
}

bool clubd_press_begin(void *context, const pageserve_press *press) {
    press_seat *seat;
    (void)context;
    if (press->handle.place >= PAGESERVE_PRESS_PLACES || press->person.standing != PAGESERVE_KNOWN) return false;
    seat = &seat_desk.seats[press->handle.place];
    memset(seat, 0, sizeof *seat);
    seat->handle = press->handle;
    seat->taken = true;
    seat->closed = seat_is_of_another(press) ? SEAT_OTHER : seat_fill(seat, press);
    if (seat->closed == NULL) seat->closed = seat_send(seat);
    return true;
}

static void seat_put_answer(core_buf_t *text, const press_say *say) {
    core_buf_put_str(text, core_str_from_cstr("{\"outcome\":\""));
    core_buf_put_str(text, core_str_from_cstr(say->outcome));
    core_buf_put_str(text, core_str_from_cstr("\",\"words\":\""));
    core_buf_put_str(text, core_str_from_cstr(say->words));
    core_buf_put_str(text, core_str_from_cstr("\"}"));
}

pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    const press_seat *seat;
    press_say say = {.outcome = "not_done"};
    press_status status;
    (void)context;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&seat_desk.seats[handle->place], handle)) return PAGESERVE_FAILED;
    seat = &seat_desk.seats[handle->place];
    answer->handle = seat->handle;
    say.words = seat->closed;
    if (say.words == NULL) {
        status = seat_status(seat, clubd_press_book());
        if (status == PRESS_STATUS_UNKNOWN || status == PRESS_STATUS_OPEN) return PAGESERVE_WAITS;
        say = seat_says[status];
    }
    seat_put_answer(answer->text, &say);
    return PAGESERVE_DONE;
}

void clubd_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)context;
    if (handle->place >= PAGESERVE_PRESS_PLACES || !seat_same(&seat_desk.seats[handle->place], handle)) return;
    memset(&seat_desk.seats[handle->place], 0, sizeof seat_desk.seats[handle->place]);
}
