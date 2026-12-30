#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/design/stub/src/designstub_internal.h"

typedef struct scalar_spec {
    const char *word;
    const char *ctype;
    const char *enum_name;
    uint32_t bytes;
    int64_t low;
    int64_t high;
} scalar_spec;

static const scalar_spec scalar_table[] = {
    [EV_U8] = {"u8", "uint8_t", "EV_U8", 1u, 0, UINT8_MAX},
    [EV_U16] = {"u16", "uint16_t", "EV_U16", 2u, 0, UINT16_MAX},
    [EV_U32] = {"u32", "uint32_t", "EV_U32", 4u, 0, UINT32_MAX},
    [EV_U64] = {"u64", "uint64_t", "EV_U64", 8u, 0, INT64_MAX},
    [EV_I8] = {"i8", "int8_t", "EV_I8", 1u, INT8_MIN, INT8_MAX},
    [EV_I16] = {"i16", "int16_t", "EV_I16", 2u, INT16_MIN, INT16_MAX},
    [EV_I32] = {"i32", "int32_t", "EV_I32", 4u, INT32_MIN, INT32_MAX},
    [EV_I64] = {"i64", "int64_t", "EV_I64", 8u, INT64_MIN, INT64_MAX},
    [EV_CHAR] = {"char", "char", "EV_CHAR", 1u, 0, 0},
};

const char *designstub_scalar_ctype(uint8_t scalar) {
    return (scalar >= EV_U8 && scalar <= EV_CHAR) ? scalar_table[scalar].ctype : "";
}

const char *designstub_scalar_enum(uint8_t scalar) {
    return (scalar >= EV_U8 && scalar <= EV_CHAR) ? scalar_table[scalar].enum_name : "";
}

static uint32_t scalar_bytes(uint8_t scalar) {
    return (scalar >= EV_U8 && scalar <= EV_CHAR) ? scalar_table[scalar].bytes : 0u;
}

static bool fail_msg(designstub_msg *err, const char *rule, const char *text) {
    err->rule = rule;
    err->text = text;
    return false;
}

static bool match_scalar(core_str_t word, uint8_t *out_scalar) {
    for (uint8_t code = EV_U8; code <= EV_CHAR; code++) {
        if (core_str_eq(word, core_str_from_cstr(scalar_table[code].word))) {
            *out_scalar = code;
            return true;
        }
    }
    return false;
}

static bool apply_sign(bool neg, uint64_t mag, int64_t *out_value) {
    if (neg) {
        if (mag == (uint64_t)INT64_MAX + 1u) {
            *out_value = INT64_MIN;
            return true;
        }
        if (mag > (uint64_t)INT64_MAX) return false;
        *out_value = -(int64_t)mag;
        return true;
    }
    if (mag > (uint64_t)INT64_MAX) return false;
    *out_value = (int64_t)mag;
    return true;
}

static bool parse_i64_strict(core_str_t text, int64_t *out_value) {
    if (text.len == 0u) return false;
    bool neg = text.ptr[0] == '-';
    if (neg) text = (core_str_t){text.ptr + 1u, text.len - 1u};
    if (text.len == 0u || (text.len > 1u && text.ptr[0] == '0')) return false;
    if (neg && text.ptr[0] == '0') return false;
    uint64_t mag = 0u;
    if (!core_parse_u64(text, &mag)) return false;
    return apply_sign(neg, mag, out_value);
}

static bool parse_count(core_str_t text, uint32_t *out_count) {
    if (text.len == 0u || text.ptr[0] == '0') return false;
    uint64_t count = 0u;
    if (!core_parse_u64(text, &count) || count == 0u || count > DESIGNSTUB_MAX_FIXED_BYTES) return false;
    *out_count = (uint32_t)(count & UINT32_MAX);
    return true;
}

static bool check_bounds(designstub_field *field, int64_t low, int64_t high, designstub_msg *err) {
    const scalar_spec *spec = &scalar_table[field->scalar];
    if (low > high) return fail_msg(err, "bad_range", "range bounds are invalid or reversed");
    if (low < spec->low || high > spec->high) return fail_msg(err, "bad_range", "range exceeds scalar type limits");
    field->bounded = true;
    field->low = low;
    field->high = high;
    return true;
}

static bool parse_range(core_str_t text, designstub_field *field, designstub_msg *err) {
    if (field->scalar == EV_CHAR) return fail_msg(err, "bad_range", "char field cannot have a numeric range");
    core_str_t low_str = {NULL, 0u};
    core_str_t high_str = {NULL, 0u};
    if (!core_str_split_once(text, core_str_from_cstr(".."), &low_str, &high_str)) {
        return fail_msg(err, "bad_range", "range must be written (low..high)");
    }
    int64_t low = 0;
    int64_t high = 0;
    if (!parse_i64_strict(low_str, &low) || !parse_i64_strict(high_str, &high)) {
        return fail_msg(err, "bad_range", "range bounds are invalid or reversed");
    }
    return check_bounds(field, low, high, err);
}

