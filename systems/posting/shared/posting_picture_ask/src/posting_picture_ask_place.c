#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

enum { ASK_SCHEME_BYTES = sizeof "https://" - 1, ASK_ONCE_MAX = sizeof "?once=18446744073709551615" - 1 };

static bool ask_bytes_plain(core_str_t url) {
    for (size_t index = 0; index < url.len; index++) {
        unsigned char letter = (unsigned char)url.ptr[index];
        if (!core_ascii_visible(letter) || letter == '#') return false;
    }
    return true;
}

static size_t ask_host_bytes(const char *host, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (host[index] == '/') return index;
        if (host[index] == '@' || host[index] == ':' || host[index] == '?') return 0u;
    }
    return 0u;
}

static core_str_t ask_once_text(core_buf_t *tail, char joint, uint64_t once) {
    core_buf_put_char(tail, joint);
    core_buf_put_str(tail, core_str_from_cstr("once="));
    core_buf_put_u64(tail, once);
    return core_buf_str(tail);
}

static bool ask_path_put(core_str_t path, uint64_t once, posting_picture_place *out) {
    char room[ASK_ONCE_MAX + 1];
    core_buf_t tail;
    char joint = memchr(path.ptr, '?', path.len) != NULL ? '&' : '?';
    core_str_t added;
    size_t total;
    CORE_BUF_START(&tail, room);
    added = ask_once_text(&tail, joint, once);
    total = path.len + added.len;
    if (path.len > POSTING_PICTURE_ASK_PATH_MAX || total > POSTING_PICTURE_ASK_PATH_MAX) return false;
    memcpy(out->path, path.ptr, path.len);
    memcpy(out->path + path.len, added.ptr, added.len);
    out->path_bytes = total & UINT32_MAX;
    return true;
}

bool posting_picture_ask_place(core_str_t url, uint64_t once, posting_picture_place *out) {
    const char *host;
    size_t rest;
    size_t host_bytes;
    if (url.len <= ASK_SCHEME_BYTES || memcmp(url.ptr, "https://", ASK_SCHEME_BYTES) != 0) return false;
    if (!ask_bytes_plain(url)) return false;
    host = url.ptr + ASK_SCHEME_BYTES;
    rest = url.len - ASK_SCHEME_BYTES;
    host_bytes = ask_host_bytes(host, rest);
    if (host_bytes == 0u || host_bytes > POSTING_PICTURE_ASK_HOST_MAX) return false;
    if (!ask_path_put((core_str_t){host + host_bytes, rest - host_bytes}, once, out)) return false;
    out->host = (core_str_t){host, host_bytes};
    memset(out->reserved, 0, sizeof out->reserved);
    return true;
}
