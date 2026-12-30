#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/https/src/https_internal.h"

typedef struct https_lookup {
    const secrets *store;
    core_str_t host;
    https_filled *filled;
    https *driver;
    bool captures;
} https_lookup;

enum {
    PATH_AT = 0,
    AUTH_AT = PATH_AT + HTTPS_PATH_REGION,
    BODY_AT = AUTH_AT + HTTPS_AUTH_REGION,
    FIRST_HEADER_AT = BODY_AT + HTTPS_BODY_REGION,
    SECOND_HEADER_AT = FIRST_HEADER_AT + HTTPS_HEADER_REGION,
    THIRD_HEADER_AT = SECOND_HEADER_AT + HTTPS_HEADER_REGION,
    FOURTH_HEADER_AT = THIRD_HEADER_AT + HTTPS_HEADER_REGION
};

static const uint32_t REGION_START[HTTPS_FILL_OUTPUTS] = {
    PATH_AT, AUTH_AT, BODY_AT, FIRST_HEADER_AT, SECOND_HEADER_AT, THIRD_HEADER_AT, FOURTH_HEADER_AT};
static const uint32_t REGION_BYTES[HTTPS_FILL_OUTPUTS] = {
    HTTPS_PATH_REGION, HTTPS_AUTH_REGION, HTTPS_BODY_REGION,
    HTTPS_HEADER_REGION, HTTPS_HEADER_REGION, HTTPS_HEADER_REGION, HTTPS_HEADER_REGION};
static const uint32_t OUTPUT_MOST[HTTPS_OUTPUTS] = {CRED_PATH_MAX, CRED_AUTHORIZATION_MAX, CRED_BODY_MAX};

void https_name_asked(https_filled *filled, core_str_t name) {
    filled->name_len = name.ptr != NULL ? core_at_most_u8(name.len, SECRETS_NAME_MAX) : 0u;
    if (name.ptr != NULL) memcpy(filled->name, name.ptr, filled->name_len);
}

static core_str_t lookup_held(const void *context, core_str_t name, bool taken) {
    const https_lookup *lookup = context;
    https_filled *filled = lookup->filled;
    https_name_asked(filled, name);
    if (taken) return secrets_taken_for_host(lookup->store, name, lookup->host);
    return secrets_for_host(lookup->store, name, lookup->host);
}

static core_str_t checked_value(const https_lookup *lookup, core_str_t name) {
    https *driver = lookup->driver;
    secrets_held key = {.name = name};
    if (https_store_serves(driver, name)) {
        const keystore_ask ask = {.name = name, .host = lookup->host};
        https_name_asked(lookup->filled, name);
        return https_store_value(driver, &ask, lookup->filled);
    }
    key.value = lookup_held(lookup, name, false);
    if (key.value.ptr == NULL || driver->config.keystore == NULL) return key.value;
    return https_store_apart(driver, &key, lookup->filled) ? key.value : (core_str_t){NULL, 0};
}

static core_str_t lookup_checked(const void *context, core_str_t name, bool taken) {
    const https_lookup *lookup = context;
    core_str_t value = taken ? lookup_held(context, name, true) : checked_value(lookup, name);
    if (!taken && lookup->captures && value.ptr != NULL && !https_store_serves(lookup->driver, name)) {
        https_used_add(lookup->driver, value);
    }
    return value;
}

static core_str_t lookup_identity(const void *context, core_str_t name) {
    const https_lookup *lookup = context;
    https *driver = lookup->driver;
    core_str_t value = checked_value(lookup, name);
    if (value.ptr != NULL && driver->identity_count < HTTPS_IDENTITIES) {
        driver->identities[driver->identity_count] = value;
        driver->identity_count++;
    }
    return value;
}

static void add_forms(cred_index *index, const https_output *output) {
    core_str_t value = core_buf_str(&output->buf);
    for (uint8_t span = 0; span < output->filled.spans && span < CRED_SEGMENTS; span++) {
        uint32_t start = output->filled.span_start[span];
        uint32_t bytes = output->filled.span_bytes[span];
        if ((output->forms & (1u << span)) == 0 || start > value.len || bytes > value.len - start) continue;
        cred_index_add(index, (core_str_t){.ptr = value.ptr + start, .len = bytes});
    }
}

cred_rc https_fill_one(https_fill_job *job, core_str_t template_bytes, size_t output) {
    https_output into;
    cred_rc filled_rc;
    if (output >= HTTPS_FILL_OUTPUTS) return CRED_MALFORMED;
    memset(&into, 0, sizeof into);
    if (!core_buf_init(&into.buf, (char *)job->driver->work + REGION_START[output], REGION_BYTES[output])) {
        return CRED_MALFORMED;
    }
    into.filled.out = &into.buf;
    into.filled.most = job->most;
    filled_rc = cred_fill_forms(template_bytes, job->source, &into.filled, &into.forms);
    if (filled_rc == CRED_OK) add_forms(&job->driver->index, &into);
    job->filled->outputs[output] = core_buf_str(&into.buf);
    https_wipe(&into, sizeof into);
    return filled_rc;
}

cred_rc https_fill_chunk(https_fill_job *job, core_str_t template_bytes) {
    return https_fill_one(job, template_bytes, job->filled->failed);
}

