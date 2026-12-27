#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/starter/starter_rules.h"
#include "lib/base/core/parse.h"

enum { NIBBLE_BITS = 4, NIBBLE_MASK = 0xF };

static const char digits[] = "0123456789abcdef";
static const char *const stages[] = {"idle", "begins", "runs", "ready"};
static const starter_stage stage_of[] = {STARTER_IDLE, STARTER_BEGINS, STARTER_RUNS, STARTER_READY};
static const char *const whys[] = {"no", "other", "late", "person", "program"};
static const starter_why why_of[] = {STARTER_WHY_NOT, STARTER_WHY_OTHER, STARTER_WHY_LATE, STARTER_WHY_PERSON, STARTER_WHY_PROGRAM};

_Static_assert(sizeof stages / sizeof stages[0] == STARTER_READY + 1, "a word for each stage");
_Static_assert(sizeof whys / sizeof whys[0] == STARTER_WHY_PROGRAM + 1, "a word for each reason");

typedef struct starter_reader {
    core_str_t rest;
    bool good;
} starter_reader;

bool starter_same(const verbook_digest *one, const verbook_digest *other) {
    return memcmp(one->bytes, other->bytes, sizeof one->bytes) == 0;
}

void starter_hex_put(core_buf_t *into, const verbook_digest *digest) {
    for (size_t index = 0; index < VERBOOK_DIGEST; index++) {
        core_buf_put_char(into, digits[digest->bytes[index] >> NIBBLE_BITS]);
        core_buf_put_char(into, digits[digest->bytes[index] & NIBBLE_MASK]);
    }
}

static bool lower_hex(uint8_t letter) {
    return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f');
}

bool starter_hex_read(core_str_t text, verbook_digest *digest) {
    if (text.len != STARTER_HEX) return false;
    for (size_t index = 0; index < STARTER_HEX; index++) {
        if (!lower_hex((unsigned char)text.ptr[index])) return false;
    }
    for (size_t index = 0; index < VERBOOK_DIGEST; index++) {
        const int32_t high = core_parse_hex_nibble(text.ptr[2u * index]);
        const int32_t low = core_parse_hex_nibble(text.ptr[2u * index + 1u]);
        digest->bytes[index] = (high << NIBBLE_BITS | low) & UINT8_MAX;
    }
    return true;
}

bool starter_name_fits(core_str_t name) {
    if (name.len == 0 || name.len >= STARTER_NAME) return false;
    for (size_t index = 0; index < name.len; index++) {
        const uint8_t letter = (unsigned char)name.ptr[index];
        if ((letter < 'a' || letter > 'z') && (letter < '0' || letter > '9') && letter != '_') return false;
    }
    return true;
}

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, number);
}

static void put_parts(core_buf_t *into, const char *word, const starter_parts *parts) {
    for (uint32_t index = 0; index < parts->count; index++) {
        put_word(into, word);
        put_word(into, parts->rows[index].name);
        core_buf_put_char(into, ' ');
        starter_hex_put(into, &parts->rows[index].digest);
        core_buf_put_char(into, '\n');
    }
}

static void put_run(core_buf_t *into, const starter_note *note) {
    put_word(into, "starter 1\nrun");
    put_number(into, note->run);
    core_buf_put_char(into, ' ');
    put_word(into, stages[note->stage]);
    put_number(into, note->process);
    put_number(into, note->begun_ms);
    put_number(into, note->key);
    put_word(into, "\nends ");
    put_word(into, whys[note->why]);
    put_number(into, note->ends_ms);
}

bool starter_note_write(const starter_note *note, core_buf_t *into) {
    put_run(into, note);
    put_word(into, "\ncounts ");
    core_buf_put_u64(into, note->backs);
    put_number(into, note->cuts);
    put_number(into, note->leaves);
    put_word(into, "\nboot ");
    put_word(into, note->boot);
    put_word(into, note->proven ? "\nproven " : "\ntrial ");
    starter_hex_put(into, &note->digest);
    core_buf_put_char(into, '\n');
    put_parts(into, "attached ", &note->attached);
    put_parts(into, "left ", &note->left);
    put_word(into, "end\n");
    return !core_buf_overflow(into);
}

static core_str_t until(starter_reader *from, const char *mark) {
    core_str_t found = {NULL, 0};
    if (from->good) from->good = core_str_split_once(from->rest, core_str_from_cstr(mark), &found, &from->rest);
    return from->good ? found : (core_str_t){NULL, 0};
}

static uint64_t number_until(starter_reader *from, const char *mark) {
    uint64_t number = 0;
    const core_str_t found = until(from, mark);
    if (from->good) from->good = core_parse_u64(found, &number);
    return number;
}

static void expect(starter_reader *from, const char *word) {
    const core_str_t wanted = core_str_from_cstr(word);
    from->good = from->good && core_str_starts_with(from->rest, wanted);
    if (from->good) from->rest = (core_str_t){from->rest.ptr + wanted.len, from->rest.len - wanted.len};
}

