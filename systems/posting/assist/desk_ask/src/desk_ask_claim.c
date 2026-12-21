#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static void desk_ask_site_of_channel(const desk_ask_state *state, uint8_t channel, uint16_t *site_id,
                                     uint8_t *flags) {
    if (channel >= 1u && channel <= ASSIST_CHANNELS_MAX && state->sites[channel - 1u].present != 0) {
        *site_id = state->sites[channel - 1u].site_id;
        *flags = state->sites[channel - 1u].flags;
        return;
    }
    *site_id = channel;
    *flags = 0;
}

static bool desk_ask_content_approved(const posting_content_view *content, const desk_job_summary *job) {
    if (content->approved == 0 || content->revision != job->revision) return false;
    return memcmp(content->post_id, job->post_id, ASSIST_ID_BYTES) == 0;
}

static const char *desk_ask_encode_content(const desk_ask_run *run, const desk_job_summary *job,
                                             desk_ask_job_json *spec) {
    desk_ask_content_result built = desk_ask_build_content_json(run->facts.content, job->pub_id,
                                                                run->scratch->blob, sizeof run->scratch->blob);
    if (built.status == DESK_ASK_CONTENT_UNTYPEABLE) {
        desk_ask_format_untypeable(built.untypeable_count, run->scratch->refusal, sizeof run->scratch->refusal);
        return run->scratch->refusal;
    }
    if (built.status == DESK_ASK_CONTENT_TOO_LONG) {
        return "bad_content: field object exceeds 8192 bytes";
    }
    if (built.status != DESK_ASK_CONTENT_OK) return "bad_content";
    spec->text_bytes = built.bytes;
    return sha256_of(run->scratch->blob, built.bytes, spec->text_hash) ? NULL : "bad_content";
}

const char *desk_ask_content_refusal(const desk_ask_run *run, const desk_job_summary *job,
                                     desk_ask_job_json *spec) {
    posting_content_view *content = &run->scratch->content;
    uint8_t check_hash[EDITORIAL_HASH_BYTES];
    if (!posting_content_lookup(run->facts.content, job->pub_id, content)) return "bad_content";
    if (!desk_ask_content_approved(content, job)) return "bad_content";
    if (!posting_content_post_hash(run->facts.content, job->post_id, job->revision, check_hash)) return "bad_content";
    if (memcmp(check_hash, job->approval_hash, ASSIST_HASH_BYTES) != 0) return "bad_content";
    if (content->image_count != 0) {
        return "bad_content: image hash and byte size are not recorded in calendar.event_images_set";
    }
    return desk_ask_encode_content(run, job, spec);
}

static void desk_ask_reply_none(const desk_ask_run *run, const desk_ask_audit_spec *audit) {
    core_str_t body = {NULL, 0};
    if (!desk_ask_build_none_json(run->scratch->json, sizeof run->scratch->json, &body)) {
        desk_ask_refuse(run, NULL, "unavailable", audit);
        return;
    }
    desk_ask_reply_text(run, body, 0, audit);
}

static void desk_ask_refuse_claim(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES],
                                  const char *word, uint8_t reason) {
    desk_ask_audit_spec audit = {.job_id = job_id, .outcome = ASSIST_AUDIT_REFUSED, .reason = reason};
    desk_ask_refuse(run, job_id, word, &audit);
}

static void desk_ask_send_held(const desk_ask_run *run, const desk_job_summary *job, const desk_ask_lease *lease) {
    desk_ask_job_json spec = {.job = job, .lease_seq = lease->lease_seq, .lease_end_utc = lease->lease_end_utc};
    desk_ask_audit_spec audit = {.job_id = job->job_id, .outcome = ASSIST_AUDIT_ALLOWED,
                                 .reason = DESK_ASK_REASON_REPEAT_OK};
    core_str_t body = {NULL, 0};
    const char *refusal;
    desk_ask_site_of_channel(run->facts.state, job->channel, &spec.site_id, &spec.flags);
    refusal = desk_ask_content_refusal(run, job, &spec);
    if (refusal != NULL) {
        desk_ask_refuse_claim(run, job->job_id, refusal, DESK_ASK_REASON_BAD_CONTENT);
        return;
    }
    if (!desk_ask_build_job_json(run->scratch->json, sizeof run->scratch->json, &spec, &body)) {
        desk_ask_refuse_claim(run, job->job_id, "unavailable", DESK_ASK_REASON_UNAVAILABLE);
        return;
    }
    desk_ask_reply_text(run, body, 0, &audit);
}