static bool is_identity(const https *driver, core_str_t value) {
    for (uint8_t index = 0; index < driver->identity_count && index < HTTPS_IDENTITIES; index++) {
        if (driver->identities[index].ptr == value.ptr && driver->identities[index].len == value.len) return true;
    }
    return false;
}

static bool digits_only(core_str_t value) {
    for (size_t index = 0; index < value.len; index++) {
        uint8_t byte = (uint8_t)value.ptr[index];
        if (byte < (uint8_t)'0' || byte > (uint8_t)'9') return false;
    }
    return value.len > 0;
}

static bool is_identifier(const https_config *config, const secrets_held *held) {
    if (!digits_only(held->value)) return false;
    for (uint16_t index = 0; index < config->identifier_count; index++) {
        if (core_str_eq(held->name, core_str_from_cstr(config->identifiers[index]))) return true;
    }
    return false;
}

static bool is_secret(const https *driver, const secrets_held *held) {
    return !is_identity(driver, held->value) && !is_identifier(&driver->config, held);
}

static void add_fetched(https *driver, bool captures) {
    for (uint8_t position = 0; position < driver->fetched_count; position++) {
        const secrets_held held = https_store_held_at(driver, position);
        if (!is_secret(driver, &held)) continue;
        cred_index_add(&driver->index, held.value);
        if (captures) https_used_add(driver, held.value);
    }
}

static void add_held(https *driver, core_str_t host) {
    for (uint16_t position = 0; position < UINT16_MAX; position++) {
        secrets_held held = secrets_held_at(driver->config.secrets, host, position);
        if (held.value.ptr == NULL || held.value.len == 0) return;
        if (is_secret(driver, &held)) cred_index_add(&driver->index, held.value);
    }
}

static void forget_identities(https *driver) {
    https_wipe(driver->identities, sizeof driver->identities);
    driver->identity_count = 0;
}

static core_str_t template_of(const https_request *request, uint8_t output) {
    if (output == HTTPS_OUT_PATH) return request->path;
    return output == HTTPS_OUT_AUTH ? request->auth : request->body;
}

static cred_rc fill_output(https_fill_job *job, const https_request *request) {
    uint8_t output = job->filled->failed;
    job->most = OUTPUT_MOST[output];
    if (output == HTTPS_OUT_PATH && request->mode == HTTPS_REQUEST_BLOBS) {
        return https_fill_path_blobs(job, request, template_of(request, output));
    }
    if (output == HTTPS_OUT_BODY && request->mode == HTTPS_REQUEST_BLOBS) return https_fill_body_blobs(job, request);
    return https_fill_one(job, template_of(request, output), output);
}

static cred_rc fill_outputs(https_fill_job *job, const https_request *request) {
    https_filled *filled = job->filled;
    for (filled->failed = 0; filled->failed < HTTPS_OUTPUTS; filled->failed++) {
        cred_rc filled_rc = fill_output(job, request);
        if (filled_rc != CRED_OK || filled->blob_rc != HTTPS_BLOB_OK) return filled_rc;
    }
    return https_headers_fill(job, request, filled);
}

static cred_rc fill_all(https *driver, const https_request *request, https_filled *filled) {
    https_lookup lookup = {.store = driver->config.secrets, .host = request->host, .filled = filled, .driver = driver,
                           .captures = request->capture.len > 0};
    const bool checks = lookup.captures || driver->config.keystore != NULL;
    cred_source source = {.lookup = checks ? lookup_checked : lookup_held, .context = &lookup, .identity = lookup_identity};
    https_fill_job job = {.driver = driver, .source = &source, .filled = filled};
    cred_rc filled_rc;
    memset(filled, 0, sizeof *filled);
    filled_rc = fill_outputs(&job, request);
    if (filled_rc != CRED_OK || filled->blob_rc != HTTPS_BLOB_OK || filled->header_rc != HTTPS_HEADER_OK) return filled_rc;
    add_held(driver, request->host);
    if (driver->fetched_count > 0) add_fetched(driver, lookup.captures);
    cred_index_seal(&driver->index);
    return CRED_OK;
}

cred_rc https_fill(https *driver, const https_request *request, https_filled *filled) {
    cred_rc filled_rc = fill_all(driver, request, filled);
    forget_identities(driver);
    if (driver->config.keystore != NULL) https_store_wipe(driver);
    return filled_rc;
}

bool https_index_finds(const https *driver, core_str_t text) {
    return cred_index_finds(&driver->index, text);
}

static bool number_finds(const https *driver, uint64_t number) {
    char storage[HTTPS_DECIMAL_BYTES];
    core_buf_t decimal;
    bool found;
    CORE_BUF_START(&decimal, storage);
    core_buf_put_u64(&decimal, number);
    found = https_index_finds(driver, core_buf_str(&decimal));
    https_wipe(storage, sizeof storage);
    return found;
}

bool https_plain_finds(const https *driver, const cred_captured *captured) {
    for (uint8_t index = 0; index < captured->plain_count && index < CRED_PLAIN_MAX; index++) {
        uint8_t state = captured->plain_state[index];
        if (state != CRED_PLAIN_GIVEN && state != CRED_PLAIN_CUT) continue;
        if (captured->plain_text[index].len > 0 && https_index_finds(driver, captured->plain_text[index])) return true;
        if (state == CRED_PLAIN_GIVEN && number_finds(driver, captured->plain_number[index])) return true;
    }
    return false;
}
