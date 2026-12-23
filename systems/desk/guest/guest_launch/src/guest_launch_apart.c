#include <stdbool.h>
#include <string.h>

#include "systems/desk/guest/guest_launch/src/guest_launch_internal.h"

enum { GUEST_LAUNCH_APART_BYTES = GUEST_LAUNCH_RUN_FOLDER_BYTES_MAX + 16 };

static const uint32_t guest_launch_private[] = {
    GUEST_LAUNCH_PROFILE,       GUEST_LAUNCH_PROFILE_KEY,    GUEST_LAUNCH_FILTER_SOCKET, GUEST_LAUNCH_RUN_FOLDER,
    GUEST_LAUNCH_READER_SOCKET, GUEST_LAUNCH_MONITOR_SOCKET, GUEST_LAUNCH_CONSOLE_SOCKET,
};

static const char *const guest_launch_run_files[] = {"/stop.sock", "/console.log", "/qemu.pid"};

static const char *guest_launch_segment(const char *path) {
    while (path[0] == '/' || (path[0] == '.' && (path[1] == '/' || path[1] == '\0'))) path++;
    return path;
}

static size_t guest_launch_segment_bytes(const char *path) {
    return strcspn(path, "/");
}

static bool guest_launch_path_in(const char *folder, const char *path) {
    folder = guest_launch_segment(folder);
    path = guest_launch_segment(path);
    while (folder[0] != '\0') {
        size_t length = guest_launch_segment_bytes(folder);
        if (length != guest_launch_segment_bytes(path) || memcmp(folder, path, length) != 0) return false;
        folder = guest_launch_segment(folder + length);
        path = guest_launch_segment(path + length);
    }
    return true;
}

static bool guest_launch_same_path(const char *first, const char *second) {
    return guest_launch_path_in(first, second) && guest_launch_path_in(second, first);
}

static void guest_launch_run_path(const guest_launch_settings *settings, const char *name,
                                  char out[GUEST_LAUNCH_APART_BYTES]) {
    size_t folder_bytes = strlen(settings->texts[GUEST_LAUNCH_RUN_FOLDER]);
    memcpy(out, settings->texts[GUEST_LAUNCH_RUN_FOLDER], folder_bytes);
    memcpy(out + folder_bytes, name, strlen(name) + 1u);
}

static bool guest_launch_shows_private(const guest_launch_settings *settings, const char *folder) {
    for (size_t index = 0u; index < sizeof guest_launch_private / sizeof guest_launch_private[0]; index++) {
        if (guest_launch_path_in(folder, settings->texts[guest_launch_private[index]])) return true;
    }
    return false;
}

static bool guest_launch_used_by(const guest_launch_settings *settings, const char *path, size_t from) {
    for (size_t index = from; index < sizeof guest_launch_private / sizeof guest_launch_private[0]; index++) {
        if (guest_launch_same_path(path, settings->texts[guest_launch_private[index]])) return true;
    }
    return false;
}

static bool guest_launch_used_twice(const guest_launch_settings *settings) {
    char path[GUEST_LAUNCH_APART_BYTES];
    for (size_t index = 0u; index < sizeof guest_launch_private / sizeof guest_launch_private[0]; index++) {
        if (guest_launch_used_by(settings, settings->texts[guest_launch_private[index]], index + 1u)) return true;
    }
    for (size_t index = 0u; index < sizeof guest_launch_run_files / sizeof guest_launch_run_files[0]; index++) {
        guest_launch_run_path(settings, guest_launch_run_files[index], path);
        if (guest_launch_used_by(settings, path, 0u)) return true;
    }
    return false;
}

uint32_t guest_launch_apart_status(const guest_launch_settings *settings) {
    char config[GUEST_LAUNCH_APART_BYTES];
    guest_launch_run_path(settings, "/config", config);
    if (guest_launch_shows_private(settings, settings->texts[GUEST_LAUNCH_SHARED_FOLDER]) ||
        guest_launch_shows_private(settings, config)) {
        return GUEST_LAUNCH_PATH_SHOWN;
    }
    return guest_launch_used_twice(settings) ? GUEST_LAUNCH_PATH_TWICE : GUEST_LAUNCH_OK;
}
