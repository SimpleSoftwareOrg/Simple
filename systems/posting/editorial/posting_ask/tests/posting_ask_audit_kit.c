#include "posting_ask_audit_kit.h"

#include <string.h>

#include "systems/posting/editorial/posting_view/posting_view.h"

static posting_ask_bench posting_ask_audit_bench;
static posting_ask_access posting_ask_audit_expected_access;
static posts_state posting_ask_audit_snap_posts;
static publications_book posting_ask_audit_snap_pubs;
static drafting_state posting_ask_audit_snap_drafting;
static rules_state posting_ask_audit_snap_rules;
static editorial_posting_answered posting_ask_audit_saved_answer;
static editorial_posting_audited posting_ask_audit_saved_audit;

static const char *const POSTING_ASK_AUDIT_SENTENCES[54] = {
    "",
    "posts list is full",
    "channel must be between 1 and 16",
    "text exceeds 8192 bytes",
    "too many images (max 4)",
    "source event has a cut field and cannot be approved",
    "transition is not allowed for the current post state",
    "request violates an editorial rule",
    "invalid publication request",
    "actor is not allowed to perform this transition",
    "a worker cannot move a publication to due or waits for a person",
    "transition is not allowed from the current publication state",
    "an unknown publication moves only by read-back, escalation, or a person",
    "a live publication cannot leave the live state",
    "a non-retryable failed publication cannot be retried by the system",
    "the system can update a live publication only when confirmed",
    "a manual channel publication cannot enter in-flight",
    "only a manual channel publication moves directly from due to waits for a person",
    "channel is outside 1 to 16",
    "channel does not match the stored publication",
    "publication id does not match post, revision, and channel",
    "publication does not exist",
    "publications list is full",
    "field value is outside catalog bounds",
    "text tail exceeds catalog limit",
    "publication already exists for this post revision and channel",
    "publication mode is outside 1 to 3",
    "attempt count is outside catalog bounds",
    "post id is empty",
    "post revision must be at least 1",
    "Refused: only an active person may use the posting tool.",
    "Refused: you do not have permission for this posting action.",
    "Refused: only a person with the approver right may approve posts.",
    "Refused: this tool is not in the version of the server that runs now.",
    "Failed: the posting tool is not available; nothing was changed.",
    "Refused: invalid argument.",
    "Not found: no post with that id.",
    "Not found: no posts for that event.",
    "Refused: content hash does not match the current text, somebody may have changed it. Call show, read it, and approve with the hash it gives.",
    "Refused: the text is missing or empty. Call edit again with text set to the whole text of the post.",
    "Refused: invalid blob reference.",
    "Refused: text blob is not available or size does not match.",
    "Refused: text blob hash does not match.",
    "Refused: invalid period; give start and end UTC seconds with end not before start.",
    "Refused: at most 64 posts may be approved per call.",
    "Refused: post text contains a restricted term.",
    "Refused: post text contains a forbidden price.",
    "Refused: post text is not valid UTF-8.",
    "Refused: every post in the period must be listed with its current content hash.",
    "Refused: post event start is outside the requested period.",
    "Refused: desk cannot type this post.",
    "Refused: desk field object exceeds 8192 bytes.",
    "Refused: the post cannot go out at this time.",
    "Refused: the post has fewer pictures than its channel needs."
};

static bool posting_ask_audit_tool_known(uint16_t tool) {
    return tool < POSTING_TOOLS || tool == POSTING_TOOL_ALERTS || tool == POSTING_TOOL_WAITING_ALL ||
           tool == POSTING_TOOL_CLEAR || tool == POSTING_TOOL_RESOLVE;
}

static uint8_t posting_ask_audit_action_for(uint16_t tool) {
    return posting_ask_audit_tool_known(tool) ? (uint8_t)tool : POSTING_TOOL_UNKNOWN;
}

