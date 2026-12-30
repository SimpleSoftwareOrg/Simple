#include "lib/base/core/buf.h"
#include "lib/drv/usekey/src/usekey_internal.h"

enum { ANSWER_BYTES = 40, ANSWERS_A_TURN = 4, DIGIT_BITS = 4, LOW_DIGIT = 15 };

static const uint32_t WAIT_FACTOR = 2u;

void usekey_cut(usekey *key, usekey_why why) {
    qmp_io_drop(&key->line);
    usekey_wipe(key->text, sizeof key->text);
    key->written = 0;
    key->sent = 0;
    for (uint32_t place = 0; place < USEKEY_SLOTS; place++) {
        if (key->slots[place].state != USEKEY_EMPTY) key->slots[place].state = USEKEY_MADE;
    }
    usekey_tell_why(key, why);
}

static void hang_up(usekey *key, usekey_why why) {
    usekey_cut(key, why);
    key->try_at_ms = key->now_ms + key->wait_ms;
    key->wait_ms = key->wait_ms < USEKEY_LAST_WAIT_MS / WAIT_FACTOR ? WAIT_FACTOR * key->wait_ms : USEKEY_LAST_WAIT_MS;
}

static bool is_connected(usekey *key) {
    const usekey_guard *guard = key->settings.guard;
    usekey_place place = USEKEY_PLACE_MISSING;
    if (qmp_io_is_open(&key->line)) return true;
    if (key->now_ms < key->try_at_ms) return false;
    place = guard->look(guard->context, key->settings.place);
    if (place == USEKEY_PLACE_GOOD && qmp_io_connect(&key->line, core_str_from_cstr(key->settings.place)) == QMP_IO_OK) {
        if (guard->is_ours(guard->context, qmp_io_fd(&key->line))) return true;
        place = USEKEY_PLACE_OPEN;
    }
    hang_up(key, place == USEKEY_PLACE_OPEN ? USEKEY_NOT_PRIVATE : USEKEY_NO_GATE);
    return false;
}

static void put_numbers(core_buf_t *line, const usekey *key, const usekey_slot *slot) {
    core_buf_put_u64(line, key->settings.application);
    core_buf_put_char(line, ' ');
    core_buf_put_u64(line, slot->day);
}

static void write_line(usekey *key, uint32_t place) {
    static const char signs[] = "0123456789abcdef";
    const usekey_slot *slot = &key->slots[place];
    core_buf_t line;
    CORE_BUF_START(&line, key->text);
    core_buf_put_str(&line, core_str_from_cstr("key 1 "));
    put_numbers(&line, key, slot);
    core_buf_put_char(&line, ' ');
    for (uint32_t index = 0; index < USEMARK_KEY_BYTES; index++) {
        core_buf_put_char(&line, signs[slot->key[index] >> DIGIT_BITS]);
        core_buf_put_char(&line, signs[slot->key[index] & LOW_DIGIT]);
    }
    core_buf_put_char(&line, '\n');
    key->written = core_buf_len(&line);
    key->sent = 0;
    key->telling = place;
}

static bool is_all_sent(usekey *key) {
    while (key->sent < key->written) {
        size_t taken = 0;
        qmp_io_rc answer = qmp_io_send(&key->line, key->text + key->sent, key->written - key->sent, &taken);
        if (answer == QMP_IO_AGAIN) return false;
        if (answer != QMP_IO_OK) {
            hang_up(key, USEKEY_NO_GATE);
            return false;
        }
        key->sent += taken;
    }
    usekey_wipe(key->text, sizeof key->text);
    key->written = 0;
    key->sent = 0;
    key->slots[key->telling].state = USEKEY_SENT;
    return true;
}

static void tell(usekey *key) {
    for (uint32_t step = 0; step < USEKEY_SLOTS; step++) {
        uint32_t place = (key->day + step) % USEKEY_SLOTS;
        if (key->written != 0 && !is_all_sent(key)) return;
        if (key->slots[place].state != USEKEY_MADE) continue;
        write_line(key, place);
        if (!is_all_sent(key)) return;
    }
}

static bool take_answer(usekey *key, core_str_t line) {
    for (uint32_t place = 0; place < USEKEY_SLOTS; place++) {
        usekey_slot *slot = &key->slots[place];
        char bytes[ANSWER_BYTES];
        core_buf_t wanted;
        if (slot->state != USEKEY_SENT || !core_buf_init(&wanted, bytes, sizeof bytes)) continue;
        core_buf_put_str(&wanted, core_str_from_cstr("took "));
        put_numbers(&wanted, key, slot);
        if (!core_str_eq(core_buf_str(&wanted), line)) continue;
        slot->state = USEKEY_TOLD;
        key->wait_ms = USEKEY_FIRST_WAIT_MS;
        return true;
    }
    return false;
}

static void hear(usekey *key) {
    for (uint32_t count = 0; count < ANSWERS_A_TURN; count++) {
        char line[USEKEY_HEARD_BYTES];
        size_t length = 0;
        bool is_line = false;
        qmp_io_rc heard = qmp_io_recv_line(&key->line, line, sizeof line, &length);
        if (heard == QMP_IO_AGAIN) return;
        if (heard == QMP_IO_TOO_LONG) length = 0;
        is_line = heard == QMP_IO_OK || heard == QMP_IO_TOO_LONG;
        if (is_line && take_answer(key, (core_str_t){line, length})) continue;
        hang_up(key, is_line ? USEKEY_BAD_ANSWER : USEKEY_NO_GATE);
        return;
    }
}

void usekey_talk(usekey *key) {
    if (!is_connected(key)) return;
    tell(key);
    if (qmp_io_is_open(&key->line)) hear(key);
}
