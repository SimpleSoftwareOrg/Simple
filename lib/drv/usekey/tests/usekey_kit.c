#include "lib/drv/usekey/tests/usekey_kit.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_HANDLE = 7,
    KIT_MAX_LINE = 90,
    KIT_KEY_HEX = 64,
    KIT_PREFIX_LEN = 8,
    KIT_PATTERNS = 15,
    KIT_BYTE_STEP = 0x11,
    KIT_TICKET_DAY_HEX = 16,
    KIT_DAY_BYTES = 4,
    KIT_BYTE_BITS = 8,
    KIT_HEX_BASE = 16
};

static const char kit_place[] = "/made/up/gate.sock";
static usekey_guard kit_guard;

static void kit_require(bool holds) {
    if (!holds) abort();
}

static void kit_note(usekey_kit *kit, const void *bytes, size_t length) {
    kit_require(length <= USEKEY_KIT_JOURNAL_BYTES - kit->journal_bytes);
    if (length > 0u) memcpy(kit->journal + kit->journal_bytes, bytes, length);
    kit->journal_bytes += length;
}

static int kit_hex_value(char sign) {
    unsigned char code = (unsigned char)sign;
    if (code >= '0' && code <= '9') return (int)(code - '0');
    if (code >= 'a' && code <= 'f') return (int)(code - 'a' + 10);
    return -1;
}

static bool kit_is_digit(char sign) {
    unsigned char code = (unsigned char)sign;
    return code >= '0' && code <= '9';
}

static bool kit_read_digits(const char *text, size_t limit, uint32_t *out_day, size_t *out_pos) {
    uint32_t value = 0;
    size_t pos = 0;
    while (pos < limit && kit_is_digit(text[pos])) {
        uint32_t digit = (uint32_t)((unsigned char)text[pos] - (unsigned char)'0');
        if (value > (UINT32_MAX - digit) / 10u) return false;
        value = value * 10u + digit;
        pos++;
    }
    *out_day = value;
    *out_pos = pos;
    return true;
}

static bool kit_parse_day(const char *text, size_t limit, uint32_t *out_day, size_t *out_pos) {
    size_t pos = 0;
    if (limit == 0u || !kit_is_digit(text[0])) return false;
    if (text[0] == '0' && limit > 1u && kit_is_digit(text[1])) return false;
    if (!kit_read_digits(text, limit, out_day, &pos)) return false;
    if (pos == limit || text[pos] != ' ') return false;
    *out_pos = pos + 1u;
    return true;
}

static bool kit_copy_hex(const char *src, char dst[KIT_KEY_HEX + 1]) {
    for (size_t idx = 0; idx < KIT_KEY_HEX; idx++) {
        if (kit_hex_value(src[idx]) < 0) return false;
        dst[idx] = src[idx];
    }
    dst[KIT_KEY_HEX] = '\0';
    return true;
}

static bool kit_parse_key_line(const usekey_kit *kit, uint32_t *out_day, char hex[KIT_KEY_HEX + 1]) {
    size_t pos = 0;
    if (kit->held > KIT_MAX_LINE || kit->held < KIT_PREFIX_LEN + KIT_KEY_HEX + 3u) return false;
    if (memcmp(kit->line, "key 1 3 ", KIT_PREFIX_LEN) != 0) return false;
    if (!kit_parse_day(kit->line + KIT_PREFIX_LEN, kit->held - KIT_PREFIX_LEN - 1u, out_day, &pos)) return false;
    if (KIT_PREFIX_LEN + pos + KIT_KEY_HEX + 1u != kit->held) return false;
    return kit_copy_hex(kit->line + KIT_PREFIX_LEN + pos, hex);
}

static void kit_put_key(usekey_kit *kit, uint32_t day, const char hex[KIT_KEY_HEX + 1]) {
    for (uint32_t idx = 0; idx < kit->key_count; idx++) {
        if (kit->keys[idx].day != day) continue;
        memcpy(kit->keys[idx].hex, hex, KIT_KEY_HEX + 1u);
        return;
    }
    if (kit->key_count == USEKEY_KIT_KEYS) {
        memmove(kit->keys, kit->keys + 1, (USEKEY_KIT_KEYS - 1u) * sizeof kit->keys[0]);
        kit->key_count--;
    }
    kit->keys[kit->key_count].day = day;
    memcpy(kit->keys[kit->key_count].hex, hex, KIT_KEY_HEX + 1u);
    kit->key_count++;
}