static core_str_t take_until_delim(core_str_t text, core_str_t *rest) {
    size_t pos = 0u;
    while (pos < text.len && text.ptr[pos] != '[' && text.ptr[pos] != '(') pos++;
    *rest = (core_str_t){text.ptr + pos, text.len - pos};
    return (core_str_t){text.ptr, pos};
}

static bool parse_bracket(core_str_t *rest, designstub_field *field, designstub_msg *err) {
    core_str_t inner = {NULL, 0u};
    core_str_t after = {NULL, 0u};
    core_str_t body = {rest->ptr + 1u, rest->len - 1u};
    if (!core_str_split_once(body, core_str_from_cstr("]"), &inner, &after)) {
        return fail_msg(err, "bad_type", "missing closing bracket in array type");
    }
    if (!parse_count(inner, &field->count)) {
        return fail_msg(err, "bad_type", "array count must be 1..256 without leading zero");
    }
    *rest = after;
    return true;
}

static bool parse_paren(core_str_t *rest, designstub_field *field, designstub_msg *err) {
    core_str_t inner = {NULL, 0u};
    core_str_t after = {NULL, 0u};
    core_str_t body = {rest->ptr + 1u, rest->len - 1u};
    if (!core_str_split_once(body, core_str_from_cstr(")"), &inner, &after) || after.len != 0u) {
        return fail_msg(err, "bad_range", "malformed range suffix");
    }
    *rest = after;
    return parse_range(inner, field, err);
}

static bool parse_field_type(core_str_t spec, designstub_field *field, designstub_msg *err) {
    memset(field, 0, sizeof *field);
    field->count = 1u;
    field->role = EV_PLAIN;
    core_str_t rest = {NULL, 0u};
    core_str_t base = take_until_delim(spec, &rest);
    if (!match_scalar(base, &field->scalar)) {
        return fail_msg(err, "bad_type", "unknown field type; expected u8..u64, i8..i64, or char");
    }
    if (rest.len > 0u && rest.ptr[0] == '[' && !parse_bracket(&rest, field, err)) return false;
    if (rest.len > 0u && rest.ptr[0] == '(' && !parse_paren(&rest, field, err)) return false;
    return rest.len == 0u || fail_msg(err, "bad_type", "unexpected trailing text in field type");
}

static bool pad_name_taken(const designstub_layout_ctx *ctx, const designstub_field *pad, const char *avoid) {
    if (avoid != NULL && strcmp(pad->name, avoid) == 0) return true;
    for (uint32_t index = 0; index < ctx->count; index++) {
        if (&ctx->fields[index] == pad) continue;
        if (strcmp(ctx->fields[index].name, pad->name) == 0) return true;
    }
    return false;
}

static void pick_pad_name(const designstub_layout_ctx *ctx, designstub_field *pad, const char *avoid) {
    (void)snprintf(pad->name, sizeof pad->name, "reserved_pad_%u", pad->offset);
    for (uint32_t suffix = 1u; pad_name_taken(ctx, pad, avoid); suffix++) {
        (void)snprintf(pad->name, sizeof pad->name, "reserved_pad_%u_%u", pad->offset, suffix);
    }
}

static void append_padding(designstub_layout_ctx *ctx, uint32_t offset, uint32_t pad_bytes) {
    designstub_field *slot = &ctx->fields[ctx->count];
    memset(slot, 0, sizeof *slot);
    slot->scalar = EV_U8;
    slot->role = EV_RESERVED;
    slot->offset = offset;
    slot->count = pad_bytes;
    pick_pad_name(ctx, slot, NULL);
    ctx->count++;
}

static bool resolve_field_collision(designstub_layout_ctx *ctx, const char *name) {
    for (uint32_t index = 0; index < ctx->count; index++) {
        if (strcmp(ctx->fields[index].name, name) != 0) continue;
        if (ctx->fields[index].role != EV_RESERVED) {
            return fail_msg(&ctx->err, "name_collision", "duplicate field name");
        }
        pick_pad_name(ctx, &ctx->fields[index], name);
    }
    return true;
}

static bool store_placed_field(designstub_layout_ctx *ctx, core_str_t fname, const designstub_field *parsed, uint64_t pad) {
    char field_name[DESIGNSTUB_MAX_IDENT + 1u];
    if (!designstub_copy_cstr(field_name, sizeof field_name, fname)) {
        return fail_msg(&ctx->err, "bad_name", "field name exceeds 47 bytes");
    }
    if (!resolve_field_collision(ctx, field_name)) return false;
    designstub_field *slot = &ctx->fields[ctx->count++];
    *slot = *parsed;
    (void)designstub_copy_cstr(slot->name, sizeof slot->name, fname);
    slot->offset = (uint32_t)(ctx->offset + pad);
    uint32_t align = scalar_bytes(parsed->scalar);
    ctx->offset += pad + (uint64_t)align * (uint64_t)parsed->count;
    if (align > ctx->max_align) ctx->max_align = align;
    return true;
}

