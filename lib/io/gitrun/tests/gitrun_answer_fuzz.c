#include <stdlib.h>
#include <string.h>

#include "lib/io/gitrun/gitrun.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool hex_bytes_ok(const char *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        char ch = bytes[index];
        bool digit = ch >= '0' && ch <= '9';
        bool letter = ch >= 'a' && ch <= 'f';
        if (!digit && !letter) {
            return false;
        }
    }
    return true;
}

static bool expected_valid(core_str_t answer, bool conflict) {
    if (answer.len < GITRUN_ID_BYTES + 1u || answer.ptr[GITRUN_ID_BYTES] != '\0') {
        return false;
    }
    if (!hex_bytes_ok(answer.ptr, GITRUN_ID_BYTES)) {
        return false;
    }
    size_t rest_len = answer.len - GITRUN_ID_BYTES - 1u;
    const char *rest = answer.ptr + GITRUN_ID_BYTES + 1u;
    if (!conflict) {
        return rest_len == 0u;
    }
    if (rest_len == 0u) {
        return true;
    }
    if (rest[rest_len - 1u] != '\0') {
        return false;
    }
    size_t start = 0u;
    for (size_t index = 0u; index < rest_len; index++) {
        if (rest[index] == '\0') {
            if (index == start) {
                return false;
            }
            start = index + 1u;
        }
    }
    return true;
}

static void check_paths_roundtrip(core_str_t answer, gitrun_joined *joined) {
    const char *rest = answer.ptr + GITRUN_ID_BYTES + 1u;
    size_t rest_len = answer.len - GITRUN_ID_BYTES - 1u;
    size_t walked = 0u;
    core_str_t path = {NULL, 0u};
    while (gitrun_next_path(&joined->paths, &path)) {
        require(path.len >= 1u);
        require(walked + path.len + 1u <= rest_len);
        require(memcmp(rest + walked, path.ptr, path.len) == 0);
        require(rest[walked + path.len] == '\0');
        walked += path.len + 1u;
    }
    require(walked == rest_len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) {
        return 0;
    }
    bool conflict = (data[0] & 1u) != 0u;
    core_str_t answer = {(const char *)(data + 1u), size - 1u};
    gitrun_joined joined;
    memset(&joined, 'x', sizeof joined);
    bool expected = expected_valid(answer, conflict);
    bool actual = gitrun_read_joined(answer, conflict, &joined);
    require(actual == expected);
    if (!actual) {
        static const char zeros[sizeof joined.tree.hex];
        require(memcmp(joined.tree.hex, zeros, sizeof zeros) == 0);
        require(joined.paths.ptr == NULL && joined.paths.len == 0u);
        return 0;
    }
    require(memcmp(joined.tree.hex, answer.ptr, GITRUN_ID_BYTES) == 0);
    require(joined.tree.hex[GITRUN_ID_BYTES] == '\0');
    check_paths_roundtrip(answer, &joined);
    return 0;
}