static void kit_push_waiting(usekey_kit *kit, uint32_t day) {
    if (kit->waiting_count == USEKEY_KIT_KEYS) {
        memmove(kit->waiting, kit->waiting + 1, (USEKEY_KIT_KEYS - 1u) * sizeof kit->waiting[0]);
        kit->waiting_count--;
        kit->took_given = 0;
        if (kit->ready_count > kit->waiting_count) kit->ready_count = kit->waiting_count;
    }
    kit->waiting[kit->waiting_count] = day;
    kit->waiting_count++;
    if (!kit->answers_late) kit->ready_count++;
}

static void kit_store(usekey_kit *kit) {
    uint32_t day = 0;
    char hex[KIT_KEY_HEX + 1];
    int first = 0;
    kit_require(kit_parse_key_line(kit, &day, hex));
    first = kit_hex_value(hex[0]);
    kit_require(first >= 0 && first < KIT_HEX_BASE);
    kit->told++;
    kit->got |= 1u << (uint32_t)first;
    kit_put_key(kit, day, hex);
    kit_push_waiting(kit, day);
    kit->held = 0;
}

static void kit_reset_conn(usekey_kit *kit) {
    kit->held = 0;
    kit->answer_given = 0;
    kit->took_given = 0;
    kit->key_count = 0;
    kit->waiting_count = 0;
    kit->ready_count = 0;
    memset(kit->line, 0, sizeof kit->line);
    memset(kit->waiting, 0, sizeof kit->waiting);
    memset(kit->keys, 0, sizeof kit->keys);
}

static void kit_maybe_die(usekey_kit *kit) {
    if (kit->lives != 0u) return;
    kit->is_there = false;
    usekey_kit_gate_dies(kit);
}

static void kit_feed(usekey_kit *kit, const char *bytes, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        kit_require(kit->held < sizeof kit->line);
        kit->line[kit->held] = bytes[idx];
        kit->held++;
        if (bytes[idx] == '\n') kit_store(kit);
    }
}

static int32_t kit_socket(void *context) {
    (void)context;
    return KIT_HANDLE;
}

static int64_t kit_connect(void *context, int32_t descriptor, const char *socket_path) {
    usekey_kit *kit = context;
    (void)descriptor;
    (void)socket_path;
    kit->tries++;
    if (!kit->is_there) return -(int64_t)ENOENT;
    kit->is_connected = true;
    kit_reset_conn(kit);
    return 0;
}

static int64_t kit_none(void *context, int32_t descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static int64_t kit_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    usekey_kit *kit = context;
    size_t most = len;
    (void)descriptor;
    kit->sends++;
    kit_maybe_die(kit);
    if (!kit->is_connected) return -(int64_t)EPIPE;
    if (!kit->takes || (kit->waits_after_send && kit->has_sent)) return -(int64_t)EAGAIN;
    if (most > kit->piece) most = kit->piece;
    if (most > kit->lives) most = (size_t)kit->lives;
    kit->lives -= most;
    kit->has_sent = true;
    kit_feed(kit, buf, most);
    return (int64_t)most;
}

static int64_t kit_give(core_str_t text, size_t *given, void *buf, size_t cap) {
    size_t left = text.len - *given;
    size_t take = left < cap ? left : cap;
    memcpy(buf, text.ptr + *given, take);
    *given += take;
    return (int64_t)take;
}

static int64_t kit_recv_answer(usekey_kit *kit, void *buf, size_t cap) {
    core_str_t answer = core_str_from_cstr(kit->answer);
    if (kit->answer_given >= answer.len) return -(int64_t)EAGAIN;
    return kit_give(answer, &kit->answer_given, buf, cap);
}

static int64_t kit_recv_took(usekey_kit *kit, void *buf, size_t cap) {
    char line[USEKEY_LINE_BYTES];
    core_buf_t out;
    int64_t taken = 0;
    kit_require(core_buf_init(&out, line, sizeof line));
    core_buf_put_str(&out, core_str_from_cstr("took 3 "));
    core_buf_put_u64(&out, kit->waiting[0]);
    core_buf_put_char(&out, '\n');
    kit_require(!core_buf_overflow(&out));
    taken = kit_give(core_buf_str(&out), &kit->took_given, buf, cap);
    if (kit->took_given < core_buf_len(&out)) return taken;
    kit->took_given = 0;
    memmove(kit->waiting, kit->waiting + 1, (kit->waiting_count - 1u) * sizeof kit->waiting[0]);
    kit->waiting_count--;
    kit->ready_count--;
    return taken;
}

