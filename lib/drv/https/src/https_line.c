#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/https/src/https_internal.h"

static const char *const OUTPUT_NAMES[HTTPS_OUTPUTS] = {"path", "authorization", "body"};

static void *(*const volatile wipe_with)(void *, int, size_t) = memset;

void https_wipe(void *bytes, size_t len) {
    if (bytes != NULL && len > 0) (void)wipe_with(bytes, 0, len);
}

static const char *cred_code_name(cred_rc code) {
    switch (code) {
    case CRED_OK: return "ok";
    case CRED_MALFORMED: return "malformed";
    case CRED_NO_SECRET: return "no secret";
    case CRED_TOO_LONG: return "too long";
    case CRED_NOT_FOUND: return "not found";
    case CRED_TWICE: return "twice";
    }
    return "unknown";
}

static const char *secrets_code_name(secrets_rc code) {
    switch (code) {
    case SECRETS_OK: return "ok";
    case SECRETS_E_ARG: return "refused";
    case SECRETS_E_FILE: return "file";
    case SECRETS_E_UNREAD: return "unread";
    case SECRETS_E_FULL: return "full";
    case SECRETS_E_TOO_LONG: return "too long";
    }
    return "unknown";
}

static void put_printable(core_buf_t *line, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (!core_ascii_visible(byte)) byte = '?';
        core_buf_put_char(line, (char)byte);
    }
}

static void put_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void line_begin(core_buf_t *line, char *storage, core_str_t host) {
    core_buf_start(line, storage, HTTPS_LINE_BYTES);
    put_text(line, "https: ");
    put_printable(line, host);
    put_text(line, ": ");
}

static void line_end(const https *driver, core_buf_t *line) {
    const https_sink *sink = &driver->config.sink;
    if (sink->say == NULL) return;
    sink->say(sink->context, true, core_buf_str(line));
}

void https_line_refused(const https *driver, core_str_t host, size_t bytes) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "answer refused (");
    core_buf_put_u64(&line, bytes);
    put_text(&line, " bytes): it shares a run with a secret held for the host");
    line_end(driver, &line);
}

void https_line_fill(const https *driver, core_str_t host, const https_filled *filled, cred_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "the ");
    put_text(&line, OUTPUT_NAMES[filled->failed < HTTPS_OUTPUTS ? filled->failed : HTTPS_OUT_BODY]);
    put_text(&line, " could not be filled (");
    put_text(&line, cred_code_name(code));
    put_text(&line, filled->name_len > 0 ? "); last secret asked: " : "); no secret was asked");
    put_printable(&line, (core_str_t){.ptr = filled->name, .len = filled->name_len});
    line_end(driver, &line);
}

static const char *store_reason(keystore_rc code) {
    switch (code) {
    case KEYSTORE_OK: return "ok";
    case KEYSTORE_LOCKED: return "locked";
    case KEYSTORE_ABSENT: return "no such key for this host";
    case KEYSTORE_REFUSED: return "it refuses us";
    case KEYSTORE_UNREACHABLE: return "no answer";
    case KEYSTORE_BAD_ANSWER: return "a bad answer";
    case KEYSTORE_UNUSABLE: return "its value has not the form of this key";
    }
    return "unknown";
}

void https_line_store(const https *driver, core_str_t host, const https_filled *filled) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "the key store gave no ");
    put_printable(&line, (core_str_t){.ptr = filled->name, .len = filled->name_len});
    put_text(&line, " (");
    put_text(&line, store_reason(filled->store_rc));
    put_text(&line, ")");
    line_end(driver, &line);
}

static const char *https_blob_reason(https_blob_rc code) {
    switch (code) {
    case HTTPS_BLOB_OK: return "ok";
    case HTTPS_BLOB_MALFORMED: return "malformed";
    case HTTPS_BLOB_MISSING: return "missing or corrupt";
    case HTTPS_BLOB_LENGTH: return "length mismatch";
    case HTTPS_BLOB_INVALID_UTF8: return "invalid utf8";
    case HTTPS_BLOB_TOO_LONG: return "too long";
    }
    return "unknown";
}

void https_line_blob(const https *driver, core_str_t host, https_blob_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "a body blob could not be used (");
    put_text(&line, https_blob_reason(code));
    put_text(&line, "); request refused");
    line_end(driver, &line);
}

static const char *https_header_reason(https_header_rc code) {
    switch (code) {
    case HTTPS_HEADER_BAD_COUNT: return "bad count";
    case HTTPS_HEADER_BAD_NAME: return "bad name";
    case HTTPS_HEADER_DENIED: return "denied name";
    case HTTPS_HEADER_DUPLICATE: return "duplicate name";
    case HTTPS_HEADER_BAD_VALUE: return "bad value";
    case HTTPS_HEADER_BAD_TEMPLATE: return "bad template";
    case HTTPS_HEADER_SECRET_VALUE: return "secret is not a header value";
    case HTTPS_HEADER_NO_SECRET: return "no secret";
    default: return "ok";
    }
}

void https_line_headers(const https *driver, core_str_t host, https_header_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "an extra header was refused (");
    put_text(&line, https_header_reason(code));
    put_text(&line, "); request refused");
    line_end(driver, &line);
}

void https_line_capture(const https *driver, core_str_t host, cred_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "the capture rules were not met (");
    put_text(&line, cred_code_name(code));
    put_text(&line, "); nothing captured");
    line_end(driver, &line);
}

void https_line_take(const https *driver, core_str_t host, secrets_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "a captured value could not be kept (");
    put_text(&line, secrets_code_name(code));
    put_text(&line, "); captured is 0");
    line_end(driver, &line);
}

void https_line_own_key(const https *driver, core_str_t host) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "a captured value was not kept (it is a key of the request); captured is 0");
    line_end(driver, &line);
}

void https_line_dropped(const https *driver, uint16_t system, uint16_t kind, const char *why) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    CORE_BUF_START(&line, storage);
    put_text(&line, "https: a request of system ");
    core_buf_put_u64(&line, system);
    put_text(&line, " kind ");
    core_buf_put_u64(&line, kind);
    put_text(&line, " was dropped: ");
    put_text(&line, why);
    line_end(driver, &line);
}

void https_line_malformed(const https *driver, uint16_t system) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    CORE_BUF_START(&line, storage);
    put_text(&line, "https: a request of system ");
    core_buf_put_u64(&line, system);
    put_text(&line, " is malformed; answered as no secret");
    line_end(driver, &line);
}
