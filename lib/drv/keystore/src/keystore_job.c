#include <string.h>

#include "lib/drv/keystore/src/keystore_internal.h"

void keystore_job_end(keystore *store, keystore_rc result) {
    keystore_wire_close(store);
    keystore_forget(store->token, sizeof store->token);
    store->token_len = 0;
    store->job.stage = KEYSTORE_IDLE;
    store->job.ended = result;
    store->job.value = NULL;
}

static void ask(keystore *store, keystore_stage stage) {
    keystore_motion opened;
    store->job.stage = stage;
    opened = keystore_wire_open(store);
    if (opened == KEYSTORE_GARBLED) keystore_job_end(store, KEYSTORE_BAD_ANSWER);
    if (opened == KEYSTORE_BROKE) keystore_job_end(store, KEYSTORE_UNREACHABLE);
}

void keystore_job_start(keystore *store, const keystore_job *job) {
    store->job = *job;
    ask(store, job->stage);
}

bool keystore_job_wants_write(const keystore *store) { return store->wire.sending; }

static keystore_rc rc_of_status(uint16_t status) {
    if (status == HTTP_STATUS_FORBIDDEN) return KEYSTORE_REFUSED;
    if (status == HTTP_STATUS_NOT_FOUND) return KEYSTORE_ABSENT;
    return KEYSTORE_BAD_ANSWER;
}

static void after_seal(keystore *store) {
    bool read = store->wire.status == HTTP_STATUS_OK && baoread_end(&store->wire.body) == BAOREAD_OK;
    if (!read) keystore_job_end(store, KEYSTORE_BAD_ANSWER);
    else if (baoread_locked(&store->wire.body)) keystore_job_end(store, KEYSTORE_LOCKED);
    else if (store->job.doubts) keystore_job_end(store, KEYSTORE_BAD_ANSWER);
    else if (store->job.with_keys) ask(store, KEYSTORE_ASK_TOKEN);
    else keystore_job_end(store, KEYSTORE_OK);
}

static bool token_ok(core_str_t token) {
    for (size_t index = 0; index < token.len; index++) {
        unsigned char byte = (unsigned char)token.ptr[index];
        if (byte <= ' ' || byte > '~') return false;
    }
    return token.len > 0 && token.len <= KEYSTORE_TOKEN_MAX;
}

static bool login_refused(uint16_t status) {
    return status == HTTP_STATUS_BAD_REQUEST || status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN;
}

static void after_token(keystore *store) {
    core_str_t token = {NULL, 0};
    if (login_refused(store->wire.status)) {
        keystore_job_end(store, KEYSTORE_REFUSED);
        return;
    }
    if (store->wire.status == HTTP_STATUS_OK && baoread_end(&store->wire.body) == BAOREAD_OK) token = baoread_text(&store->wire.body);
    if (!token_ok(token)) {
        keystore_job_end(store, KEYSTORE_BAD_ANSWER);
        return;
    }
    memcpy(store->token, token.ptr, token.len);
    store->token_len = token.len;
    ask(store, store->job.looks ? KEYSTORE_ASK_VERSION : KEYSTORE_ASK_VALUE);
}

static void next_row(keystore *store, uint32_t version, keystore_held held) {
    store->seen[store->job.row] = (keystore_key){.version = version, .held = held};
    store->job.row++;
    if (store->job.row < store->config.rule_count) ask(store, KEYSTORE_ASK_VERSION);
    else keystore_job_end(store, KEYSTORE_OK);
}

static keystore_rc read_rc(keystore *store) {
    baoread_rc read;
    if (store->wire.status != HTTP_STATUS_OK) return rc_of_status(store->wire.status);
    read = baoread_end(&store->wire.body);
    if (read == BAOREAD_BAD) return KEYSTORE_BAD_ANSWER;
    return read == BAOREAD_OK ? KEYSTORE_OK : KEYSTORE_ABSENT;
}

static bool judged_before(const keystore_key *seen, uint32_t version) {
    return seen->version == version && seen->held != KEYSTORE_KEY_NOT_KNOWN && seen->held != KEYSTORE_KEY_REFUSED;
}

static void after_version(keystore *store) {
    keystore_rc read = read_rc(store);
    const keystore_key *seen = &store->seen[store->job.row];
    uint32_t version = baoread_number(&store->wire.body);
    if (read == KEYSTORE_ABSENT) next_row(store, 0, KEYSTORE_KEY_MISSING);
    else if (read == KEYSTORE_REFUSED) next_row(store, 0, KEYSTORE_KEY_REFUSED);
    else if (read == KEYSTORE_BAD_ANSWER) keystore_job_end(store, read);
    else if (judged_before(seen, version)) next_row(store, version, seen->held);
    else {
        store->job.version = version;
        ask(store, KEYSTORE_ASK_VALUE);
    }
}

static keystore_held held_of(const keystore *store, keystore_rc read) {
    core_str_t value = baoread_text(&store->wire.body);
    if (read == KEYSTORE_REFUSED) return KEYSTORE_KEY_REFUSED;
    if (read == KEYSTORE_OK) {
        return keybook_form_ok(&store->config.rules[store->job.row], value) ? KEYSTORE_KEY_THERE : KEYSTORE_KEY_UNUSABLE;
    }
    if (store->wire.status == HTTP_STATUS_OK && store->wire.body.found != BAOREAD_LACKS) return KEYSTORE_KEY_UNUSABLE;
    return KEYSTORE_KEY_MISSING;
}

static void after_value(keystore *store) {
    keystore_rc read = read_rc(store);
    keystore_held held = held_of(store, read);
    if (read == KEYSTORE_BAD_ANSWER) {
        keystore_job_end(store, read);
        return;
    }
    if (store->job.looks) {
        next_row(store, store->job.version, held);
        return;
    }
    if (read == KEYSTORE_OK && held != KEYSTORE_KEY_THERE) read = KEYSTORE_ABSENT;
    if (read == KEYSTORE_OK) {
        core_buf_put_str(store->job.value, baoread_text(&store->wire.body));
        if (core_buf_overflow(store->job.value)) read = KEYSTORE_BAD_ANSWER;
    }
    keystore_job_end(store, read);
}

static void answered(keystore *store) {
    keystore_stage stage = store->job.stage;
    if (stage != KEYSTORE_ASK_SEAL && store->wire.status == HTTP_STATUS_SERVICE_UNAVAILABLE) {
        store->job.doubts = true;
        ask(store, KEYSTORE_ASK_SEAL);
        return;
    }
    if (stage == KEYSTORE_ASK_SEAL) after_seal(store);
    else if (stage == KEYSTORE_ASK_TOKEN) after_token(store);
    else if (stage == KEYSTORE_ASK_VERSION) after_version(store);
    else after_value(store);
}

bool keystore_job_run(keystore *store) {
    while (store->job.stage != KEYSTORE_IDLE) {
        keystore_motion motion = keystore_wire_step(store);
        if (motion == KEYSTORE_WAITS_READ || motion == KEYSTORE_WAITS_WRITE) return true;
        if (motion == KEYSTORE_ANSWERED) answered(store);
        if (motion == KEYSTORE_BROKE) keystore_job_end(store, KEYSTORE_UNREACHABLE);
        if (motion == KEYSTORE_GARBLED) keystore_job_end(store, KEYSTORE_BAD_ANSWER);
    }
    return false;
}