static int64_t kit_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    usekey_kit *kit = context;
    (void)descriptor;
    kit->receives++;
    kit_maybe_die(kit);
    if (!kit->is_connected) return 0;
    if (!kit->answers) return -(int64_t)EAGAIN;
    if (kit->answer != NULL) return kit_recv_answer(kit, buf, cap);
    if (kit->ready_count == 0u || kit->waiting_count == 0u) return -(int64_t)EAGAIN;
    return kit_recv_took(kit, buf, cap);
}

static int64_t kit_close(void *context, int32_t descriptor) {
    usekey_kit *kit = context;
    (void)descriptor;
    kit->closes++;
    kit->is_connected = false;
    return 0;
}

static const qmp_sys kit_sys = {kit_socket, kit_connect, kit_none, kit_none, kit_send, kit_recv, kit_close};

static usekey_place kit_look(void *context, const char *place) {
    const usekey_kit *kit = context;
    (void)place;
    return kit->place;
}

static bool kit_is_ours(void *context, int32_t descriptor) {
    const usekey_kit *kit = context;
    (void)descriptor;
    return kit->is_ours;
}

static uint8_t kit_pattern_byte(uint32_t number) {
    static const uint8_t table[KIT_PATTERNS] = {
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
    };
    return table[(number - 1u) % KIT_PATTERNS];
}

void usekey_kit_fill_pattern(uint32_t number, uint8_t out[USEMARK_KEY_BYTES]) {
    memset(out, kit_pattern_byte(number), USEMARK_KEY_BYTES);
}

static ports_random_err_t kit_fill(void *context, void *buf, size_t len) {
    usekey_kit *kit = context;
    if (buf == NULL && len > 0u) return PORTS_RANDOM_E_ARG;
    if (kit->random_fails) return PORTS_RANDOM_E_FAIL;
    kit->filled++;
    if (len > 0u) memset(buf, kit_pattern_byte(kit->filled), len);
    return PORTS_RANDOM_OK;
}

static void kit_say(void *context, core_str_t line) {
    usekey_kit *kit = context;
    kit->lines_said++;
    kit_note(kit, line.ptr, line.len);
}

static const usekey_say_ops kit_say_ops = {kit_say};
static const ports_random_ops_t kit_random_ops = {kit_fill};

usekey_settings usekey_kit_settings(usekey_kit *kit) {
    kit_guard = (usekey_guard){kit_look, kit_is_ours, kit};
    usekey_settings settings = {
        .application = USEKEY_KIT_APPLICATION,
        .build = USEKEY_KIT_BUILD,
        .place = kit_place,
        .random = {&kit_random_ops, kit},
        .sys = &kit_sys,
        .sys_context = kit,
        .guard = &kit_guard,
        .say = &kit_say_ops,
        .say_context = kit,
    };
    return settings;
}

void usekey_kit_open(usekey_kit *kit) {
    usekey_settings settings;
    memset(kit, 0, sizeof *kit);
    kit->is_there = true;
    kit->takes = true;
    kit->answers = true;
    kit->is_ours = true;
    kit->place = USEKEY_PLACE_GOOD;
    kit->piece = SIZE_MAX;
    kit->lives = UINT64_MAX;
    settings = usekey_kit_settings(kit);
    kit_require(usekey_init(&kit->key, &settings));
}

void usekey_kit_turn(usekey_kit *kit, int64_t utc_s) {
    usekey_time now = {(uint64_t)kit->turns * USEKEY_FIRST_WAIT_MS, utc_s};
    kit->has_sent = false;
    kit->ready_count = kit->waiting_count;
    usekey_turn(&kit->key, now);
    kit->turns++;
}

