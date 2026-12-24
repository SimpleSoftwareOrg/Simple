#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/passkeydata/passkeydata.h"

enum { KNOWN = 5, NEEDED = 3, MEMBERS = 8, MOST_MEMBERS = 12 };

static const char *const members[MEMBERS] = {
    "\"type\":\"webauthn.get\"", "\"challenge\":\"AAECAwQF\"",      "\"origin\":\"https://door.example\"",
    "\"crossOrigin\":true",      "\"topOrigin\":\"https://a.test\"", "\"other\":{\"type\":[1,{\"origin\":2}]}",
    "\"typ\\u0065s\":\"\\\"\"",  "\"Challenge\":null"};
static char scratch[PASSKEYDATA_SCRATCH_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void require_view(core_str_t text, core_str_t view) {
    require(view.ptr > text.ptr && view.ptr + view.len < text.ptr + text.len);
    require(view.ptr[-1] == '"' && view.ptr[view.len] == '"');
    require(view.len == 0 || (memchr(view.ptr, '"', view.len) == NULL && memchr(view.ptr, '\\', view.len) == NULL));
}

static passkeydata_code check(core_str_t text) {
    passkeydata_client client;
    passkeydata_code code = passkeydata_client_read(text, scratch, sizeof scratch, &client);
    if (code != PASSKEYDATA_OK) {
        require(client.type.ptr == NULL && client.challenge.ptr == NULL && client.top_origin.ptr == NULL);
        return code;
    }
    require_view(text, client.type);
    require_view(text, client.challenge);
    require_view(text, client.origin);
    if (client.top_origin.ptr != NULL) {
        require_view(text, client.top_origin);
    }
    require(client.challenge.len % 4 != 1 && memchr(client.challenge.ptr, '=', client.challenge.len + 1) == NULL);
    return code;
}

static void check_made(const uint8_t *data, size_t size) {
    static char room[PASSKEYDATA_CLIENT_MAX_BYTES];
    unsigned seen[MEMBERS] = {0};
    passkeydata_code wanted = PASSKEYDATA_OK;
    core_buf_t text;
    size_t count = size < MOST_MEMBERS ? size : MOST_MEMBERS;
    require(core_buf_init(&text, room, sizeof room));
    core_buf_put_char(&text, '{');
    for (size_t at = 0; at < count; at++) {
        unsigned which = data[at] % MEMBERS;
        core_buf_put_str(&text, core_str_from_cstr(at == 0 ? "" : ","));
        core_buf_put_str(&text, core_str_from_cstr(members[which]));
        seen[which]++;
    }
    core_buf_put_char(&text, '}');
    for (size_t which = 0; which < NEEDED; which++) {
        wanted = seen[which] == 0 ? PASSKEYDATA_E_MISSING : wanted;
    }
    for (size_t which = 0; which < KNOWN; which++) {
        wanted = seen[which] > 1 ? PASSKEYDATA_E_TWICE : wanted;
    }
    require(!core_buf_overflow(&text) && check(core_buf_str(&text)) == wanted);
    if (size > MOST_MEMBERS + 1u) {
        room[data[MOST_MEMBERS] % core_buf_len(&text)] = (char)data[MOST_MEMBERS + 1];
        (void)check(core_buf_str(&text));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    (void)check((core_str_t){(const char *)data, size});
    check_made(data, size);
    return 0;
}