static uint8_t posting_ask_audit_audit_outcome(uint8_t outcome) {
    if (outcome == POSTING_OUTCOME_NOT_FOUND) return POSTING_AUDIT_NOT_FOUND;
    if (outcome == POSTING_OUTCOME_INVALID) return POSTING_AUDIT_INVALID;
    return POSTING_AUDIT_REFUSED;
}

static void posting_ask_audit_apply_expected(const editorial_posting_audited *audit) {
    uint32_t slot = posting_ask_audit_expected_access.audit_head % POSTING_ASK_AUDIT_CAP;
    posting_ask_audit_expected_access.audits[slot] = *audit;
    posting_ask_audit_expected_access.audit_head = (slot + 1u) % POSTING_ASK_AUDIT_CAP;
    if (posting_ask_audit_expected_access.audit_count < POSTING_ASK_AUDIT_CAP) {
        posting_ask_audit_expected_access.audit_count += 1u;
    }
    if (posting_ask_audit_expected_access.audit_total < UINT32_MAX) {
        posting_ask_audit_expected_access.audit_total += 1u;
    }
}

void posting_ask_audit_open(ctest_t *test) {
    CHECK(test, posting_ask_bench_open(&posting_ask_audit_bench));
}

void posting_ask_audit_grant_editor(ctest_t *test, uint32_t person, uint8_t role) {
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&posting_ask_audit_bench, person, role), EVTEST_OK);
}

void posting_ask_audit_grant_approver(ctest_t *test, uint32_t person, uint8_t enabled) {
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&posting_ask_audit_bench, person, enabled), EVTEST_OK);
}

void posting_ask_audit_snapshot(void) {
    posting_ask_audit_expected_access = *posting_ask_bench_access();
    posting_ask_audit_snap_posts = *posting_ask_bench_posts();
    posting_ask_audit_snap_pubs = *posting_ask_bench_pubs();
    posting_ask_audit_snap_drafting = *posting_ask_bench_drafting();
    posting_ask_audit_snap_rules = *posting_ask_bench_rules();
}

void posting_ask_audit_state_unchanged(ctest_t *test) {
    CHECK(test, memcmp(posting_ask_bench_access(), &posting_ask_audit_expected_access,
                       sizeof posting_ask_audit_expected_access) == 0);
    CHECK(test, memcmp(posting_ask_bench_posts(), &posting_ask_audit_snap_posts, sizeof posting_ask_audit_snap_posts) == 0);
    CHECK(test, memcmp(posting_ask_bench_pubs(), &posting_ask_audit_snap_pubs, sizeof posting_ask_audit_snap_pubs) == 0);
    CHECK(test, memcmp(posting_ask_bench_drafting(), &posting_ask_audit_snap_drafting,
                       sizeof posting_ask_audit_snap_drafting) == 0);
    CHECK(test, memcmp(posting_ask_bench_rules(), &posting_ask_audit_snap_rules, sizeof posting_ask_audit_snap_rules) == 0);
}

void posting_ask_audit_run(ctest_t *test, const posting_ask_audit_call *call) {
    posting_ask_bench_call bench_call = {.tool = call->tool, .caller = call->caller, .person = call->person,
                                         .args = call->args};
    CHECK_EQ_I64(test, posting_ask_bench_ask(&posting_ask_audit_bench, &bench_call), EVTEST_OK);
    CHECK_EQ_U64(test, posting_ask_bench_count(&posting_ask_audit_bench, EDITORIAL_POSTING_ANSWERED), 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&posting_ask_audit_bench, EDITORIAL_POSTING_AUDITED), 1);
    CHECK(test, posting_ask_bench_answer(&posting_ask_audit_bench, &posting_ask_audit_saved_answer));
    CHECK(test, posting_ask_bench_audit(&posting_ask_audit_bench, &posting_ask_audit_saved_audit));
    posting_ask_audit_apply_expected(&posting_ask_audit_saved_audit);
    posting_ask_audit_state_unchanged(test);
}

const editorial_posting_answered *posting_ask_audit_answer(void) {
    return &posting_ask_audit_saved_answer;
}

