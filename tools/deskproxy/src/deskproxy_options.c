#include <string.h>

#include "tools/deskproxy/deskproxy.h"

static bool deskproxy_path_valid(const char *path) { return path[0] == '/' && path[1] != '\0'; }

static bool deskproxy_test_valid(const deskproxy_options *options) {
    static const char ending[] = ".test.example";
    if (options->test_name == NULL) {
        return true;
    }
    core_str_t name = core_str_from_cstr(options->test_name);
    size_t length = sizeof ending - 1u;
    return deskproxy_name_valid(name) && name.len > length && strcmp(name.ptr + (name.len - length), ending) == 0 &&
           deskproxy_path_valid(options->test_path) && strlen(options->test_path) <= PUNIX_PATH_MAX;
}

static bool deskproxy_take(const char **slot, const char *value) {
    if (*slot != NULL) {
        return false;
    }
    *slot = value;
    return true;
}

static int32_t deskproxy_test_read(int32_t left, char **arguments, deskproxy_options *out) {
    if (left < 3 || !deskproxy_take(&out->test_name, arguments[1])) {
        return 0;
    }
    out->test_path = arguments[2];
    return 3;
}

static int32_t deskproxy_option_read(int32_t left, char **arguments, deskproxy_options *out) {
    if (strcmp(arguments[0], "--test-host") == 0) {
        return deskproxy_test_read(left, arguments, out);
    }
    if (left < 2) {
        return 0;
    }
    if (strcmp(arguments[0], "--hosts") == 0) {
        return deskproxy_take(&out->hosts_path, arguments[1]) ? 2 : 0;
    }
    return strcmp(arguments[0], "--log") == 0 && deskproxy_take(&out->log_path, arguments[1]) ? 2 : 0;
}

bool deskproxy_options_read(int32_t count, char **arguments, deskproxy_options *out) {
    int32_t position = 1;
    *out = (deskproxy_options){NULL, NULL, NULL, NULL};
    while (position < count) {
        int32_t used = deskproxy_option_read(count - position, arguments + position, out);
        if (used == 0) {
            return false;
        }
        position += used;
    }
    return out->hosts_path != NULL && out->log_path != NULL && deskproxy_path_valid(out->hosts_path) &&
           deskproxy_path_valid(out->log_path) && deskproxy_test_valid(out);
}
