#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

enum { CBIND_IMAGE_MASK_MAX = (1u << WORK_CONTENT_IMAGES_MAX) - 1u };

static bool cbind_images_valid(const unsigned char *tail, uint8_t count) {
    work_club_image_ref ref;
    for (uint8_t idx = 0u; idx < count; idx++) {
        memcpy(&ref, tail + (size_t)idx * WORK_CLUB_IMAGE_REF_BYTES, sizeof ref);
        if (ref.byte_len > WORK_CONTENT_IMAGE_BYTES_MAX) return false;
        if (!cbind_all_zero(ref.reserved, sizeof ref.reserved)) return false;
    }
    return true;
}

static bool cbind_job_ids_ok(const work_club_job_content *event) {
    if (event->lease_seq == 0u || event->lease_seq > (uint64_t)INT64_MAX || event->site_id == 0u) return false;
    return !cbind_all_zero(event->job_id, WORK_CONTENT_ID_BYTES) &&
           !cbind_all_zero(event->pub_id, WORK_CONTENT_ID_BYTES);
}

static bool cbind_job_bounds_ok(const work_club_job_content *event) {
    return event->image_count <= WORK_CONTENT_IMAGES_MAX &&
           event->flags <= WORK_RUN_FLAG_MASK && cbind_job_ids_ok(event);
}

bool cbind_job_content_ok(const work_club_job_content *event, ev_bytes tail) {
    if (event == NULL || event->committed > 1u || event->has_text_blob > 1u) return false;
    if (!cbind_job_bounds_ok(event)) return false;
    if (tail.len != (uint32_t)event->image_count * WORK_CLUB_IMAGE_REF_BYTES) return false;
    return event->image_count == 0u || (tail.bytes != NULL && cbind_images_valid(tail.bytes, event->image_count));
}

static uint8_t cbind_text_precheck(const work_club_job_content *event) {
    if (event->has_text_blob == 0u) return WORK_FAIL_NONE;
    if (cbind_all_zero(event->text_blob_hash, WORK_CONTENT_HASH_BYTES) || event->text_bytes == 0u) {
        return WORK_FAIL_BAD_CONTENT;
    }
    return event->text_bytes > WORK_CONTENT_TEXT_MAX ? WORK_FAIL_BLOB_TOO_LARGE : WORK_FAIL_NONE;
}

uint8_t cbind_job_precheck(const work_club_job_content *event, const work_club_image_ref *images, uint8_t *out_slot) {
    uint8_t text_err;
    *out_slot = 0u;
    if (event->has_text_blob == 0u && event->image_count == 0u) return WORK_FAIL_BAD_CONTENT;
    text_err = cbind_text_precheck(event);
    if (text_err != WORK_FAIL_NONE) return text_err;
    for (uint8_t idx = 0u; idx < event->image_count; idx++) {
        *out_slot = core_at_most_u8((uint32_t)idx + 1u, WORK_CONTENT_IMAGES_MAX);
        if (cbind_all_zero(images[idx].blob_hash, WORK_CONTENT_HASH_BYTES) || images[idx].byte_len == 0u) {
            return WORK_FAIL_BAD_CONTENT;
        }
        if (images[idx].byte_len > WORK_CONTENT_BLOB_BYTES_MAX) return WORK_FAIL_BLOB_TOO_LARGE;
    }
    *out_slot = 0u;
    return WORK_FAIL_NONE;
}

bool cbind_expected_blob(const content_bind_state *state, uint8_t slot, uint8_t out_hash[32], uint32_t *out_bytes) {
    if (state == NULL || state->has_job == 0u || out_hash == NULL || out_bytes == NULL) return false;
    if (slot == 0u) {
        if (state->job.has_text_blob == 0u) return false;
        memcpy(out_hash, state->job.text_blob_hash, WORK_CONTENT_HASH_BYTES);
        *out_bytes = state->job.text_bytes;
        return true;
    }
    if (slot <= state->job.image_count) {
        const work_club_image_ref *ref = &state->job.images[slot - 1u];
        memcpy(out_hash, ref->blob_hash, WORK_CONTENT_HASH_BYTES);
        *out_bytes = ref->byte_len;
        return true;
    }
    return false;
}

