#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { PATTERN = 0x5A, CAP_STEP = 128, HEADER = 2, MOSTS = 8, STARTS = 8, PIECES = 6, EDIT = 2 };

static const uint32_t g_mosts[MOSTS] = {CRED_PATH_MAX,  CRED_AUTHORIZATION_MAX, CRED_BODY_MAX, 1, 32, 64, 0,
                                        CRED_BODY_MAX + 1};
static const credfx_secret g_first[] = {{"A", "SecretValueA", "host.example", false},
                                        {"B", "0123456789abcdef", "host.example", false},
                                        {"data.ses", "TakenValue", "host.example", true},
                                        {"C", "\xc3\xa9\x01\"\\", "host.example", false},
                                        {"D", "SecretValueD", "other.example", false}};
static const credfx_secret g_second[] = {{"A", "TfdsfuWbmvfB", "host.example", false},
                                         {"B", "123456789abcdef0", "host.example", false},
                                         {"data.ses", "UblfoWbmvf", "host.example", true},
                                         {"C", "\xc3\xa8\x02\"\\", "host.example", false},
                                         {"D", "TfdsfuWbmvfE", "other.example", false}};
static const credfx_store g_one_store = {g_first, 5, "host.example"};
static const credfx_store g_two_store = {g_second, 5, "host.example"};
static credfx_filled g_one;
static credfx_filled g_two;
static credfx_template g_started;

typedef struct start_piece {
    uint8_t kind;
    uint8_t operands;
    const char *text;
} start_piece;

static const start_piece g_starts[STARTS][PIECES] = {
    {{CRED_SECRET, 0, "A"}},
    {{CRED_TAKEN, 0, "data.ses"}},
    {{CRED_IDENTITY, 0, "A"}},
    {{CRED_HMAC_SHA256, 2, NULL}, {CRED_SECRET, 0, "A"}, {CRED_LITERAL, 0, "message"}},
    {{CRED_BASE64, 1, NULL}, {CRED_GROUP, 2, NULL}, {CRED_TAKEN, 0, "data.ses"}, {CRED_LITERAL, 0, ":"}},
    {{CRED_GROUP, 3, NULL}, {CRED_LITERAL, 0, "v="}, {CRED_GROUP, 2, NULL}, {CRED_SECRET, 0, "B"}, {CRED_LITERAL, 0, "&"}, {CRED_TAKEN, 0, "data.ses"}},
    {{CRED_GROUP, 3, NULL}, {CRED_IDENTITY, 0, "A"}, {CRED_LITERAL, 0, ":"}, {CRED_SECRET, 0, "A"}},
    {{CRED_HEX_UPPER, 1, NULL}, {CRED_HMAC_SHA256, 2, NULL}, {CRED_IDENTITY, 0, "B"}, {CRED_GROUP, 2, NULL}, {CRED_SECRET, 0, "C"}, {CRED_LITERAL, 0, "."}}};

typedef struct fill_case {
    core_str_t template_bytes;
    size_t cap;
    uint32_t most;
} fill_case;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool known_rc(cred_rc verdict) {
    return verdict == CRED_OK || verdict == CRED_MALFORMED || verdict == CRED_NO_SECRET || verdict == CRED_TOO_LONG;
}

static void check_result(cred_rc verdict, size_t cap, uint32_t most, core_str_t template_bytes) {
    size_t used = core_buf_len(&g_one.buf);
    bool literal_d = credfx_holds(template_bytes.ptr, template_bytes.len, "SecretValueD");
    require(known_rc(verdict));
    require(verdict == CRED_OK || (used == 0 && g_one.filled.spans == 0));
    require(used <= most);
    require(credfx_zero_after(g_one.storage, used, cap));
    require((unsigned char)g_one.storage[cap] == PATTERN);
    require(literal_d || !credfx_holds(g_one.storage, cap, "SecretValueD"));
    require(verdict == CRED_OK || !credfx_holds(g_one.storage, cap, "SecretValueA"));
    require(credfx_spans_inside(&g_one));
}

static core_str_t same_identity(const void *context, core_str_t name) {
    (void)context;
    return credfx_lookup(&g_one_store, name, false);
}

static cred_rc fill_into(credfx_filled *filled, const fill_case *input, const credfx_store *store, cred_identity_fn identity) {
    cred_source source = credfx_source(store);
    source.identity = identity;
    credfx_prepare(filled, input->cap, input->most);
    return cred_fill(input->template_bytes, &source, &filled->filled);
}

static void put_start(const start_piece *pieces) {
    credfx_clear(&g_started);
    for (size_t index = 0; index < PIECES && pieces[index].kind != 0; index++) {
        if (pieces[index].text == NULL) {
            credfx_op(&g_started, pieces[index].kind, pieces[index].operands, 0);
        } else {
            credfx_text(&g_started, pieces[index].kind, pieces[index].text);
        }
    }
    require(cred_check(credfx_str(&g_started)) == CRED_OK);
}

static core_str_t template_of(const uint8_t *data, size_t size) {
    size_t start = data[1] / MOSTS;
    if (start == 0 || start > STARTS) {
        return (core_str_t){(const char *)data + HEADER, size - HEADER};
    }
    put_start(g_starts[start - 1]);
    for (size_t offset = HEADER; offset + EDIT <= size; offset += EDIT) {
        g_started.bytes[data[offset] % g_started.len] = data[offset + 1];
    }
    return credfx_str(&g_started);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fill_case input;
    cred_rc verdict;
    cred_rc checked;
    if (size < HEADER) {
        return 0;
    }
    input.cap = (size_t)data[0] * CAP_STEP + 1;
    input.most = g_mosts[data[1] % MOSTS];
    input.template_bytes = template_of(data, size);
    verdict = fill_into(&g_one, &input, &g_one_store, NULL);
    checked = cred_check(input.template_bytes);
    require(checked == CRED_OK || verdict == checked || input.most == 0 || input.most > CRED_BODY_MAX);
    check_result(verdict, input.cap, input.most, input.template_bytes);
    if (fill_into(&g_two, &input, &g_two_store, same_identity) == CRED_OK && verdict == CRED_OK && credfx_same_layout(&g_one, &g_two)) {
        require(credfx_spans_cover(&g_one, &g_two));
    }
    return 0;
}
