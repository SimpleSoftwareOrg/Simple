#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/src/a2uiwire_priv.h"

typedef struct env_spec_t {
    core_str_t version;
    core_str_t message_key;
    core_str_t surface_id;
} env_spec_t;

typedef struct frag_spec_t {
    core_str_t field_key;
    core_str_t raw_json;
    bool require_array;
    size_t start_len;
} frag_spec_t;

static a2ui_out_rc_t map_frag_err(jpull_err_t err) {
    if (err == JPULL_E_UTF8) {
        return A2UI_OUT_BAD_UTF8;
    }
    if (err == JPULL_E_DEPTH) {
        return A2UI_OUT_DEPTH;
    }
    if (err == JPULL_E_NOMEM) {
        return A2UI_OUT_OVERFLOW;
    }
    return A2UI_OUT_BAD_JSON;
}

static a2ui_out_rc_t check_fragment_input(core_str_t json_text) {
    if (json_text.ptr == NULL || json_text.len == 0) {
        return A2UI_OUT_BAD_JSON;
    }
    return a2ui_check_utf8(json_text, NULL) ? A2UI_OUT_OK : A2UI_OUT_BAD_UTF8;
}

static a2ui_out_rc_t check_str_arg(core_str_t text, bool allow_empty) {
    if (text.ptr == NULL && text.len > 0) {
        return A2UI_OUT_BAD_ARG;
    }
    if (!allow_empty && text.len == 0) {
        return A2UI_OUT_BAD_ARG;
    }
    return a2ui_check_utf8(text, NULL) ? A2UI_OUT_OK : A2UI_OUT_BAD_UTF8;
}

static a2ui_out_rc_t fail_out(core_buf_t *out, size_t start_len, a2ui_out_rc_t reason) {
    core_buf_truncate(out, start_len);
    return reason;
}

static a2ui_out_rc_t finish_line(core_buf_t *out, size_t start_len) {
    core_buf_put_char(out, '\n');
    if (core_buf_overflow(out)) {
        return fail_out(out, start_len, A2UI_OUT_OVERFLOW);
    }
    if (core_buf_len(out) - start_len > A2UI_MAX_OUTBOUND_LINE) {
        return fail_out(out, start_len, A2UI_OUT_OVERFLOW);
    }
    return A2UI_OUT_OK;
}

static a2ui_out_rc_t check_head(core_str_t version, core_str_t surface_id) {
    a2ui_out_rc_t check = check_str_arg(version, false);
    if (check != A2UI_OUT_OK) {
        return check;
    }
    if (!a2ui_str_eq_cstr(version, "1.0")) {
        return A2UI_OUT_BAD_ARG;
    }
    return check_str_arg(surface_id, false);
}

static a2ui_out_rc_t begin_envelope(core_buf_t *out, json_writer_t *writer, const env_spec_t *spec) {
    if (!json_w_init(writer, out)) {
        return A2UI_OUT_BAD_ARG;
    }
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("version"));
    json_w_string(writer, spec->version);
    json_w_key(writer, spec->message_key);
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("surfaceId"));
    json_w_string(writer, spec->surface_id);
    return json_w_ok(writer) ? A2UI_OUT_OK : A2UI_OUT_OVERFLOW;
}

static bool open_envelope(core_buf_t *out, json_writer_t *writer, const env_spec_t *spec, size_t start_len) {
    a2ui_out_rc_t check = begin_envelope(out, writer, spec);
    if (check != A2UI_OUT_OK) {
        fail_out(out, start_len, check);
        return false;
    }
    return true;
}

static void emit_fixed_token(json_writer_t *writer, jpull_kind_t kind) {
    if (kind == JP_TRUE) {
        json_w_bool(writer, true);
    } else if (kind == JP_FALSE) {
        json_w_bool(writer, false);
    } else if (kind == JP_NULL) {
        json_w_null(writer);
    }
}

static void emit_scalar_token(json_writer_t *writer, const jpull_tok_t *tok) {
    switch (tok->kind) {
    case JP_KEY: json_w_key(writer, tok->text); break;
    case JP_STRING: json_w_string(writer, tok->text); break;
    case JP_NUMBER: json_w_number_text(writer, tok->text); break;
    default: emit_fixed_token(writer, tok->kind); break;
    }
}

static void emit_token(json_writer_t *writer, const jpull_tok_t *tok) {
    switch (tok->kind) {
    case JP_BEGIN_OBJ: json_w_begin_object(writer); break;
    case JP_END_OBJ: json_w_end_object(writer); break;
    case JP_BEGIN_ARR: json_w_begin_array(writer); break;
    case JP_END_ARR: json_w_end_array(writer); break;
    default: emit_scalar_token(writer, tok); break;
    }
}

static a2ui_out_rc_t step_fragment_token(jpull_t *pull, jpull_tok_t *tok) {
    jpull_kind_t kind = jpull_next(pull, tok);
    if (kind == JP_ERROR) {
        return map_frag_err(tok->err);
    }
    return kind == JP_NEED_MORE ? A2UI_OUT_BAD_JSON : A2UI_OUT_OK;
}

static a2ui_out_rc_t copy_fragment_tokens(jpull_t *pull, json_writer_t *writer, bool require_array) {
    jpull_tok_t tok;
    a2ui_out_rc_t step = step_fragment_token(pull, &tok);
    if (step != A2UI_OUT_OK) {
        return step;
    }
    if (tok.kind == JP_END || (require_array && tok.kind != JP_BEGIN_ARR)) {
        return A2UI_OUT_BAD_JSON;
    }
    while (tok.kind != JP_END && step == A2UI_OUT_OK) {
        emit_token(writer, &tok);
        step = json_w_ok(writer) ? step_fragment_token(pull, &tok) : A2UI_OUT_OVERFLOW;
    }
    return step;
}