static void desk_ask_reoffer_held(const desk_ask_run *run, const desk_ask_lease *lease) {
    desk_job_summary job;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_ALLOWED, .reason = DESK_ASK_REASON_OK};
    if (!desk_ask_job_active_for(run, lease->job_id, &job)) {
        desk_ask_reply_none(run, &audit);
        return;
    }
    if (run->now_utc >= lease->lease_end_utc) {
        desk_ask_emit_expired_for(run->out, &job, lease, run->now_utc);
        audit = (desk_ask_audit_spec){.job_id = job.job_id, .outcome = ASSIST_AUDIT_REFUSED,
                                      .reason = DESK_ASK_REASON_LEASE_LOST};
        desk_ask_reply_none(run, &audit);
        return;
    }
    desk_ask_send_held(run, &job, lease);
}

static bool desk_ask_prepare_claim(const desk_ask_run *run, const desk_job_summary *job, desk_ask_job_json *spec,
                                   core_str_t *body) {
    uint32_t mins = desk_ask_effective_lease_minutes(run->facts.state);
    const char *refusal;
    spec->job = job;
    spec->lease_seq = desk_ask_next_lease_seq(run->facts.state, run->facts.jobs);
    if (spec->lease_seq == 0 || !desk_ask_calc_lease_end(run->now_utc, mins, &spec->lease_end_utc)) {
        desk_ask_refuse_claim(run, job->job_id, "unavailable", DESK_ASK_REASON_FULL);
        return false;
    }
    desk_ask_site_of_channel(run->facts.state, job->channel, &spec->site_id, &spec->flags);
    refusal = desk_ask_content_refusal(run, job, spec);
    if (refusal != NULL) { desk_ask_refuse_claim(run, job->job_id, refusal, DESK_ASK_REASON_BAD_CONTENT); return false; }
    if (!desk_ask_build_job_json(run->scratch->json, sizeof run->scratch->json, spec, body)) {
        desk_ask_refuse_claim(run, job->job_id, "unavailable", DESK_ASK_REASON_UNAVAILABLE);
        return false;
    }
    return true;
}

static void desk_ask_claim_new(const desk_ask_run *run, const desk_job_summary *job) {
    desk_ask_job_json spec = {0};
    core_str_t body = {NULL, 0};
    assist_job_claimed claimed;
    desk_ask_audit_spec audit = {.job_id = job->job_id, .outcome = ASSIST_AUDIT_ALLOWED,
                                 .reason = DESK_ASK_REASON_OK};
    if (!desk_ask_prepare_claim(run, job, &spec, &body)) return;
    memset(&claimed, 0, sizeof claimed);
    memcpy(claimed.job_id, job->job_id, ASSIST_ID_BYTES);
    claimed.lease_seq = spec.lease_seq;
    claimed.lease_end_utc = spec.lease_end_utc;
    claimed.worker_id = run->call->ticket.person;
    if (!desk_ask_emit_job_claimed(run->out, &claimed)) return;
    desk_ask_reply_text(run, body, 0, &audit);
    desk_ask_wake_for_lease(run, spec.lease_end_utc);
}

static bool desk_ask_pub_waiting(const desk_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    if (!posting_content_lookup(run->facts.content, pub_id, &run->scratch->content)) return false;
    return run->scratch->content.pub_state == EDITORIAL_PUB_WAITS_PERSON_STATE;
}

static bool desk_ask_first_unclaimed(const desk_ask_run *run, desk_job_summary *out_job) {
    desk_summary_page page = {.items = run->scratch->summaries, .cap = DESK_JOBS_OPEN_CAP};
    (void)desk_jobs_open_list(run->facts.jobs, &page);
    for (size_t idx = 0; idx < page.total && idx < page.cap; idx++) {
        if (page.items[idx].state != DESK_JOB_UNCLAIMED) continue;
        if (desk_ask_find_lease_by_job(run->facts.state, page.items[idx].job_id) != DESK_ASK_NO_SLOT) continue;
        if (desk_ask_pub_waiting(run, page.items[idx].pub_id)) continue;
        *out_job = page.items[idx];
        return true;
    }
    return false;
}

void desk_ask_do_claim(const desk_ask_run *run) {
    uint32_t held_slot;
    desk_job_summary next_job;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
    if (json_type(run->reader->root) != JSON_OBJECT || json_len(run->reader->root) != 0) {
        desk_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    held_slot = desk_ask_find_lease_by_worker(run->facts.state, run->call->ticket.person);
    if (held_slot != DESK_ASK_NO_SLOT) { desk_ask_reoffer_held(run, &run->facts.state->leases[held_slot]); return; }
    if (!desk_ask_first_unclaimed(run, &next_job)) {
        audit = (desk_ask_audit_spec){.outcome = ASSIST_AUDIT_ALLOWED, .reason = DESK_ASK_REASON_OK};
        desk_ask_reply_none(run, &audit);
        return;
    }
    desk_ask_claim_new(run, &next_job);
}
