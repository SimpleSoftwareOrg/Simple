#include <stdlib.h>
#include <string.h>

#include "lib/drv/usekey/tests/usekey_kit.h"

enum {
    FUZZ_STEP_MOD = 6,
    FUZZ_ANSWER_CAP = 256,
    FUZZ_RX_CAP = 64,
    FUZZ_TX_CAP = 128,
    FUZZ_SLOTS = 2,
    FUZZ_PREFIX_LEN = 8,
    FUZZ_PATTERNS = 15,
    FUZZ_JOURNAL_MARGIN = 256
};

typedef struct fuzz_slot {
    bool present;
    bool taken;
    uint32_t day;
    uint8_t reserved[2];
} fuzz_slot;

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
    int64_t now_s;
} fuzz_cursor;

typedef struct fuzz_model {
    const qmp_sys *base_sys;
    void *base_ctx;
    fuzz_slot slots[FUZZ_SLOTS];
    size_t tx_len;
    size_t rx_len;
    bool rx_discarding;
    char sent_buf[FUZZ_TX_CAP];
    char recv_buf[FUZZ_RX_CAP];
    uint8_t reserved[7];
} fuzz_model;

static usekey_kit fuzz_kit;
static fuzz_model fuzz_state;
static char fuzz_answer[FUZZ_ANSWER_CAP + 1];
static char fuzz_ticket[USEMARK_TICKET_SIGNS + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_model_reset_conn(fuzz_model *model) {
    memset(model->slots, 0, sizeof model->slots);
    model->tx_len = 0;
    model->rx_len = 0;
    model->rx_discarding = false;
}

static bool fuzz_is_digit(char sign) {
    return sign >= '0' && sign <= '9';
}

static bool fuzz_parse_u32(const char *text, size_t len, uint32_t *out, size_t *consumed) {
    uint64_t val = 0;
    size_t pos = 0;
    if (len == 0u || !fuzz_is_digit(text[0])) return false;
    if (text[0] == '0' && len > 1u && fuzz_is_digit(text[1])) return false;
    while (pos < len && fuzz_is_digit(text[pos])) {
        val = val * 10u + (uint64_t)(text[pos] - '0');
        if (val > UINT32_MAX) return false;
        pos++;
    }
    *out = (uint32_t)val;
    *consumed = pos;
    return true;
}

static void fuzz_model_note_key(fuzz_model *model, const char *line, size_t len) {
    uint32_t day = 0;
    size_t used = 0;
    uint32_t place = 0;
    if (len < FUZZ_PREFIX_LEN + 2u || memcmp(line, "key 1 3 ", FUZZ_PREFIX_LEN) != 0) return;
    if (!fuzz_parse_u32(line + FUZZ_PREFIX_LEN, len - FUZZ_PREFIX_LEN, &day, &used)) return;
    place = day % FUZZ_SLOTS;
    model->slots[place] = (fuzz_slot){.present = true, .taken = false, .day = day};
}

static void fuzz_model_note_took(fuzz_model *model, const char *line, size_t len) {
    uint32_t day = 0;
    size_t used = 0;
    if (len < 8u || memcmp(line, "took 3 ", 7) != 0) return;
    if (!fuzz_parse_u32(line + 7, len - 7, &day, &used) || 7u + used != len) return;
    for (uint32_t idx = 0; idx < FUZZ_SLOTS; idx++) {
        if (model->slots[idx].present && model->slots[idx].day == day) model->slots[idx].taken = true;
    }
}

static void fuzz_model_feed_tx(fuzz_model *model, const char *buf, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        fuzz_require(model->tx_len < sizeof model->sent_buf);
        model->sent_buf[model->tx_len] = buf[idx];
        model->tx_len++;
        if (buf[idx] == '\n') {
            fuzz_model_note_key(model, model->sent_buf, model->tx_len - 1u);
            model->tx_len = 0;
        }
    }
}