const editorial_posting_audited *posting_ask_audit_audit(void) {
    return &posting_ask_audit_saved_audit;
}

posting_ask_bench *posting_ask_audit_bench_ref(void) {
    return &posting_ask_audit_bench;
}

const char *posting_ask_audit_reason_sentence(uint8_t reason) {
    if (reason == POSTING_REASON_UNSEEN_SIGN) return "Refused: the text has a sign that nobody can see.";
    return reason <= POSTING_REASON_TOO_FEW_PICTURES ? POSTING_ASK_AUDIT_SENTENCES[reason] : "Refused: unknown reason.";
}

static void posting_ask_audit_expect_audit(ctest_t *test, const posting_ask_audit_call *call, uint8_t outcome,
                                           uint8_t reason) {
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.action, posting_ask_audit_action_for(call->tool));
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.person, call->person);
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.caller, call->caller);
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.outcome, posting_ask_audit_audit_outcome(outcome));
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.reason, reason);
}

static void posting_ask_audit_expect_no_wanted(ctest_t *test, uint16_t tool) {
    uint32_t outputs = evtest_output_count(&posting_ask_audit_bench.kit.bench);
    uint32_t handoffs = 0;
    for (uint32_t idx = 0; idx < outputs; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        CHECK(test, evtest_output(&posting_ask_audit_bench.kit.bench, idx, &head, &payload));
        if (head.kind == EDITORIAL_POSTING_EDIT_BLOB && tool == POSTING_TOOL_EDIT) handoffs += 1u;
        else CHECK(test, head.kind == EDITORIAL_POSTING_ANSWERED || head.kind == EDITORIAL_POSTING_AUDITED);
    }
    CHECK(test, handoffs <= 1u);
    CHECK_EQ_U64(test, outputs, 2u + handoffs);
}

void posting_ask_audit_refused(ctest_t *test, const posting_ask_audit_call *call, uint8_t outcome, uint8_t reason) {
    posting_ask_audit_run(test, call);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.outcome, outcome);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.reason, reason);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.action, posting_ask_audit_action_for(call->tool));
    posting_ask_audit_expect_audit(test, call, outcome, reason);
    posting_ask_audit_expect_no_wanted(test, call->tool);
    CHECK_EQ_STR(test, posting_view_reason_text(reason), posting_ask_audit_reason_sentence(reason));
}

void posting_ask_audit_ok(ctest_t *test, const posting_ask_audit_call *call) {
    posting_ask_audit_run(test, call);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.reason, POSTING_REASON_OK);
    CHECK_EQ_U64(test, posting_ask_audit_saved_answer.action, posting_ask_audit_action_for(call->tool));
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.outcome, POSTING_AUDIT_ALLOWED);
    CHECK_EQ_U64(test, posting_ask_audit_saved_audit.reason, POSTING_REASON_OK);
    CHECK_EQ_STR(test, posting_view_reason_text(POSTING_REASON_OK), posting_ask_audit_reason_sentence(POSTING_REASON_OK));
}

void posting_ask_audit_id_hex(uint8_t tag, uint32_t num, char out[33]) {
    uint8_t item[EDITORIAL_ID_BYTES];
    posting_ask_bench_id(item, tag, num);
    posting_ask_bench_hex(item, EDITORIAL_ID_BYTES, out);
}

void posting_ask_audit_hash_hex(const uint8_t hash[EDITORIAL_HASH_BYTES], char out[65]) {
    posting_ask_bench_hex(hash, EDITORIAL_HASH_BYTES, out);
}

void posting_ask_audit_put_blob(const void *data, uint32_t len, uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_put_blob(&posting_ask_audit_bench, data, len, out_hash);
}

void posting_ask_audit_corrupt_blob(uint32_t slot, unsigned char byte) {
    posting_ask_bench_corrupt_blob(&posting_ask_audit_bench, slot, byte);
}

void posting_ask_audit_hide_blobs(bool hide) {
    posting_ask_audit_bench.hide_blobs = hide;
}