static starter_stage read_stage(starter_reader *from) {
    const core_str_t word = until(from, " ");
    for (uint32_t index = 0; index <= STARTER_READY; index++) {
        if (core_str_eq(word, core_str_from_cstr(stages[index]))) return stage_of[index];
    }
    from->good = false;
    return STARTER_IDLE;
}

static starter_why read_why(starter_reader *from) {
    const core_str_t word = until(from, " ");
    for (uint32_t index = 0; index <= STARTER_WHY_PROGRAM; index++) {
        if (core_str_eq(word, core_str_from_cstr(whys[index]))) return why_of[index];
    }
    from->good = false;
    return STARTER_WHY_NOT;
}

static void read_boot(starter_reader *from, char boot[STARTER_BOOT]) {
    const core_str_t word = until(from, "\n");
    from->good = from->good && word.len < STARTER_BOOT && memchr(word.ptr, '\0', word.len) == NULL;
    if (from->good) memcpy(boot, word.ptr, word.len);
}

static void read_parts(starter_reader *from, const char *word, starter_parts *parts) {
    while (from->good && core_str_starts_with(from->rest, core_str_from_cstr(word))) {
        core_str_t name;
        verbook_digest digest = {0};
        expect(from, word);
        name = until(from, " ");
        from->good = starter_hex_read(until(from, "\n"), &digest) && starter_part_put(parts, name, &digest);
    }
}

static void read_run(starter_reader *from, starter_note *note) {
    expect(from, "starter 1\nrun ");
    note->run = number_until(from, " ");
    note->stage = read_stage(from);
    note->process = number_until(from, " ");
    note->begun_ms = number_until(from, " ");
    note->key = number_until(from, "\n");
    expect(from, "ends ");
    note->why = read_why(from);
    note->ends_ms = number_until(from, "\n");
}

static void read_all(starter_reader *from, starter_note *note) {
    read_run(from, note);
    expect(from, "counts ");
    note->backs = number_until(from, " ");
    note->cuts = number_until(from, " ");
    note->leaves = number_until(from, "\n");
    expect(from, "boot ");
    read_boot(from, note->boot);
    note->proven = core_str_starts_with(from->rest, core_str_from_cstr("proven "));
    expect(from, note->proven ? "proven " : "trial ");
    from->good = from->good && starter_hex_read(until(from, "\n"), &note->digest);
    read_parts(from, "attached ", &note->attached);
    read_parts(from, "left ", &note->left);
    expect(from, "end\n");
}

bool starter_note_read(core_str_t text, starter_note *note, char again[STARTER_NOTE_BYTES]) {
    core_buf_t into;
    starter_reader from = {text, true};
    memset(note, 0, sizeof *note);
    read_all(&from, note);
    (void)core_buf_init(&into, again, STARTER_NOTE_BYTES);
    if (from.good && starter_note_write(note, &into) && core_str_eq(core_buf_str(&into), text)) return true;
    memset(note, 0, sizeof *note);
    return false;
}

static bool read_part(core_str_t text, bool with_digest, starter_part *part) {
    starter_reader from = {text, true};
    const core_str_t name = with_digest ? until(&from, " ") : text;
    if (!from.good || !starter_name_fits(name)) return false;
    memcpy(part->name, name.ptr, name.len);
    return !with_digest || starter_hex_read(from.rest, &part->digest);
}

starter_word starter_word_read(core_str_t line) {
    const core_str_t attached = core_str_from_cstr("attached ");
    const core_str_t detached = core_str_from_cstr("detached ");
    const bool with_digest = core_str_starts_with(line, attached);
    starter_word word = {.say = STARTER_NOTHING};
    if (core_str_eq(line, core_str_from_cstr("ready"))) word.say = STARTER_SAYS_READY;
    if (core_str_eq(line, core_str_from_cstr("ending"))) word.say = STARTER_SAYS_ENDING;
    if (!with_digest && !core_str_starts_with(line, detached)) return word;
    line = (core_str_t){line.ptr + attached.len, line.len - attached.len};
    if (read_part(line, with_digest, &word.part)) word.say = with_digest ? STARTER_SAYS_ATTACHED : STARTER_SAYS_DETACHED;
    return word;
}

starter_order starter_order_read(core_str_t line) {
    static const char *const calls[] = {"status", "back", "freeze", "thaw", "lift"};
    static const starter_call call_of[] = {STARTER_STATUS, STARTER_BACK, STARTER_FREEZE, STARTER_THAW, STARTER_LIFT};
    const core_str_t take = core_str_from_cstr("take ");
    starter_order order = {.call = STARTER_NO_CALL};
    for (size_t index = 0; index < sizeof calls / sizeof calls[0]; index++) {
        if (core_str_eq(line, core_str_from_cstr(calls[index]))) order.call = call_of[index];
    }
    if (!core_str_starts_with(line, take)) return order;
    line = (core_str_t){line.ptr + take.len, line.len - take.len};
    if (starter_hex_read(line, &order.digest)) order.call = STARTER_TAKE;
    return order;
}