static void fuzz_model_rx_byte(fuzz_model *model, char byte) {
    if (model->rx_discarding) {
        if (byte == '\n') model->rx_discarding = false;
        return;
    }
    if (model->rx_len == sizeof model->recv_buf) {
        model->rx_len = 0;
        model->rx_discarding = byte != '\n';
        return;
    }
    model->recv_buf[model->rx_len] = byte;
    model->rx_len++;
    if (byte != '\n') return;
    size_t line_len = model->rx_len - 1u;
    if (line_len > 0u && model->recv_buf[line_len - 1u] == '\r') line_len--;
    fuzz_model_note_took(model, model->recv_buf, line_len);
    model->rx_len = 0;
}

static void fuzz_model_feed_rx(fuzz_model *model, const char *buf, size_t len) {
    for (size_t idx = 0; idx < len; idx++) fuzz_model_rx_byte(model, buf[idx]);
}

static void fuzz_model_prune_day(fuzz_model *model, int64_t utc_s) {
    uint32_t day = 0;
    int64_t sec = 0;
    fuzz_slot *slot = NULL;
    if (utc_s < 0 || utc_s / USEKEY_DAY_S > USEMARK_DAY_LAST) {
        memset(model->slots, 0, sizeof model->slots);
        return;
    }
    day = (uint32_t)(utc_s / USEKEY_DAY_S);
    sec = utc_s % USEKEY_DAY_S;
    slot = &model->slots[(day + 1u) % FUZZ_SLOTS];
    if (slot->present) {
        bool keep = (slot->day + 1u == day && sec < USEKEY_OLD_S) || (slot->day == day + 1u && sec >= USEKEY_DAY_S - USEKEY_OLD_S);
        if (!keep) *slot = (fuzz_slot){0};
    }
    slot = &model->slots[day % FUZZ_SLOTS];
    if (slot->present && slot->day != day) *slot = (fuzz_slot){0};
}

static bool fuzz_model_today_taken(const fuzz_model *model, int64_t utc_s) {
    uint32_t day = 0;
    const fuzz_slot *slot = NULL;
    if (utc_s < 0 || utc_s / USEKEY_DAY_S > USEMARK_DAY_LAST) return false;
    day = (uint32_t)(utc_s / USEKEY_DAY_S);
    slot = &model->slots[day % FUZZ_SLOTS];
    return slot->present && slot->day == day && slot->taken;
}

static int32_t fuzz_socket(void *context) {
    fuzz_model *model = context;
    return model->base_sys->socket(model->base_ctx);
}

static int64_t fuzz_connect(void *context, int32_t descriptor, const char *path) {
    fuzz_model *model = context;
    int64_t answer = model->base_sys->connect(model->base_ctx, descriptor, path);
    if (answer == 0) fuzz_model_reset_conn(model);
    return answer;
}

static int64_t fuzz_poll_out(void *context, int32_t descriptor) {
    fuzz_model *model = context;
    return model->base_sys->poll_out(model->base_ctx, descriptor);
}

static int64_t fuzz_so_error(void *context, int32_t descriptor) {
    fuzz_model *model = context;
    return model->base_sys->so_error(model->base_ctx, descriptor);
}

static int64_t fuzz_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    fuzz_model *model = context;
    int64_t got = model->base_sys->send(model->base_ctx, descriptor, buf, len);
    if (got > 0) fuzz_model_feed_tx(model, buf, (size_t)got);
    return got;
}

static int64_t fuzz_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    fuzz_model *model = context;
    int64_t got = model->base_sys->recv(model->base_ctx, descriptor, buf, cap);
    if (got > 0) fuzz_model_feed_rx(model, buf, (size_t)got);
    return got;
}

static int64_t fuzz_close(void *context, int32_t descriptor) {
    fuzz_model *model = context;
    fuzz_model_reset_conn(model);
    return model->base_sys->close(model->base_ctx, descriptor);
}

static const qmp_sys fuzz_sys = {fuzz_socket, fuzz_connect, fuzz_poll_out, fuzz_so_error, fuzz_send, fuzz_recv, fuzz_close};

static int64_t fuzz_step_time(int64_t current, uint8_t code) {
    static const int64_t deltas[FUZZ_STEP_MOD] = {0, 1, 599, USEKEY_DAY_S, -1, 0};
    uint8_t pick = code % FUZZ_STEP_MOD;
    if (pick == 5u) return -1;
    return current + deltas[pick];
}

