#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/root/tests/root_call.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    ROOT_CALL_LINE_LEN = 64,
    ROOT_CALL_HEADER_ONE = 5,
    ROOT_CALL_HEADER_TWO = 7,
    ROOT_CALL_VALUE_ONE = 13,
    ROOT_CALL_PATH_LEN = 9,
    ROOT_CALL_HOST_LEN = 16,
    ROOT_CALL_METHOD_LEN = 3,
    ROOT_CALL_POST_LEN = 4,
    ROOT_CALL_BLOB_PATH_LEN = 8,
    ROOT_CALL_JSON_LEN = 16,
    ROOT_CALL_BLOB_CHUNK_ONE = 9,
    ROOT_CALL_BLOB_CHUNK_TWO = 2,
    ROOT_CALL_BLOB_PLAIN_LEN = 3,
    ROOT_CALL_BLOB_TAIL_BYTES = 4 + 16 + 8 + 16 + 9 + 2,
    ROOT_CALL_PUT_LEN = 3,
    ROOT_CALL_PATH_BLOB_LEN = 10
};

static const char ROOT_CALL_METHOD[] = "GET";
static const char ROOT_CALL_POST[] = "POST";
static const char ROOT_CALL_PUT[] = "PUT";
static const char ROOT_CALL_HOST[] = "tls.test.invalid";
static const char ROOT_CALL_PATH[] = "/v1/items";
static const char ROOT_CALL_BLOB_PATH[] = "/v1/blob";
static const char ROOT_CALL_PATH_PREFIX[] = "/v4/shop/reviews/";
static const char ROOT_CALL_PATH_SUFFIX[] = "/reply";
static const char ROOT_CALL_PATH_BLOB_RAW[] = "member-9Qz";
static const char ROOT_CALL_JSON[] = "application/json";
static const char ROOT_CALL_NAME_ONE[] = "X-One";
static const char ROOT_CALL_NAME_TWO[] = "X-Token";
static const char ROOT_CALL_VALUE_ONE_TEXT[] = "literal-value";
static const char ROOT_CALL_BLOB_CHUNK_ONE_TEXT[] = "{\"blob\":\"";
static const char ROOT_CALL_BLOB_CHUNK_TWO_TEXT[] = "\"}";
static const char ROOT_CALL_BLOB_RAW[] = "a\"b";
static const char ROOT_CALL_HEX[] = "0123456789abcdef";

typedef struct root_call_state {
    endpoints_state table;
    signin_store keys;
    root_call_book book;
} root_call_state;

static root_call_state root_call_front;
static root_call_state root_call_initial;
root_call_mode root_call_mode_setting;

static const ev_entry *const root_call_entries[] = {
    &http_received_entry, &http_refused_entry, &http_closed_entry, &io_line_entry, &signin_issuer_entry,
    &outcall_request_entry, &outcall_answered_entry, &io_blob_stored_entry, &outcall_request_blobs_entry,
    &outcall_answered_blobs_entry, &outcall_request_headers_entry, &outcall_answered_headers_entry
};

static const ev_catalog *const root_call_libraries[] = {&outcall_library, &io_library, &http_library, &signin_library};

static const ev_catalog root_call_catalog = {
    .name = "call.desk", .scope = ROOT_CALL_SCOPE, .entries = root_call_entries,
    .entry_count = sizeof root_call_entries / sizeof root_call_entries[0],
    .libraries = root_call_libraries, .library_count = sizeof root_call_libraries / sizeof root_call_libraries[0]
};

static void root_call_fold_answer(void *state, const ev_head *head, const unsigned char *payload) {
    root_call_book *book = state;
    outcall_answered fixed;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->kind == ROOT_CALL_ANSWERED) book->plain_answers++;
    else if (head->kind == ROOT_CALL_BLOB_ANSWERED) book->blob_answers++;
    else book->header_answers++;
    book->last = fixed;
}