uint8_t usekey_kit_ticket(usekey_kit *kit, uint8_t word, char text[USEMARK_TICKET_SIGNS + 1]) {
    usekey_person person = {7, USEMARK_STAFF, 2, USEMARK_USE, word};
    uint8_t answer = usekey_ticket(&kit->key, &person, text);
    text[USEMARK_TICKET_SIGNS] = '\0';
    if (answer == USEMARK_ON) {
        kit_note(kit, "on ", 3);
        kit_note(kit, text, USEMARK_TICKET_SIGNS);
        kit_note(kit, "\n", 1);
        return answer;
    }
    kit_note(kit, answer == USEMARK_ASK ? "ask\n" : "off\n", 4);
    return answer;
}

static bool kit_decode_byte(const char *hex, uint8_t *out) {
    int high = kit_hex_value(hex[0]);
    int low = kit_hex_value(hex[1]);
    if (high < 0 || low < 0) return false;
    *out = testfit_u8((uint32_t)high * KIT_HEX_BASE + (uint32_t)low);
    return true;
}

static bool kit_decode_hex(const char hex[KIT_KEY_HEX + 1], uint8_t key[USEMARK_KEY_BYTES]) {
    for (size_t idx = 0; idx < USEMARK_KEY_BYTES; idx++) {
        if (!kit_decode_byte(hex + idx * 2u, &key[idx])) return false;
    }
    return true;
}

static bool kit_ticket_day(const char *ticket, uint32_t *out_day) {
    uint32_t day = 0;
    for (size_t idx = 0; idx < KIT_DAY_BYTES; idx++) {
        uint8_t byte = 0;
        if (!kit_decode_byte(ticket + KIT_TICKET_DAY_HEX + idx * 2u, &byte)) return false;
        day |= (uint32_t)byte << (idx * KIT_BYTE_BITS);
    }
    *out_day = day;
    return true;
}

const char *usekey_kit_day_hex(const usekey_kit *kit, uint32_t day) {
    for (uint32_t idx = 0; idx < kit->key_count; idx++) {
        if (kit->keys[idx].day == day) return kit->keys[idx].hex;
    }
    return NULL;
}

static bool kit_is_open_day(uint32_t day, uint32_t today, int64_t second) {
    return day == today || (day + 1u == today && second < USEKEY_OLD_S);
}

bool usekey_kit_gate_opens(const usekey_kit *kit, const char *ticket, int64_t utc_s) {
    uint8_t raw[USEMARK_KEY_BYTES];
    usemark_fields fields;
    const char *hex = NULL;
    uint32_t today = 0;
    uint32_t day = 0;
    int64_t day_num = 0;
    if (utc_s < 0 || ticket == NULL || strlen(ticket) != USEMARK_TICKET_SIGNS) return false;
    day_num = utc_s / USEKEY_DAY_S;
    if (day_num > USEMARK_DAY_LAST) return false;
    today = testfit_signed_u32(day_num);
    if (!kit_ticket_day(ticket, &day) || !kit_is_open_day(day, today, utc_s % USEKEY_DAY_S)) return false;
    hex = usekey_kit_day_hex(kit, day);
    if (hex == NULL || !kit_decode_hex(hex, raw)) return false;
    return usemark_open(raw, core_str_from_cstr(ticket), &fields) == USEMARK_OK;
}

void usekey_kit_gate_dies(usekey_kit *kit) {
    kit->is_connected = false;
    kit_reset_conn(kit);
}

bool usekey_kit_is_zero(const void *bytes, size_t size) {
    const uint8_t *cursor = bytes;
    for (size_t idx = 0; idx < size; idx++) {
        if (cursor[idx] != 0u) return false;
    }
    return true;
}

bool usekey_kit_has_bytes(const void *haystack, size_t size, const void *needle, size_t length) {
    const uint8_t *data = haystack;
    if (length == 0u || length > size) return false;
    for (size_t idx = 0; idx + length <= size; idx++) {
        if (memcmp(data + idx, needle, length) == 0) return true;
    }
    return false;
}

bool usekey_kit_has_text(const usekey_kit *kit, const char *needle) {
    return usekey_kit_has_bytes(kit->journal, kit->journal_bytes, needle, strlen(needle));
}

bool usekey_kit_has_key_bytes(const usekey_kit *kit, uint32_t number) {
    uint8_t pattern[USEMARK_KEY_BYTES];
    usekey_kit_fill_pattern(number, pattern);
    return usekey_kit_has_bytes(&kit->key, sizeof kit->key, pattern, sizeof pattern);
}