static void fuzz_check_journal(void) {
    uint32_t limit = fuzz_kit.filled < FUZZ_PATTERNS ? fuzz_kit.filled : FUZZ_PATTERNS;
    for (uint32_t num = 1; num <= limit; num++) {
        uint8_t pattern[USEMARK_KEY_BYTES];
        usekey_kit_fill_pattern(num, pattern);
        fuzz_require(!usekey_kit_has_bytes(fuzz_kit.journal, fuzz_kit.journal_bytes, pattern, sizeof pattern));
    }
}

static void fuzz_check_invariants(int64_t utc_s) {
    uint8_t word = usekey_kit_ticket(&fuzz_kit, USEMARK_ON, fuzz_ticket);
    bool expected = fuzz_model_today_taken(&fuzz_state, utc_s);
    uint32_t count = 0;
    uint32_t days[FUZZ_SLOTS] = {0};
    fuzz_require((word == USEMARK_ON) == expected);
    fuzz_require((usekey_why_of(&fuzz_kit.key) == USEKEY_FINE) == expected);
    if (fuzz_kit.key.written == 0u) fuzz_require(usekey_kit_is_zero(fuzz_kit.key.text, sizeof fuzz_kit.key.text));
    for (uint32_t idx = 0; idx < FUZZ_SLOTS; idx++) {
        if (fuzz_kit.key.slots[idx].state != USEKEY_EMPTY) days[count++] = fuzz_kit.key.slots[idx].day;
    }
    if (count == 2u) {
        uint32_t diff = days[0] > days[1] ? days[0] - days[1] : days[1] - days[0];
        fuzz_require(diff <= 1u);
    }
    if (word == USEMARK_ON) fuzz_require(usekey_kit_gate_opens(&fuzz_kit, fuzz_ticket, utc_s));
    fuzz_check_journal();
    if (fuzz_kit.journal_bytes > USEKEY_KIT_JOURNAL_BYTES - FUZZ_JOURNAL_MARGIN) fuzz_kit.journal_bytes = 0;
}

static void fuzz_set_answer(fuzz_cursor *cursor, uint8_t count) {
    size_t take = count;
    if (take > cursor->size - cursor->pos) take = cursor->size - cursor->pos;
    if (take == 0u) {
        fuzz_kit.answer = NULL;
        fuzz_kit.answer_given = 0;
        return;
    }
    for (size_t idx = 0; idx < take; idx++) {
        uint8_t byte = cursor->data[cursor->pos + idx];
        fuzz_answer[idx] = byte == 0u ? 'x' : (char)byte;
    }
    fuzz_answer[take] = '\0';
    cursor->pos += take;
    fuzz_kit.answer = fuzz_answer;
    fuzz_kit.answer_given = 0;
}

static void fuzz_run_step(fuzz_cursor *cursor, uint8_t flags, uint8_t ans_len) {
    int64_t step_utc = fuzz_step_time(cursor->now_s, flags);
    if (step_utc >= 0) cursor->now_s = step_utc;
    fuzz_kit.is_there = (flags & 8u) != 0u;
    fuzz_kit.takes = (flags & 16u) != 0u;
    fuzz_kit.answers_late = (flags & 32u) != 0u;
    if ((flags & 64u) != 0u) usekey_kit_gate_dies(&fuzz_kit);
    fuzz_set_answer(cursor, ans_len);
    fuzz_model_prune_day(&fuzz_state, step_utc);
    usekey_kit_turn(&fuzz_kit, step_utc);
    fuzz_check_invariants(step_utc);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {data, size, 0, USEKEY_KIT_MIDNIGHT};
    usekey_kit_open(&fuzz_kit);
    memset(&fuzz_state, 0, sizeof fuzz_state);
    fuzz_state.base_sys = fuzz_kit.key.settings.sys;
    fuzz_state.base_ctx = fuzz_kit.key.settings.sys_context;
    fuzz_kit.key.line.sys = &fuzz_sys;
    fuzz_kit.key.line.sys_ctx = &fuzz_state;
    while (cursor.pos + 2u <= cursor.size) {
        uint8_t flags = cursor.data[cursor.pos];
        uint8_t ans_len = cursor.data[cursor.pos + 1u];
        cursor.pos += 2u;
        fuzz_run_step(&cursor, flags, ans_len);
    }
    return 0;
}
