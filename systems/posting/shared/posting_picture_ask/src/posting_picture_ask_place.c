#include <string.h>

#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

enum { ASK_SCHEME_BYTES = 8, ASK_ONCE_MAX = 26 };

static bool ask_bytes_plain(core_str_t url) {
    for (size_t index = 0; index < url.len; index++) {
        unsigned char letter = (unsigned char)url.ptr[index];
        if (letter < 0x21u || letter > 0x7Eu || letter == '#') return false;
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

static size_t ask_once_text(char out[ASK_ONCE_MAX], char joint, uint64_t once) {
    char digits[20];
    size_t count = 0;
    uint64_t rest = once;
    do {
        digits[count] = "0123456789"[rest % 10u];
        count += 1u;
        rest /= 10u;
    } while (rest > 0u);
    out[0] = joint;
    memcpy(out + 1, "once=", 5u);
    for (size_t index = 0; index < count; index++) out[6u + index] = digits[count - 1u - index];
    return 6u + count;
}

static bool ask_path_put(core_str_t path, uint64_t once, posting_picture_place *out) {
    char tail[ASK_ONCE_MAX];
    char joint = memchr(path.ptr, '?', path.len) != NULL ? '&' : '?';
    size_t added = ask_once_text(tail, joint, once);
    size_t total = path.len + added;
    if (path.len > POSTING_PICTURE_ASK_PATH_MAX || total > POSTING_PICTURE_ASK_PATH_MAX) return false;
    memcpy(out->path, path.ptr, path.len);
    memcpy(out->path + path.len, tail, added);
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