static bool place_one_field(designstub_layout_ctx *ctx, core_str_t fname, const designstub_field *parsed) {
    uint32_t align = scalar_bytes(parsed->scalar);
    uint64_t size = (uint64_t)align * (uint64_t)parsed->count;
    if (size == 0u || size > DESIGNSTUB_MAX_FIXED_BYTES) {
        return fail_msg(&ctx->err, "event_too_large", "field exceeds 256-byte event fixed part limit");
    }
    uint64_t pad = (ctx->offset % align == 0u) ? 0u : (align - (ctx->offset % align));
    if (ctx->offset + pad + size > DESIGNSTUB_MAX_FIXED_BYTES) {
        return fail_msg(&ctx->err, "event_too_large", "event fixed part exceeds 256 bytes after alignment");
    }
    if (pad > 0u) append_padding(ctx, (uint32_t)ctx->offset, (uint32_t)pad);
    return store_placed_field(ctx, fname, parsed, pad);
}

static bool add_one_draft_field(designstub_layout_ctx *ctx, core_str_t fname, core_str_t ftype) {
    core_str_t bad = {NULL, 0u};
    if (!designstub_name_valid(fname, DESIGNSTUB_MAX_IDENT, &bad)) {
        const char *why = designstub_is_c_keyword(bad) ? "field name is a word of C" : "field name is invalid or too long";
        return fail_msg(&ctx->err, "bad_name", why);
    }
    designstub_field parsed;
    if (!parse_field_type(ftype, &parsed, &ctx->err)) return false;
    return place_one_field(ctx, fname, &parsed);
}

static bool finish_layout(designstub_layout_ctx *ctx) {
    uint64_t tail_pad = (ctx->offset % ctx->max_align == 0u) ? 0u : (ctx->max_align - (ctx->offset % ctx->max_align));
    if (ctx->offset + tail_pad > DESIGNSTUB_MAX_FIXED_BYTES) {
        return fail_msg(&ctx->err, "event_too_large", "event fixed part exceeds 256 bytes with tail padding");
    }
    if (tail_pad > 0u) append_padding(ctx, (uint32_t)ctx->offset, (uint32_t)tail_pad);
    ctx->offset += tail_pad;
    return true;
}

static void commit_layout(designstub_state *state, uint32_t event_index, const designstub_layout_ctx *ctx) {
    designstub_event *entry = &state->events[event_index];
    entry->first_field = state->field_count;
    entry->field_count = ctx->count;
    entry->fixed_bytes = (uint32_t)ctx->offset;
    memcpy(&state->fields[state->field_count], ctx->fields, ctx->count * sizeof state->fields[0]);
    state->field_count += ctx->count;
}

static bool parse_all_fields(designstub_layout_ctx *ctx, core_str_t spec) {
    core_str_t rest = spec;
    core_str_t fname = {NULL, 0u};
    core_str_t ftype = {NULL, 0u};
    while (rest.len > 0u && designform_field(&rest, &fname, &ftype)) {
        if (!add_one_draft_field(ctx, fname, ftype)) return false;
    }
    return finish_layout(ctx);
}

bool designstub_layout_event(designstub_state *state, uint32_t event_index, designstub_place where, core_str_t spec) {
    designstub_layout_ctx ctx = {.fields = state->scratch_fields, .max_align = 1u};
    if (!parse_all_fields(&ctx, spec)) {
        designstub_state_error(state, where, ctx.err);
        return false;
    }
    if (state->field_count + ctx.count > DESIGNSTUB_MAX_ALL_FIELDS) {
        designstub_state_error(state, where, (designstub_msg){"too_many", "more than 2048 total event fields"});
        return false;
    }
    commit_layout(state, event_index, &ctx);
    return true;
}

static bool same_field_spec(const designstub_field *kept, core_str_t fname, const designstub_field *parsed) {
    if (!core_str_eq(fname, core_str_from_cstr(kept->name))) return false;
    if (parsed->scalar != kept->scalar || parsed->count != kept->count) return false;
    return parsed->bounded == kept->bounded && parsed->low == kept->low && parsed->high == kept->high;
}

static uint32_t skip_reserved(const designstub_state *state, const designstub_event *entry, uint32_t index) {
    while (index < entry->field_count && state->fields[entry->first_field + index].role == EV_RESERVED) index++;
    return index;
}

bool designstub_same_layout(const designstub_state *state, uint32_t event_index, core_str_t spec) {
    const designstub_event *entry = &state->events[event_index];
    uint32_t index = 0u;
    core_str_t rest = spec;
    core_str_t fname = {NULL, 0u};
    core_str_t ftype = {NULL, 0u};
    designstub_msg err = {NULL, NULL};
    while (rest.len > 0u && designform_field(&rest, &fname, &ftype)) {
        index = skip_reserved(state, entry, index);
        if (index >= entry->field_count) return false;
        designstub_field parsed;
        if (!parse_field_type(ftype, &parsed, &err)) return false;
        if (!same_field_spec(&state->fields[entry->first_field + index], fname, &parsed)) return false;
        index++;
    }
    return skip_reserved(state, entry, index) == entry->field_count;
}
