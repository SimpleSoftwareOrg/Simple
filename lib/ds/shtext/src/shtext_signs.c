#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/ds/shtext/src/shtext_internal.h"

enum { SHTEXT_OCTAL_MOST = 255, SHTEXT_OCTAL_DIGITS = 3, SHTEXT_OCTAL_BASE = 8 };
enum { FIRST_SET = 1, BOTH_SETS = 2 };

typedef struct sign_atom {
    uint8_t byte;
    bool is_class;
    core_str_t name;
} sign_atom;

typedef struct set_state {
    uint8_t *out;
    size_t count;
    bool has_class;
    bool whole_lower;
    bool whole_upper;
} set_state;

static bool is_alpha(uint8_t byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool is_alnum(uint8_t byte) {
    return is_alpha(byte) || shtext_is_digit(byte);
}

static bool is_graph(uint8_t byte) {
    return core_ascii_visible(byte);
}

static bool is_xdigit(uint8_t byte) {
    return shtext_is_digit(byte) || (byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F');
}

static bool in_class_part(core_str_t name, uint8_t byte) {
    if (shtext_is(name, "lower")) return byte >= 'a' && byte <= 'z';
    if (shtext_is(name, "upper")) return byte >= 'A' && byte <= 'Z';
    if (shtext_is(name, "print")) return byte >= ' ' && byte < CORE_ASCII_DELETE;
    if (shtext_is(name, "punct")) return is_graph(byte) && !is_alnum(byte);
    return false;
}

static bool in_class_end(core_str_t name, uint8_t byte) {
    if (shtext_is(name, "space")) return byte == ' ' || (byte >= '\t' && byte <= '\r');
    return shtext_is(name, "xdigit") && is_xdigit(byte);
}

static bool in_class(core_str_t name, uint8_t byte) {
    if (shtext_is(name, "alnum")) return is_alnum(byte);
    if (shtext_is(name, "alpha")) return is_alpha(byte);
    if (shtext_is(name, "blank")) return shtext_is_blank(byte);
    if (shtext_is(name, "cntrl")) return core_ascii_control(byte);
    if (shtext_is(name, "digit")) return shtext_is_digit(byte);
    if (shtext_is(name, "graph")) return is_graph(byte);
    return in_class_part(name, byte) || in_class_end(name, byte);
}

static bool class_known(core_str_t name) {
    static const char *const names[] = {
        "alnum", "alpha", "blank", "cntrl", "digit", "graph", "lower", "print", "punct", "space", "upper", "xdigit"
    };
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (shtext_is(name, names[index])) return true;
    }
    return false;
}

static bool push_sign(set_state *state, uint8_t byte) {
    if (state->count >= SHTEXT_SIGNS) return false;
    state->out[state->count] = byte;
    state->count++;
    return true;
}

static bool push_class(set_state *state, core_str_t name) {
    if (!class_known(name)) return false;
    state->has_class = true;
    for (uint32_t byte = 0; byte < SHTEXT_ASCII; byte++) {
        if (in_class(name, byte & UINT8_MAX) && !push_sign(state, byte & UINT8_MAX)) return false;
    }
    return true;
}

static bool read_octal(core_str_t text, size_t *place, uint8_t *byte) {
    uint32_t value = 0;
    size_t digits = 0;
    while (digits < SHTEXT_OCTAL_DIGITS && *place < text.len) {
        uint8_t sign = shtext_byte(text, *place);
        if (sign < '0' || sign > '7') break;
        value = value * SHTEXT_OCTAL_BASE + (sign - '0');
        *place += 1u;
        digits++;
    }
    if (value > SHTEXT_OCTAL_MOST) return false;
    *byte = value & UINT8_MAX;
    return true;
}

static bool read_escape(core_str_t text, size_t *place, uint8_t *byte) {
    if (*place >= text.len) return false;
    uint8_t sign = shtext_byte(text, *place);
    if (sign >= '0' && sign <= '7') return read_octal(text, place, byte);
    *place += 1u;
    if (sign == '\\') *byte = '\\';
    else if (sign == 'n') *byte = '\n';
    else if (sign == 't') *byte = '\t';
    else if (sign == 'r') *byte = '\r';
    else return false;
    return true;
}

static bool read_class(core_str_t text, size_t *place, sign_atom *atom) {
    core_str_t rest = shtext_behind(text, *place + SHTEXT_CLASS_OPEN);
    size_t end = core_str_find(rest, core_str_from_cstr(":]"));
    if (end == CORE_NPOS) return false;
    atom->is_class = true;
    atom->name = shtext_part(rest, 0, end);
    *place += SHTEXT_CLASS_OPEN + end + SHTEXT_CLASS_CLOSE;
    return true;
}

static bool is_bad_bracket(core_str_t text, size_t place) {
    size_t next = place + 1u;
    uint8_t byte = 0;
    if (next >= text.len) return false;
    if (text.ptr[next] == '=') return true;
    if (text.ptr[next] == '\\') {
        next++;
        if (!read_escape(text, &next, &byte)) return false;
    } else {
        next++;
    }
    return next < text.len && text.ptr[next] == '*';
}

static bool read_atom(core_str_t text, size_t *place, sign_atom *atom) {
    uint8_t sign = shtext_byte(text, *place);
    atom->is_class = false;
    if (sign == '[' && *place + 1u < text.len && text.ptr[*place + 1u] == ':') return read_class(text, place, atom);
    if (sign == '[' && is_bad_bracket(text, *place)) return false;
    if (sign == '\\') {
        *place += 1u;
        return read_escape(text, place, &atom->byte);
    }
    atom->byte = sign;
    *place += 1u;
    return true;
}

static bool push_range(set_state *state, uint8_t first, uint8_t last) {
    if (last < first) return false;
    for (uint32_t byte = first; byte <= last; byte++) {
        if (!push_sign(state, byte & UINT8_MAX)) return false;
    }
    return true;
}

static bool push_atom_or_range(core_str_t text, size_t *place, set_state *state) {
    sign_atom first = {0};
    sign_atom last = {0};
    if (!read_atom(text, place, &first)) return false;
    if (*place + 1u < text.len && text.ptr[*place] == '-') {
        *place += 1u;
        if (first.is_class || !read_atom(text, place, &last) || last.is_class) return false;
        return push_range(state, first.byte, last.byte);
    }
    return first.is_class ? push_class(state, first.name) : push_sign(state, first.byte);
}

static bool expand_set(core_str_t text, set_state *state) {
    size_t place = 0;
    state->whole_lower = shtext_is(text, "[:lower:]");
    state->whole_upper = shtext_is(text, "[:upper:]");
    while (place < text.len) {
        if (!push_atom_or_range(text, &place, state)) return false;
    }
    return state->count != 0;
}

static void complement_first(shtext_run *run) {
    bool seen[SHTEXT_BYTES] = {0};
    uint8_t *signs = run->call.memory->signs[0];
    size_t count = 0;
    for (size_t index = 0; index < run->changing.counts[0]; index++) seen[signs[index]] = true;
    for (uint32_t byte = 0; byte < SHTEXT_BYTES; byte++) {
        if (!seen[byte]) {
            signs[count] = byte & UINT8_MAX;
            count++;
        }
    }
    run->changing.counts[0] = count;
}

static bool valid_tr_counts(const shtext_run *run) {
    bool del = shtext_has(run, SHTEXT_TR_DELETE);
    bool sqz = shtext_has(run, SHTEXT_TR_SQUEEZE);
    if (del) return run->file_count == (sqz ? BOTH_SETS : FIRST_SET);
    return sqz ? (run->file_count == FIRST_SET || run->file_count == BOTH_SETS) : run->file_count == BOTH_SETS;
}

static bool one_sign(const uint8_t *signs, size_t count) {
    for (size_t index = 1; index < count; index++) {
        if (signs[index] != signs[0]) return false;
    }
    return true;
}

static bool pair_allowed(const set_state *first, const set_state *second, bool comp) {
    if (comp && second->has_class) return false;
    if (comp && first->has_class) return one_sign(second->out, second->count);
    if (!second->has_class) return true;
    return (first->whole_lower && second->whole_upper) || (first->whole_upper && second->whole_lower);
}

static void build_squeeze(shtext_run *run) {
    shtext_changing *changing = &run->changing;
    size_t last = changing->counts[1] != 0 ? 1u : 0u;
    for (size_t index = 0; index < changing->counts[last]; index++) {
        changing->squeeze[run->call.memory->signs[last][index]] = true;
    }
}

static void build_tables(shtext_run *run) {
    shtext_changing *changing = &run->changing;
    const uint8_t *first = run->call.memory->signs[0];
    const uint8_t *second = run->call.memory->signs[1];
    for (uint32_t byte = 0; byte < SHTEXT_BYTES; byte++) changing->change[byte] = byte & UINT8_MAX;
    if (shtext_has(run, SHTEXT_TR_DELETE)) {
        for (size_t index = 0; index < changing->counts[0]; index++) changing->drop[first[index]] = true;
    } else if (changing->counts[1] != 0) {
        for (size_t index = 0; index < changing->counts[0]; index++) {
            size_t other = index < changing->counts[1] ? index : changing->counts[1] - 1u;
            changing->change[first[index]] = second[other];
        }
    }
    if (shtext_has(run, SHTEXT_TR_SQUEEZE)) build_squeeze(run);
    changing->last = SHTEXT_BYTES;
}

bool shtext_tr_ready(shtext_run *run) {
    set_state states[2] = {{.out = run->call.memory->signs[0]}, {.out = run->call.memory->signs[1]}};
    run->opened = run->file_count;
    if (run->call.input.len > SHTEXT_INPUT || !valid_tr_counts(run)) return false;
    for (size_t index = 0; index < run->file_count; index++) {
        if (!expand_set(run->call.memory->files[index].path, &states[index])) return false;
        run->changing.counts[index] = states[index].count;
    }
    bool comp = shtext_has(run, SHTEXT_TR_COMPLEMENT);
    if (!shtext_has(run, SHTEXT_TR_DELETE) && run->file_count == BOTH_SETS && !pair_allowed(&states[0], &states[1], comp)) return false;
    if (comp) complement_first(run);
    build_tables(run);
    run->source = run->call.input;
    return true;
}

static size_t tr_chunk(shtext_changing *changing, core_str_t chunk, unsigned char *out) {
    size_t length = 0;
    for (size_t index = 0; index < chunk.len; index++) {
        uint8_t byte = shtext_byte(chunk, index);
        if (changing->drop[byte]) continue;
        byte = changing->change[byte];
        if (byte == changing->last && changing->squeeze[byte]) continue;
        out[length] = byte;
        length++;
        changing->last = byte;
    }
    return length;
}

void shtext_tr_step(shtext_run *run) {
    unsigned char *out = (unsigned char *)run->call.memory->spaces[0];
    if (run->source.len == 0) {
        run->finished = true;
        return;
    }
    core_str_t chunk = shtext_share(run, run->source);
    if (chunk.len > SHTEXT_TR_STEP) chunk.len = SHTEXT_TR_STEP;
    size_t length = tr_chunk(&run->changing, chunk, out);
    run->source = shtext_behind(run->source, chunk.len);
    shtext_spend(run, chunk.len);
    if (length != 0) shtext_put(run, (core_str_t){run->call.memory->spaces[0], length});
}
