#include "lib/fmt/cred/tests/credstart.h"

#include <stddef.h>
#include <stdlib.h>

#include "lib/fmt/cred/cred.h"

enum { PIECES = 6, EDIT = 2 };

typedef struct start_piece {
    uint8_t kind;
    uint8_t operands;
    const char *text;
} start_piece;

static const start_piece g_starts[CREDSTART_COUNT][PIECES] = {
    {{CRED_SECRET, 0, "A"}},
    {{CRED_TAKEN, 0, "data.ses"}},
    {{CRED_IDENTITY, 0, "A"}},
    {{CRED_HMAC_SHA256, 2, NULL}, {CRED_SECRET, 0, "A"}, {CRED_LITERAL, 0, "message"}},
    {{CRED_BASE64, 1, NULL}, {CRED_GROUP, 2, NULL}, {CRED_TAKEN, 0, "data.ses"}, {CRED_LITERAL, 0, ":"}},
    {{CRED_GROUP, 3, NULL}, {CRED_LITERAL, 0, "v="}, {CRED_GROUP, 2, NULL}, {CRED_SECRET, 0, "B"}, {CRED_LITERAL, 0, "&"}, {CRED_TAKEN, 0, "data.ses"}},
    {{CRED_GROUP, 3, NULL}, {CRED_IDENTITY, 0, "A"}, {CRED_LITERAL, 0, ":"}, {CRED_SECRET, 0, "A"}},
    {{CRED_HEX_UPPER, 1, NULL}, {CRED_HMAC_SHA256, 2, NULL}, {CRED_IDENTITY, 0, "B"}, {CRED_GROUP, 2, NULL}, {CRED_SECRET, 0, "C"}, {CRED_LITERAL, 0, "."}}};
static const uint32_t g_forms[CREDSTART_COUNT] = {1, 1, 0, 0, 1, 5, 1, 0};
static credfx_template g_unchanged;

static void put_start(credfx_template *built, const start_piece *pieces) {
    credfx_clear(built);
    for (size_t index = 0; index < PIECES && pieces[index].kind != 0; index++) {
        if (pieces[index].text == NULL) {
            credfx_op(built, pieces[index].kind, pieces[index].operands, 0);
        } else {
            credfx_text(built, pieces[index].kind, pieces[index].text);
        }
    }
    if (cred_check(credfx_str(built)) != CRED_OK) {
        abort();
    }
}

core_str_t credstart_of(credfx_template *built, uint8_t choice, core_str_t rest) {
    if (choice == 0 || choice > CREDSTART_COUNT) {
        return rest;
    }
    put_start(built, g_starts[choice - 1]);
    for (size_t offset = 0; offset + EDIT <= rest.len; offset += EDIT) {
        built->bytes[(unsigned char)rest.ptr[offset] % built->len] = (unsigned char)rest.ptr[offset + 1];
    }
    return credfx_str(built);
}

bool credstart_forms(core_str_t template_bytes, uint8_t choice, uint32_t *forms) {
    if (choice == 0 || choice > CREDSTART_COUNT) {
        return false;
    }
    put_start(&g_unchanged, g_starts[choice - 1]);
    if (!core_str_eq(credfx_str(&g_unchanged), template_bytes)) {
        return false;
    }
    *forms = g_forms[choice - 1];
    return true;
}