void cbind_fill_image_hashes(const cbind_job *job, uint8_t out_hashes[WORK_CONTENT_IMAGE_HASHES_BYTES]) {
    memset(out_hashes, 0, WORK_CONTENT_IMAGE_HASHES_BYTES);
    for (uint8_t idx = 0u; idx < job->image_count && idx < WORK_CONTENT_IMAGES_MAX; idx++) {
        memcpy(out_hashes + (size_t)idx * WORK_CONTENT_HASH_BYTES, job->images[idx].blob_hash, WORK_CONTENT_HASH_BYTES);
    }
}

void content_bind_state_on_config_set(content_bind_state *state, const ev_head *head, const work_club_config_set *event,
                               ev_bytes tail) {
    cbind_config *cfg = &state->config;
    (void)head;
    if (!cbind_config_valid(event, tail)) return;
    memset(cfg, 0, sizeof *cfg);
    cfg->host_bytes = event->host_bytes;
    cfg->path_bytes = event->path_bytes;
    cfg->secret_name_bytes = event->secret_name_bytes;
    cfg->budget_ms = event->budget_ms;
    memcpy(cfg->host, tail.bytes, event->host_bytes);
    if (event->path_bytes > 0u) memcpy(cfg->path, tail.bytes + event->host_bytes, event->path_bytes);
    if (event->secret_name_bytes > 0u) {
        memcpy(cfg->secret_name, tail.bytes + event->host_bytes + event->path_bytes, event->secret_name_bytes);
    }
    cfg->configured = 1u;
}

void content_bind_state_on_locked(content_bind_state *state, const ev_head *head, const work_guest_console_locked *event) {
    (void)head;
    (void)event;
    state->console_locked = 1u;
}

void content_bind_state_on_unlocked(content_bind_state *state, const ev_head *head, const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->console_locked = 0u;
}

void content_bind_state_on_monitor_up(content_bind_state *state, const ev_head *head, const guest_monitor_up *event) {
    (void)head;
    (void)event;
    state->monitor_down = 0u;
}

void content_bind_state_on_monitor_down(content_bind_state *state, const ev_head *head, const guest_monitor_down *event) {
    (void)head;
    (void)event;
    state->monitor_down = 1u;
}