static void root_call_fold_none(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_fold root_call_folds[] = {
    {.kind = ROOT_CALL_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .fold = root_call_fold_none},
    {.kind = ROOT_CALL_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry,
     .fold = root_call_fold_none},
    {.kind = ROOT_CALL_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry,
     .fold = root_call_fold_none},
    {.kind = ROOT_CALL_LINE, .least = sizeof(io_line), .entry = &io_line_entry, .fold = root_call_fold_none},
    {.kind = ROOT_CALL_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = root_call_fold_none},
    {.kind = ROOT_CALL_ANSWERED, .least = OUTCALL_ANSWERED_BYTES, .entry = &outcall_answered_entry,
     .fold = root_call_fold_answer},
    {.kind = ROOT_CALL_BLOB_ANSWERED, .least = OUTCALL_ANSWERED_BLOBS_BYTES,
     .entry = &outcall_answered_blobs_entry, .fold = root_call_fold_answer},
    {.kind = ROOT_CALL_HEADER_ANSWERED, .least = OUTCALL_ANSWERED_HEADERS_BYTES,
     .entry = &outcall_answered_headers_entry, .fold = root_call_fold_answer}
};

static const ev_selector root_call_selectors[] = {
    {.name = "desk.table", .offset = offsetof(root_call_state, table), .bytes = sizeof(endpoints_state)},
    {.name = "desk.keys", .offset = offsetof(root_call_state, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.book", .offset = offsetof(root_call_state, book), .bytes = sizeof(root_call_book),
     .folds = root_call_folds, .fold_count = sizeof root_call_folds / sizeof root_call_folds[0]}
};

static const ev_emit root_call_emits[] = {
    {.kind = ROOT_CALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = ROOT_CALL_BLOB_REQUEST, .most = 1, .entry = &outcall_request_blobs_entry},
    {.kind = ROOT_CALL_HEADER_REQUEST, .most = 1, .entry = &outcall_request_headers_entry}
};

static void root_call_on_issuer(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                ev_out *out);

static const ev_handler root_call_handlers[] = {
    {.kind = ROOT_CALL_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .handle = root_call_on_issuer, .emits = root_call_emits, .emit_count = 3}
};

static const ev_module root_call_module = {
    .name = "desk.answer", .handlers = root_call_handlers,
    .handler_count = sizeof root_call_handlers / sizeof root_call_handlers[0],
    .selectors = root_call_selectors,
    .selector_count = sizeof root_call_selectors / sizeof root_call_selectors[0],
    .state_bytes = sizeof(root_call_state)
};

static const ev_instance root_call_instances[] = {
    {.module = &root_call_module, .state = &root_call_front, .initial = &root_call_initial,
     .state_bytes = sizeof(root_call_state)}
};

static const ev_subsystem root_call_subsystems[] = {
    {.name = "desk", .catalog = &root_call_catalog, .instances = root_call_instances, .instance_count = 1}
};

static const ev_kind_ref root_call_inputs[] = {
    {.kind = ROOT_CALL_RECEIVED, .entry = &http_received_entry},
    {.kind = ROOT_CALL_REFUSED, .entry = &http_refused_entry},
    {.kind = ROOT_CALL_CLOSED, .entry = &http_closed_entry},
    {.kind = ROOT_CALL_LINE, .entry = &io_line_entry},
    {.kind = ROOT_CALL_ISSUER, .entry = &signin_issuer_entry},
    {.kind = ROOT_CALL_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = ROOT_CALL_BLOB_ANSWERED, .entry = &outcall_answered_blobs_entry},
    {.kind = ROOT_CALL_HEADER_ANSWERED, .entry = &outcall_answered_headers_entry},
    {.kind = ROOT_CALL_STORED, .entry = &io_blob_stored_entry}
};

static const ev_kind_ref root_call_outlets[] = {
    {.kind = ROOT_CALL_REQUEST, .entry = &outcall_request_entry},
    {.kind = ROOT_CALL_BLOB_REQUEST, .entry = &outcall_request_blobs_entry},
    {.kind = ROOT_CALL_HEADER_REQUEST, .entry = &outcall_request_headers_entry}
};

static const ev_system root_call_system = {
    .name = "call", .subsystems = root_call_subsystems, .subsystem_count = 1, .inputs = root_call_inputs,
    .input_count = sizeof root_call_inputs / sizeof root_call_inputs[0], .outlets = root_call_outlets,
    .outlet_count = sizeof root_call_outlets / sizeof root_call_outlets[0], .step_bytes = FX_STEP_BYTES,
    .inbox_bytes = FX_INBOX_BYTES, .inbox_inputs = FX_INBOX_INPUTS
};

static const ev_system *const root_call_systems[] = {&root_call_system};

const ev_application root_call_application = {
    .name = "calldemo", .systems = root_call_systems, .system_count = 1
};

const root_call_book *root_call_book_get(void) {
    return &root_call_front.book;
}

void root_call_set_endpoint(void) {
    endpoints_endpoint *endpoint = &root_call_initial.table.rows.endpoints[0];
    root_call_initial.table.rows.endpoint_count = 1;
    endpoint->path_bytes = 4;
    memcpy(endpoint->path, "/mcp", 4);
    endpoint->verbs = 1;
    endpoint->serve = ENDPOINTS_SERVE_MCP;
    endpoint->accepted = 1;
}

void root_call_reset(root_call_mode mode) {
    root_fx_reset();
    memset(&root_call_front, 0, sizeof root_call_front);
    memset(&root_call_initial, 0, sizeof root_call_initial);
    root_call_mode_setting = mode;
    root_call_set_endpoint();
    fx_serving = &root_call_application;
    memset(fx_bindings, 0, sizeof fx_bindings);
    fx_bindings[0] = (root_binding){.system = 0, .kind = ROOT_CALL_REQUEST, .reply = ROOT_CALL_ANSWERED,
                                    .driver = ROOT_DRIVER_HTTPS};
    fx_config.bindings = fx_bindings;
    fx_config.binding_count = 1;
    fx_config.front = 0;
    fx_config.issuer_kind = ROOT_CALL_ISSUER;
    fx_config.keys_selector = "desk.keys";
    fx_config.endpoints_selector = "desk.table";
}

static uint32_t root_call_put(unsigned char *bytes, uint32_t offset, const char *data, size_t length) {
    if (length > 0u) memcpy(bytes + offset, data, length);
    return offset + (uint32_t)length;
}

static uint32_t root_call_literal_into(char *dest, size_t capacity, const char *text) {
    cred_writer writer;
    core_buf_t buffer;
    memset(&writer, 0, sizeof writer);
    if (!core_buf_init(&buffer, dest, capacity)) return 0u;
    writer.out = &buffer;
    cred_put_literal(&writer, core_str_from_cstr(text));
    if (core_buf_overflow(&buffer)) return 0u;
    return (uint32_t)core_buf_len(&buffer);
}

static core_str_t root_call_literal_template(const char *text) {
    static char storage[ROOT_CALL_LINE_LEN];
    uint32_t length = root_call_literal_into(storage, sizeof storage, text);
    if (length == 0u) return (core_str_t){NULL, 0};
    return (core_str_t){storage, length};
}

static core_str_t root_call_secret_template(const char *name) {
    static char storage[ROOT_CALL_LINE_LEN];
    static core_buf_t buffer;
    static cred_writer writer;
    memset(&writer, 0, sizeof writer);
    if (!core_buf_init(&buffer, storage, sizeof storage)) return (core_str_t){NULL, 0};
    writer.out = &buffer;
    cred_put_name(&writer, CRED_SECRET, core_str_from_cstr(name));
    if (core_buf_overflow(&buffer)) return (core_str_t){NULL, 0};
    return core_buf_str(&buffer);
}

void root_call_emit_plain(ev_out *out) {
    core_str_t path = root_call_literal_template(ROOT_CALL_PATH);
    outcall_request fixed = {.go_seq = 1, .budget_ms = 10000, .method_bytes = ROOT_CALL_METHOD_LEN,
                             .host_bytes = ROOT_CALL_HOST_LEN};
    uint32_t total;
    unsigned char *bytes;
    uint32_t offset;
    if (path.ptr == NULL) return;
    fixed.path_bytes = (uint16_t)path.len;
    total = (uint32_t)(sizeof fixed + ROOT_CALL_METHOD_LEN + ROOT_CALL_HOST_LEN + (uint32_t)path.len);
    bytes = ev_reserve(out, ROOT_CALL_REQUEST, total);
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    offset = root_call_put(bytes, OUTCALL_REQUEST_BYTES, ROOT_CALL_METHOD, ROOT_CALL_METHOD_LEN);
    offset = root_call_put(bytes, offset, ROOT_CALL_HOST, ROOT_CALL_HOST_LEN);
    (void)root_call_put(bytes, offset, path.ptr, path.len);
    ev_commit(out);
}

static uint32_t root_call_header_tail(unsigned char *bytes, uint32_t offset, core_str_t path,
                                      core_str_t secret_template) {
    offset = root_call_put(bytes, offset, ROOT_CALL_METHOD, ROOT_CALL_METHOD_LEN);
    offset = root_call_put(bytes, offset, ROOT_CALL_HOST, ROOT_CALL_HOST_LEN);
    offset = root_call_put(bytes, offset, path.ptr, path.len);
    offset = root_call_put(bytes, offset, ROOT_CALL_NAME_ONE, ROOT_CALL_HEADER_ONE);
    offset = root_call_put(bytes, offset, ROOT_CALL_NAME_TWO, ROOT_CALL_HEADER_TWO);
    offset = root_call_put(bytes, offset, ROOT_CALL_VALUE_ONE_TEXT, ROOT_CALL_VALUE_ONE);
    return root_call_put(bytes, offset, secret_template.ptr, secret_template.len);
}

void root_call_emit_headers(ev_out *out) {
    core_str_t path = root_call_literal_template(ROOT_CALL_PATH);
    core_str_t secret_template = root_call_secret_template("ALPHA_TOKEN");
    outcall_request_headers fixed = {0};
    uint32_t total;
    unsigned char *bytes;
    if (path.ptr == NULL || secret_template.ptr == NULL) return;
    fixed.go_seq = 2;
    fixed.budget_ms = 10000;
    fixed.method_bytes = ROOT_CALL_METHOD_LEN;
    fixed.host_bytes = ROOT_CALL_HOST_LEN;
    fixed.path_bytes = (uint16_t)path.len;
    fixed.header_count = 2;
    fixed.header_secret[1] = OUTCALL_HEADER_SECRET;
    fixed.header_name_bytes_1 = ROOT_CALL_HEADER_ONE;
    fixed.header_name_bytes_2 = ROOT_CALL_HEADER_TWO;
    fixed.header_value_bytes_1 = ROOT_CALL_VALUE_ONE;
    fixed.header_value_bytes_2 = (uint16_t)secret_template.len;
    total = OUTCALL_REQUEST_HEADERS_BYTES + ROOT_CALL_METHOD_LEN + ROOT_CALL_HOST_LEN + (uint32_t)path.len +
            ROOT_CALL_HEADER_ONE + ROOT_CALL_HEADER_TWO + ROOT_CALL_VALUE_ONE + (uint32_t)secret_template.len;
    bytes = ev_reserve(out, ROOT_CALL_HEADER_REQUEST, total);
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    (void)root_call_header_tail(bytes, OUTCALL_REQUEST_HEADERS_BYTES, path, secret_template);
    ev_commit(out);
}

static bool root_call_digest_of(const char *text, size_t length, unsigned char digest[OUTCALL_HASH_BYTES]) {
    return sha256_of(text, length, digest);
}

static bool root_call_digest(unsigned char digest[OUTCALL_HASH_BYTES]) {
    return root_call_digest_of(ROOT_CALL_BLOB_RAW, ROOT_CALL_BLOB_PLAIN_LEN, digest);
}

static bool root_call_blob_file(const unsigned char digest[OUTCALL_HASH_BYTES], const char *data, size_t length) {
    char name[2u * OUTCALL_HASH_BYTES + 1u];
    ports_kfs_t files = simfs_port(&drv_root_fx_blob_fs);
    for (size_t index = 0u; index < OUTCALL_HASH_BYTES; index++) {
        name[2u * index] = ROOT_CALL_HEX[digest[index] >> 4];
        name[2u * index + 1u] = ROOT_CALL_HEX[digest[index] & 15u];
    }
    name[2u * OUTCALL_HASH_BYTES] = '\0';
    return files.ops->replace(files.ctx, (core_str_t){name, 2u * OUTCALL_HASH_BYTES}, data, length,
                              0600) == PORTS_KFS_OK;
}

bool root_call_seed_blob(void) {
    unsigned char digest[OUTCALL_HASH_BYTES];
    return root_call_digest(digest) && root_call_blob_file(digest, ROOT_CALL_BLOB_RAW, ROOT_CALL_BLOB_PLAIN_LEN);
}

bool root_call_seed_path_blob(void) {
    unsigned char digest[OUTCALL_HASH_BYTES];
    return root_call_digest_of(ROOT_CALL_PATH_BLOB_RAW, ROOT_CALL_PATH_BLOB_LEN, digest) &&
           root_call_blob_file(digest, ROOT_CALL_PATH_BLOB_RAW, ROOT_CALL_PATH_BLOB_LEN);
}

typedef struct root_call_blob_parts {
    char path[ROOT_CALL_LINE_LEN];
    char chunk_one[ROOT_CALL_LINE_LEN];
    char chunk_two[ROOT_CALL_LINE_LEN];
    uint32_t path_len;
    uint32_t chunk_one_len;
    uint32_t chunk_two_len;
} root_call_blob_parts;

static bool root_call_blob_templates(root_call_blob_parts *parts) {
    parts->path_len = root_call_literal_into(parts->path, sizeof parts->path, ROOT_CALL_BLOB_PATH);
    parts->chunk_one_len = root_call_literal_into(parts->chunk_one, sizeof parts->chunk_one,
                                                  ROOT_CALL_BLOB_CHUNK_ONE_TEXT);
    parts->chunk_two_len = root_call_literal_into(parts->chunk_two, sizeof parts->chunk_two,
                                                  ROOT_CALL_BLOB_CHUNK_TWO_TEXT);
    return parts->path_len != 0u && parts->chunk_one_len != 0u && parts->chunk_two_len != 0u;
}

static outcall_request_blobs root_call_blob_fixed(const unsigned char digest[OUTCALL_HASH_BYTES],
                                                  const root_call_blob_parts *parts) {
    outcall_request_blobs fixed = {0};
    fixed.go_seq = 3;
    fixed.budget_ms = 10000;
    fixed.method_bytes = ROOT_CALL_POST_LEN;
    fixed.host_bytes = ROOT_CALL_HOST_LEN;
    fixed.path_bytes = (uint16_t)parts->path_len;
    fixed.type_bytes = ROOT_CALL_JSON_LEN;
    fixed.body_bytes = parts->chunk_one_len + parts->chunk_two_len;
    fixed.blob_count = 1;
    fixed.blob_encoding[0] = OUTCALL_BLOB_ENC_JSON_STRING;
    fixed.blob_bytes[0] = ROOT_CALL_BLOB_PLAIN_LEN;
    fixed.blob_place[0] = parts->chunk_one_len;
    memcpy(fixed.blob_hash, digest, OUTCALL_HASH_BYTES);
    return fixed;
}

static uint32_t root_call_blob_tail(unsigned char *bytes, uint32_t offset, const root_call_blob_parts *parts) {
    offset = root_call_put(bytes, offset, ROOT_CALL_POST, ROOT_CALL_POST_LEN);
    offset = root_call_put(bytes, offset, ROOT_CALL_HOST, ROOT_CALL_HOST_LEN);
    offset = root_call_put(bytes, offset, parts->path, parts->path_len);
    offset = root_call_put(bytes, offset, ROOT_CALL_JSON, ROOT_CALL_JSON_LEN);
    offset = root_call_put(bytes, offset, parts->chunk_one, parts->chunk_one_len);
    return root_call_put(bytes, offset, parts->chunk_two, parts->chunk_two_len);
}

void root_call_emit_blobs(ev_out *out) {
    unsigned char digest[OUTCALL_HASH_BYTES];
    root_call_blob_parts parts;
    outcall_request_blobs fixed;
    uint32_t tail_bytes;
    unsigned char *bytes;
    if (!root_call_digest(digest) || !root_call_blob_templates(&parts)) return;
    fixed = root_call_blob_fixed(digest, &parts);
    tail_bytes = ROOT_CALL_POST_LEN + ROOT_CALL_HOST_LEN + parts.path_len + ROOT_CALL_JSON_LEN +
                 parts.chunk_one_len + parts.chunk_two_len;
    bytes = ev_reserve(out, ROOT_CALL_BLOB_REQUEST, OUTCALL_REQUEST_BLOBS_BYTES + tail_bytes);
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    (void)root_call_blob_tail(bytes, OUTCALL_REQUEST_BLOBS_BYTES, &parts);
    ev_commit(out);
}

static uint32_t root_call_path_tail(unsigned char *bytes, uint32_t offset, core_str_t prefix, core_str_t suffix) {
    offset = root_call_put(bytes, offset, ROOT_CALL_PUT, ROOT_CALL_PUT_LEN);
    offset = root_call_put(bytes, offset, ROOT_CALL_HOST, ROOT_CALL_HOST_LEN);
    offset = root_call_put(bytes, offset, prefix.ptr, prefix.len);
    offset = root_call_put(bytes, offset, suffix.ptr, suffix.len);
    return root_call_put(bytes, offset, ROOT_CALL_JSON, ROOT_CALL_JSON_LEN);
}

void root_call_emit_path(ev_out *out) {
    unsigned char digest[OUTCALL_HASH_BYTES];
    char path_prefix[ROOT_CALL_LINE_LEN], path_suffix[ROOT_CALL_LINE_LEN];
    outcall_request_blobs fixed = {0};
    uint32_t prefix_len = root_call_literal_into(path_prefix, sizeof path_prefix, ROOT_CALL_PATH_PREFIX);
    uint32_t suffix_len = root_call_literal_into(path_suffix, sizeof path_suffix, ROOT_CALL_PATH_SUFFIX);
    uint32_t tail;
    unsigned char *bytes;
    if (prefix_len == 0u || suffix_len == 0u || !root_call_digest_of(ROOT_CALL_PATH_BLOB_RAW, ROOT_CALL_PATH_BLOB_LEN,
                                                                     digest)) return;
    fixed.go_seq = 4;
    fixed.budget_ms = 10000;
    fixed.method_bytes = ROOT_CALL_PUT_LEN;
    fixed.host_bytes = ROOT_CALL_HOST_LEN;
    fixed.path_bytes = (uint16_t)(prefix_len + suffix_len);
    fixed.type_bytes = ROOT_CALL_JSON_LEN;
    fixed.blob_count = 1;
    fixed.blob_encoding[0] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    fixed.blob_bytes[0] = ROOT_CALL_PATH_BLOB_LEN;
    fixed.blob_place[0] = prefix_len;
    memcpy(fixed.blob_hash, digest, OUTCALL_HASH_BYTES);
    tail = ROOT_CALL_PUT_LEN + ROOT_CALL_HOST_LEN + fixed.path_bytes + ROOT_CALL_JSON_LEN;
    bytes = ev_reserve(out, ROOT_CALL_BLOB_REQUEST, OUTCALL_REQUEST_BLOBS_BYTES + tail);
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    (void)root_call_path_tail(bytes, OUTCALL_REQUEST_BLOBS_BYTES,
                              (core_str_t){path_prefix, prefix_len}, (core_str_t){path_suffix, suffix_len});
    ev_commit(out);
}

static void root_call_on_issuer(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (root_call_mode_setting == ROOT_CALL_PLAIN) root_call_emit_plain(out);
    else if (root_call_mode_setting == ROOT_CALL_HEADERS) root_call_emit_headers(out);
    else if (root_call_mode_setting == ROOT_CALL_PATH_SEGMENT) root_call_emit_path(out);
    else root_call_emit_blobs(out);
}