static a2ui_out_rc_t write_fragment_tail(
    core_buf_t *out,
    a2ui_out_scratch_t *scratch,
    const frag_spec_t *frag) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = A2UI_MAX_DEPTH;
    limits.skip_overlong = false;
    if (!jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits) ||
        !jpull_feed(&scratch->pull, frag->raw_json, true)) {
        return fail_out(out, frag->start_len, A2UI_OUT_BAD_ARG);
    }
    json_w_key(&scratch->writer, frag->field_key);
    a2ui_out_rc_t copy_rc = copy_fragment_tokens(&scratch->pull, &scratch->writer, frag->require_array);
    if (copy_rc != A2UI_OUT_OK) {
        return fail_out(out, frag->start_len, copy_rc);
    }
    json_w_end_object(&scratch->writer);
    json_w_end_object(&scratch->writer);
    return json_w_done(&scratch->writer) ? finish_line(out, frag->start_len)
                                           : fail_out(out, frag->start_len, A2UI_OUT_OVERFLOW);
}

static a2ui_out_rc_t check_create_surface(core_str_t version, core_str_t surface_id, core_str_t catalog_id) {
    a2ui_out_rc_t check = check_head(version, surface_id);
    return check == A2UI_OUT_OK ? check_str_arg(catalog_id, false) : check;
}

a2ui_out_rc_t a2ui_encode_create_surface(
    core_buf_t *out, core_str_t version, core_str_t surface_id, core_str_t catalog_id) {
    if (out == NULL) {
        return A2UI_OUT_BAD_ARG;
    }
    a2ui_out_rc_t check = check_create_surface(version, surface_id, catalog_id);
    if (check != A2UI_OUT_OK) {
        return check;
    }
    size_t start_len = core_buf_len(out);
    json_writer_t writer;
    env_spec_t spec = {version, core_str_from_cstr("createSurface"), surface_id};
    if (!open_envelope(out, &writer, &spec, start_len)) {
        return A2UI_OUT_OVERFLOW;
    }
    json_w_key(&writer, core_str_from_cstr("catalogId"));
    json_w_string(&writer, catalog_id);
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    return json_w_done(&writer) ? finish_line(out, start_len) : fail_out(out, start_len, A2UI_OUT_OVERFLOW);
}

a2ui_out_rc_t a2ui_encode_update_components(
    core_buf_t *out,
    a2ui_out_scratch_t *scratch,
    const a2ui_update_components_t *msg) {
    if (out == NULL || scratch == NULL || msg == NULL) {
        return A2UI_OUT_BAD_ARG;
    }
    a2ui_out_rc_t check = check_head(msg->version, msg->surface_id);
    check = check == A2UI_OUT_OK ? check_fragment_input(msg->components_json) : check;
    if (check != A2UI_OUT_OK) {
        return check;
    }
    size_t start_len = core_buf_len(out);
    env_spec_t spec = {msg->version, core_str_from_cstr("updateComponents"), msg->surface_id};
    if (!open_envelope(out, &scratch->writer, &spec, start_len)) {
        return A2UI_OUT_OVERFLOW;
    }
    frag_spec_t frag = {core_str_from_cstr("components"), msg->components_json, true, start_len};
    return write_fragment_tail(out, scratch, &frag);
}

static a2ui_out_rc_t check_update_data(const a2ui_update_data_t *msg) {
    a2ui_out_rc_t check = check_head(msg->version, msg->surface_id);
    if (check == A2UI_OUT_OK && msg->has_path) {
        check = check_str_arg(msg->path, true);
    }
    return check == A2UI_OUT_OK ? check_fragment_input(msg->value_json) : check;
}

a2ui_out_rc_t a2ui_encode_update_data_model(
    core_buf_t *out,
    a2ui_out_scratch_t *scratch,
    const a2ui_update_data_t *msg) {
    if (out == NULL || scratch == NULL || msg == NULL) {
        return A2UI_OUT_BAD_ARG;
    }
    a2ui_out_rc_t check = check_update_data(msg);
    if (check != A2UI_OUT_OK) {
        return check;
    }
    size_t start_len = core_buf_len(out);
    env_spec_t spec = {msg->version, core_str_from_cstr("updateDataModel"), msg->surface_id};
    if (!open_envelope(out, &scratch->writer, &spec, start_len)) {
        return A2UI_OUT_OVERFLOW;
    }
    if (msg->has_path) {
        json_w_key(&scratch->writer, core_str_from_cstr("path"));
        json_w_string(&scratch->writer, msg->path);
    }
    frag_spec_t frag = {core_str_from_cstr("value"), msg->value_json, false, start_len};
    return write_fragment_tail(out, scratch, &frag);
}

a2ui_out_rc_t a2ui_encode_delete_surface(
    core_buf_t *out,
    core_str_t version,
    core_str_t surface_id) {
    if (out == NULL) {
        return A2UI_OUT_BAD_ARG;
    }
    a2ui_out_rc_t check = check_head(version, surface_id);
    if (check != A2UI_OUT_OK) {
        return check;
    }
    size_t start_len = core_buf_len(out);
    json_writer_t writer;
    env_spec_t spec = {version, core_str_from_cstr("deleteSurface"), surface_id};
    check = begin_envelope(out, &writer, &spec);
    if (check != A2UI_OUT_OK) {
        return fail_out(out, start_len, check);
    }
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    return json_w_done(&writer) ? finish_line(out, start_len) : fail_out(out, start_len, A2UI_OUT_OVERFLOW);
}