static void cbind_copy_job(cbind_job *dst, const work_club_job_content *event, ev_bytes tail) {
    memset(dst, 0, sizeof *dst);
    memcpy(dst->job_id, event->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(dst->pub_id, event->pub_id, WORK_CONTENT_ID_BYTES);
    memcpy(dst->playbook_hash, event->playbook_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(dst->content_hash, event->content_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(dst->text_blob_hash, event->text_blob_hash, WORK_CONTENT_HASH_BYTES);
    dst->lease_seq = event->lease_seq;
    dst->text_bytes = event->text_bytes;
    dst->site_id = event->site_id;
    dst->flags = event->flags;
    dst->has_text_blob = event->has_text_blob;
    dst->image_count = event->image_count;
    for (uint8_t idx = 0u; idx < event->image_count; idx++) {
        memcpy(&dst->images[idx], tail.bytes + (size_t)idx * WORK_CLUB_IMAGE_REF_BYTES, WORK_CLUB_IMAGE_REF_BYTES);
    }
}

void content_bind_state_on_job_content(content_bind_state *state, const ev_head *head, const work_club_job_content *event,
                                ev_bytes tail) {
    uint8_t bad_slot = 0u;
    (void)head;
    if (event->committed == 0u || state->has_job != 0u || !cbind_job_content_ok(event, tail)) return;
    cbind_copy_job(&state->job, event, tail);
    if (cbind_job_precheck(event, state->job.images, &bad_slot) != WORK_FAIL_NONE) {
        memset(&state->job, 0, sizeof state->job);
        return;
    }
    state->stored_text_valid = 0u;
    state->stored_image_mask = 0u;
    state->has_job = 1u;
    state->phase = CBIND_PHASE_FETCHING;
    state->fetch_slot = event->has_text_blob != 0u ? 0u : 1u;
    state->fetch_fresh = 1u;
    state->call_in_flight = 0u;
    state->active_go_seq = 0u;
}

static bool cbind_answered_ok(const content_bind_state *state, const outcall_answered_headers *event) {
    return state != NULL && state->has_job != 0u && state->call_in_flight != 0u &&
           event->go_seq == state->active_go_seq && event->outcome == OUTCALL_OUTCOME_OK &&
           event->status == HTTP_STATUS_OK && event->in_blob != 0u;
}

static void cbind_store_text_envelope(content_bind_state *state, const outcall_answered_headers *event) {
    if (state->job.has_text_blob == 0u) return;
    memcpy(state->stored_text_hash, state->job.text_blob_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(state->stored_text_envelope, event->blob_hash, WORK_CONTENT_HASH_BYTES);
    state->stored_text_valid = 1u;
}

static void cbind_store_image_envelope(content_bind_state *state, const outcall_answered_headers *event) {
    if (state->fetch_slot == 0u || state->fetch_slot > state->job.image_count || state->fetch_slot > WORK_CONTENT_IMAGES_MAX) return;
    uint8_t slot = core_at_most_u8((uint32_t)state->fetch_slot - 1u, WORK_CONTENT_IMAGES_MAX - 1u);
    memcpy(state->stored_image_hash[slot], state->job.images[slot].blob_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(state->stored_image_envelope[slot], event->blob_hash, WORK_CONTENT_HASH_BYTES);
    state->stored_image_mask |= core_at_most_u8(1u << (uint32_t)slot, CBIND_IMAGE_MASK_MAX);
}

void content_bind_state_on_answered(content_bind_state *state, const ev_head *head, const outcall_answered_headers *event) {
    (void)head;
    if (!cbind_answered_ok(state, event)) return;
    if (state->fetch_slot == 0u) cbind_store_text_envelope(state, event);
    else cbind_store_image_envelope(state, event);
}

void content_bind_state_on_answered_old(content_bind_state *state, const ev_head *head, const outcall_answered *event) {
    outcall_answered_headers converted;
    if (event == NULL) return;
    memcpy(&converted, event, sizeof converted);
    content_bind_state_on_answered(state, head, &converted);
}

bool cbind_stored_text_envelope(const content_bind_state *state, const uint8_t target_hash[WORK_CONTENT_HASH_BYTES],
                                uint8_t out_hash[WORK_CONTENT_HASH_BYTES]) {
    if (state == NULL || target_hash == NULL || out_hash == NULL || state->stored_text_valid == 0u) return false;
    if (memcmp(state->stored_text_hash, target_hash, WORK_CONTENT_HASH_BYTES) != 0) return false;
    memcpy(out_hash, state->stored_text_envelope, WORK_CONTENT_HASH_BYTES);
    return true;
}

bool cbind_stored_image_envelope(const content_bind_state *state, uint8_t slot,
                                 const uint8_t target_hash[WORK_CONTENT_HASH_BYTES],
                                 uint8_t out_hash[WORK_CONTENT_HASH_BYTES]) {
    if (state == NULL || target_hash == NULL || out_hash == NULL || slot >= WORK_CONTENT_IMAGES_MAX) return false;
    if ((state->stored_image_mask & core_at_most_u8(1u << (uint32_t)slot, CBIND_IMAGE_MASK_MAX)) == 0u) return false;
    if (memcmp(state->stored_image_hash[slot], target_hash, WORK_CONTENT_HASH_BYTES) != 0) return false;
    memcpy(out_hash, state->stored_image_envelope[slot], WORK_CONTENT_HASH_BYTES);
    return true;
}

void content_bind_state_on_want(content_bind_state *state, const ev_head *head, const outcall_want *event) {
    (void)head;
    if (event->service != CBIND_SERVICE || event->operation != CBIND_OP_BLOB) return;
    state->call_in_flight = 1u;
    state->active_call = event->call;
    state->next_call = event->call == UINT32_MAX ? 1u : event->call + 1u;
}

void content_bind_state_on_go(content_bind_state *state, const ev_head *head, const outcall_go *event) {
    if (event->service != CBIND_SERVICE || event->operation != CBIND_OP_BLOB) return;
    state->active_go_seq = head->seq;
    state->active_call = event->call;
    state->call_in_flight = 1u;
}

static void cbind_clear_stored(content_bind_state *state) {
    memset(state->stored_text_hash, 0, WORK_CONTENT_HASH_BYTES);
    memset(state->stored_text_envelope, 0, WORK_CONTENT_HASH_BYTES);
    for (size_t index = 0u; index < WORK_CONTENT_IMAGES_MAX; index++) {
        memset(state->stored_image_hash[index], 0, WORK_CONTENT_HASH_BYTES);
        memset(state->stored_image_envelope[index], 0, WORK_CONTENT_HASH_BYTES);
    }
    state->stored_text_valid = 0u;
    state->stored_image_mask = 0u;
}

void content_bind_state_on_result(content_bind_state *state, const ev_head *head, const outcall_result *event) {
    (void)head;
    if (state->active_go_seq != 0u && event->go_seq == state->active_go_seq) state->active_go_seq = 0u;
}

void content_bind_state_on_done(content_bind_state *state, const ev_head *head, const outcall_done *event) {
    cbind_done_arg arg;
    (void)head;
    if (state->has_job == 0u || state->call_in_flight == 0u) return;
    if (event->service != CBIND_SERVICE || event->operation != CBIND_OP_BLOB || event->call != state->active_call) return;
    state->call_in_flight = 0u;
    state->active_go_seq = 0u;
    memcpy(&arg, event->done_arg, sizeof arg);
    if (event->outcome != OUTCALL_OUTCOME_OK || arg.verdict != CBIND_VERDICT_OK) return;
    if (state->fetch_slot < state->job.image_count) {
        state->fetch_slot = core_at_most_u8((uint32_t)state->fetch_slot + 1u, WORK_CONTENT_IMAGES_MAX);
        state->fetch_fresh = 1u;
    }
}

void content_bind_state_on_content_failed(content_bind_state *state, const ev_head *head, const work_content_failed *event) {
    (void)head;
    (void)event;
    memset(&state->job, 0, sizeof state->job);
    cbind_clear_stored(state);
    state->has_job = 0u;
    state->phase = CBIND_PHASE_IDLE;
    state->fetch_slot = 0u;
    state->fetch_fresh = 0u;
    state->call_in_flight = 0u;
    state->active_go_seq = 0u;
}

void content_bind_state_on_stage_want(content_bind_state *state, const ev_head *head, const work_media_stage_wanted *event) {
    (void)head;
    (void)event;
    if (state->has_job == 0u) return;
    state->phase = CBIND_PHASE_STAGING;
    state->fetch_fresh = 0u;
}

void content_bind_state_on_media_staged(content_bind_state *state, const ev_head *head, const work_media_staged *event) {
    (void)state;
    (void)head;
    (void)event;
}

void content_bind_state_on_run_wanted(content_bind_state *state, const ev_head *head, const work_run_wanted *event) {
    (void)head;
    if (state->has_job == 0u || memcmp(state->job.job_id, event->job_id, WORK_CONTENT_ID_BYTES) != 0) return;
    memset(&state->job, 0, sizeof state->job);
    state->has_job = 0u;
    state->phase = CBIND_PHASE_IDLE;
    state->fetch_slot = 0u;
    state->fetch_fresh = 0u;
    state->call_in_flight = 0u;
    state->active_go_seq = 0u;
}

void content_bind_state_on_wake(content_bind_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_seconds = clockwake_fold(state->wake_seconds, event);
}

void content_bind_state_on_started(content_bind_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(&state->job, 0, sizeof state->job);
    state->has_job = 0u;
    state->phase = CBIND_PHASE_IDLE;
    state->fetch_slot = 0u;
    state->fetch_fresh = 0u;
    state->call_in_flight = 0u;
    state->active_go_seq = 0u;
    state->console_locked = 1u;
    state->monitor_down = 1u;
    state->wake_seconds = 0u;
}

uint8_t cbind_phase(const content_bind_state *state) {
    return state == NULL ? CBIND_PHASE_IDLE : state->phase;
}

bool cbind_has_job(const content_bind_state *state) {
    return state != NULL && state->has_job != 0u;
}

uint8_t cbind_fetch_slot(const content_bind_state *state) {
    return state == NULL ? 0u : state->fetch_slot;
}
