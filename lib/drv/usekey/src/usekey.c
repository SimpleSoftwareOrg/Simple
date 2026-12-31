#include <string.h>

#include "lib/drv/usekey/src/usekey_internal.h"

void usekey_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) cursor[index] = 0;
}

void usekey_tell_why(usekey *key, usekey_why why) {
    static const char *const words[USEKEY_WHYS] = {
        [USEKEY_NOT_PRIVATE] = "usekey: other users may open the socket of the gate, so no key is told\n",
        [USEKEY_NO_RANDOM] = "usekey: no random bytes, so there is no key\n",
        [USEKEY_NO_TIME] = "usekey: the time of day is not known, so there is no key\n",
        [USEKEY_BAD_ANSWER] = "usekey: the gate gave an answer of another form\n",
    };
    bool is_new = key->why != why;
    key->why = why;
    if (is_new && words[why] != NULL && key->settings.say != NULL && key->settings.say->say != NULL) {
        key->settings.say->say(key->settings.say_context, core_str_from_cstr(words[why]));
    }
}

bool usekey_init(usekey *key, const usekey_settings *settings) {
    qmp_io_config line = {.sys = settings->sys, .sys_ctx = settings->sys_context, .rx_buf = key->heard, .rx_cap = sizeof key->heard};
    size_t length = settings->place == NULL ? 0 : strlen(settings->place);
    usekey_wipe(key, sizeof *key);
    if (settings->application == 0 || length == 0 || length > QMP_SOCKET_PATH_MAX || settings->random.ops == NULL) return false;
    key->settings = *settings;
    if (settings->sys == NULL) line.sys = &qmp_sys_libc;
    if (settings->guard == NULL) key->settings.guard = &usekey_guard_real;
    key->wait_ms = USEKEY_FIRST_WAIT_MS;
    key->is_on = qmp_io_init(&key->line, &line);
    return key->is_on;
}

static usekey_why why_now(const usekey *key) {
    bool is_over = key->why == USEKEY_FINE || key->why == USEKEY_NO_RANDOM || key->why == USEKEY_NO_TIME;
    if (!key->has_day) return key->why;
    if (key->slots[key->day % USEKEY_SLOTS].state == USEKEY_TOLD) return USEKEY_FINE;
    return is_over ? USEKEY_NO_GATE : key->why;
}

void usekey_turn(usekey *key, usekey_time now) {
    if (!key->is_on) return;
    key->now_ms = now.steady_ms;
    usekey_set_day(key, now.utc_s);
    if (key->has_day) usekey_talk(key);
    usekey_tell_why(key, why_now(key));
}

uint8_t usekey_ticket(const usekey *key, const usekey_person *person, char text[USEMARK_TICKET_SIGNS]) {
    const usekey_slot *slot = &key->slots[key->day % USEKEY_SLOTS];
    usemark_wish wish = {.person = person->person, .application = key->settings.application, .day = key->day, .build = key->settings.build};
    wish.person_class = person->person_class;
    wish.role = person->role;
    wish.sort = person->sort;
    wish.word = person->word;
    memset(text, 0, USEMARK_TICKET_SIGNS);
    if (!key->has_day || slot->state != USEKEY_TOLD) return USEMARK_OFF;
    if (person->word == USEMARK_ASK) return USEMARK_ASK;
    if (usemark_ticket(slot->key, &wish, text) == USEMARK_OK) return USEMARK_ON;
    memset(text, 0, USEMARK_TICKET_SIGNS);
    return USEMARK_OFF;
}

usekey_why usekey_why_of(const usekey *key) {
    return key->why;
}

void usekey_close(usekey *key) {
    if (key->is_on) usekey_cut(key, USEKEY_NO_GATE);
    usekey_wipe(key, sizeof *key);
}
