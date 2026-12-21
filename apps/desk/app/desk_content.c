#include <string.h>

#include "apps/desk/app/desk_app.h"

static uint32_t desk_content_u32_of(size_t value) {
    uint32_t out = 0u;
    size_t clamped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

static bool desk_content_state_of(desk_app *app, const content_bind_state **out_state) {
    uint32_t state_bytes = 0u;
    const content_bind_state *state = desk_app_selector_state(app, app->sel_content_bind, &state_bytes);
    if (state == NULL || state_bytes != sizeof *state) return false;
    *out_state = state;
    return true;
}

static bool desk_content_envelope_hash(const desk_content_query *query, const content_bind_state *state,
                                       uint8_t out_hash[WORK_CONTENT_HASH_BYTES]) {
    if (query->is_text != 0u) return cbind_stored_text_envelope(state, query->target_hash, out_hash);
    return cbind_stored_image_envelope(state, query->slot, query->target_hash, out_hash);
}

static bool desk_content_decode_args_ok(desk_app *app, const desk_content_query *query,
                                        const unsigned char **out_ptr, uint32_t *out_bytes) {
    return app != NULL && query != NULL && out_ptr != NULL && out_bytes != NULL;
}

static void desk_content_work_of(desk_app *app, const desk_content_query *query,
                                 unsigned char **out_work, size_t *out_bytes) {
    if (query->is_text != 0u) {
        *out_work = app->memory->content_work;
        *out_bytes = sizeof app->memory->content_work;
        return;
    }
    *out_work = app->memory->content_image_work;
    *out_bytes = sizeof app->memory->content_image_work;
}

static bool desk_content_parsed_ok(const cbind_reply_parsed *parsed) {
    return parsed->is_error == 0u && parsed->text.ptr != NULL && parsed->text.len <= UINT32_MAX;
}

bool desk_content_decode(desk_app *app, const desk_content_query *query,
                         const unsigned char **out_ptr, uint32_t *out_bytes) {
    const content_bind_state *state = NULL;
    uint8_t envelope_hash[WORK_CONTENT_HASH_BYTES];
    uint32_t envelope_bytes = 0u;
    const unsigned char *envelope_ptr;
    unsigned char *work;
    size_t work_bytes;
    cbind_reply_parsed parsed;
    if (!desk_content_decode_args_ok(app, query, out_ptr, out_bytes)) return false;
    if (!desk_content_state_of(app, &state) || !desk_content_envelope_hash(query, state, envelope_hash)) return false;
    envelope_ptr = blobs_window(&app->blobs_drv, envelope_hash, &envelope_bytes);
    if (envelope_ptr == NULL) return false;
    desk_content_work_of(app, query, &work, &work_bytes);
    if (!cbind_parse_reply((core_str_t){(const char *)envelope_ptr, envelope_bytes}, work, work_bytes, &parsed) ||
        !desk_content_parsed_ok(&parsed)) return false;
    *out_ptr = (const unsigned char *)parsed.text.ptr;
    *out_bytes = desk_content_u32_of(parsed.text.len);
    return true;
}

bool desk_content_decode_image(desk_app *app, uint8_t slot_idx, const work_club_image_ref *ref) {
    const content_bind_state *state = NULL;
    const unsigned char *decoded_ptr = NULL;
    uint32_t decoded_bytes = 0u;
    desk_content_query query;
    if (app == NULL || ref == NULL || !desk_content_state_of(app, &state)) return false;
    query = (desk_content_query){state, ref->blob_hash, slot_idx, 0u, {0, 0}};
    if (!desk_content_decode(app, &query, &decoded_ptr, &decoded_bytes)) return false;
    return decoded_ptr == app->memory->content_image_work && decoded_bytes == ref->byte_len;
}

bool desk_app_resolve_blob_source(desk_app *app, const desk_app_mon_req *req,
                                  const unsigned char **out_ptr, uint32_t *out_bytes) {
    const content_bind_state *state = NULL;
    desk_content_query query;
    *out_ptr = blobs_window(&app->blobs_drv, req->blob_hash, out_bytes);
    if (*out_ptr != NULL) return true;
    if (!desk_content_state_of(app, &state)) return false;
    query = (desk_content_query){state, req->blob_hash, 0u, 1u, {0, 0}};
    return desk_content_decode(app, &query, out_ptr, out_bytes);
}
