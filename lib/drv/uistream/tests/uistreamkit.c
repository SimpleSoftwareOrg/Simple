#include <string.h>

#include "lib/drv/uistream/tests/uistreamkit.h"
#include "lib/sim/testfit/testfit.h"

enum { LETTERS = 26 };

uistreamkit_run uistreamkit;

uint32_t uistreamkit_unit_len(uint64_t number) {
    return uistreamkit.unit_len + number % UISTREAMKIT_VARY;
}

static unsigned char letter_of(uint64_t number) {
    static const unsigned char letters[] = "abcdefghijklmnopqrstuvwxyz";
    return letters[number % LETTERS];
}

static void next_unit(uistreamkit_run *run, uistream_ask *ask) {
    uint64_t number = run->made[ask->slot] + 1u;
    uint32_t len = uistreamkit_unit_len(number);
    if (run->gen == 0u || (!run->endless && run->given[ask->slot] == run->gen)) return;
    if (len > ask->room) {
        ask->said = UISTREAM_ROOM;
        return;
    }
    memset(ask->unit, letter_of(number), len - 1u);
    ask->unit[len - 1u] = UISTREAM_NEWLINE;
    ask->unit_len = len;
    ask->said = UISTREAM_UNIT;
    run->given[ask->slot] = run->gen;
    run->made[ask->slot] = number;
}

static void drawn(uistreamkit_run *run) {
    run->gen++;
    if (run->draws < UISTREAMKIT_DRAWS) run->draw_ms[run->draws] = hostsim_now(&uikit_sim);
    run->draws++;
}

static void ask_screens(void *context, uistream_ask *ask) {
    uistreamkit_run *run = context;
    if (ask->verb == UISTREAM_REFRESH) drawn(run);
    if (ask->verb == UISTREAM_NEXT) next_unit(run, ask);
    if (ask->verb == UISTREAM_RESET) {
        run->given[ask->slot] = 0;
        run->made[ask->slot] = 0;
    }
}

static const uistream_screens_ops screens_ops = {.ask = ask_screens};

static void line_came(uistreamkit_run *run, const uistream_note *note) {
    uistreamkit_line *line = &run->lines[run->line_count];
    if (run->line_count == UISTREAMKIT_LINES || note->len >= UISTREAMKIT_TEXT) {
        run->wrong = true;
        return;
    }
    line->conn = note->conn;
    line->number = note->number;
    line->held = drv_inlet_holding(uistream_inlet(&uikit_driver));
    memcpy(line->text, note->line, note->len);
    run->line_count++;
}

static bool unit_is(const uistream_note *note, uint64_t number) {
    unsigned char letter = letter_of(number);
    if (note->number != number || note->len != uistreamkit_unit_len(number)) return false;
    if (note->conn != uistream_slot_of(&uikit_driver, 0)->conn) return false;
    for (uint32_t index = 0; index + 1u < note->len; index++) {
        if (note->line[index] != letter) return false;
    }
    return note->line[note->len - 1u] == UISTREAM_NEWLINE;
}

static void unit_went(uistreamkit_run *run, const uistream_note *note) {
    run->units_noted++;
    run->bytes_noted += note->len;
    if (!unit_is(note, run->units_noted) || run->bytes_noted > uistreamkit_delivered(1)) run->wrong = true;
}

static void note_taken(void *context, const uistream_note *note) {
    if (note->way == UISTREAM_RECEIVED) line_came(context, note);
    if (note->way == UISTREAM_SENT) unit_went(context, note);
}

static bool figures_moved(void *context) {
    uistreamkit_run *run = context;
    bool said = run->moving || run->moved_once;
    run->moved_asks++;
    run->moved_once = false;
    return said;
}

bool uistreamkit_start(uint32_t unit_len) {
    stream_setup setup = {.screens = {.context = &uistreamkit, .ops = &screens_ops}};
    memset(&uistreamkit, 0, sizeof uistreamkit);
    uistreamkit.unit_len = unit_len;
    return uikit_init(&setup) && uikit_start() == HOSTSIM_RUNNING;
}

void uistreamkit_watch(bool noted, bool moved) {
    uikit_driver.config.watch = (uistream_watch){.context = &uistreamkit, .noted = noted ? note_taken : NULL,
                                                 .moved = moved ? figures_moved : NULL};
}

uint32_t uistreamkit_client(uint64_t offset, const char *text) {
    uint32_t len = text == NULL ? 0u : testfit_u32(strlen(text));
    return hostsim_unix_client_at(&uikit_unix, hostsim_now(&uikit_sim) + offset, text, len);
}

bool uistreamkit_more(uint32_t client, uint64_t offset, const char *text) {
    hostsim_unix_span span = {.ptr = text, .len = testfit_u32(strlen(text))};
    return hostsim_unix_client_more(&uikit_unix, client, hostsim_now(&uikit_sim) + offset, span);
}

bool uistreamkit_go(uint64_t millis) {
    return hostsim_run_for(&uikit_sim, millis) == HOSTSIM_RUNNING;
}

uint64_t uistreamkit_delivered(uint32_t client) {
    const hostsim_unix_client *cli = hostsim_unix_client_of(&uikit_unix, client);
    return cli == NULL ? 0u : cli->drained + cli->answer_len;
}
