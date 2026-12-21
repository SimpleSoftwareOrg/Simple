#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "tools/deskcrop/tests/deskcrop_test_kit.h"

static deskcrop_test_state deskcrop_kit_state;

deskcrop_test_state *deskcrop_test_state_get(void) {
    return &deskcrop_kit_state;
}

static void deskcrop_test_clear_sink(deskcrop_test_sink *sink) {
    memset(sink, 0, sizeof *sink);
}

static bool deskcrop_test_sink_line(void *context, core_str_t line) {
    deskcrop_test_sink *sink = context;
    if (line.len + 2u > sizeof sink->data - sink->length) {
        sink->overflow = true;
        return false;
    }
    if (line.len > 0u) {
        memcpy(sink->data + sink->length, line.ptr, line.len);
    }
    sink->length += line.len;
    sink->data[sink->length] = '\n';
    sink->length += 1u;
    sink->data[sink->length] = '\0';
    return true;
}

int32_t deskcrop_test_cli(int32_t count, char **arguments) {
    deskcrop_test_state *state = &deskcrop_kit_state;
    deskcrop_context context;
    deskcrop_test_clear_sink(&state->out_sink);
    deskcrop_test_clear_sink(&state->err_sink);
    context.work = &state->work;
    context.out_sink = (deskcrop_sink){&state->out_sink, deskcrop_test_sink_line};
    context.err_sink = (deskcrop_sink){&state->err_sink, deskcrop_test_sink_line};
    return deskcrop_cli_main(count, arguments, &context);
}

static const char *deskcrop_test_temp_dir(void) {
    const char *base = getenv("TMPDIR");
    if (base != NULL && base[0] != '\0') {
        return base;
    }
    return "/tmp";
}

char *deskcrop_test_path(uint32_t slot, const char *relative) {
    const char *base = deskcrop_test_temp_dir();
    size_t base_length = strlen(base);
    size_t relative_length = relative == NULL ? 0u : strlen(relative);
    size_t total = base_length;
    size_t offset = base_length;
    char *destination;
    if (slot >= (uint32_t)DESKCROP_TEST_PATH_SLOTS || total >= (size_t)DESKCROP_TEST_PATH_BYTES) {
        return NULL;
    }
    if (relative_length > 0u) {
        total += relative_length + 1u;
    }
    if (total >= (size_t)DESKCROP_TEST_PATH_BYTES) {
        return NULL;
    }
    destination = deskcrop_kit_state.paths[slot];
    memcpy(destination, base, base_length);
    if (relative_length > 0u) {
        destination[offset] = '/';
        offset += 1u;
        memcpy(destination + offset, relative, relative_length);
        offset += relative_length;
    }
    destination[offset] = '\0';
    return destination;
}

bool deskcrop_test_write_file(uint32_t slot, const char *relative, const void *data, size_t size) {
    char *path = deskcrop_test_path(slot, relative);
    FILE *stream;
    bool success;
    if (path == NULL) {
        return false;
    }
    stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    success = size == 0u || fwrite(data, 1u, size, stream) == size;
    if (fclose(stream) != 0) {
        success = false;
    }
    return success;
}

bool deskcrop_test_write_zeros(uint32_t slot, const char *relative, size_t size) {
    static const char zeros[4096] = {0};
    char *path = deskcrop_test_path(slot, relative);
    FILE *stream;
    size_t remaining = size;
    bool success = true;
    if (path == NULL) {
        return false;
    }
    stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    while (remaining > 0u && success) {
        size_t take = remaining < sizeof zeros ? remaining : sizeof zeros;
        success = fwrite(zeros, 1u, take, stream) == take;
        remaining -= take;
    }
    if (fclose(stream) != 0) {
        success = false;
    }
    return success;
}

bool deskcrop_test_make_dir(uint32_t slot, const char *relative) {
    char *path = deskcrop_test_path(slot, relative);
    if (path == NULL) {
        return false;
    }
    return mkdir(path, 0700) == 0;
}

bool deskcrop_test_read_file(uint32_t slot, const char *relative) {
    deskcrop_test_state *state = &deskcrop_kit_state;
    char *path = deskcrop_test_path(slot, relative);
    FILE *stream;
    size_t got;
    bool success;
    state->read_length = 0u;
    if (path == NULL) {
        return false;
    }
    stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    got = fread(state->read_buffer, 1u, sizeof state->read_buffer, stream);
    success = got < sizeof state->read_buffer || fgetc(stream) == EOF;
    if (ferror(stream) != 0) {
        success = false;
    }
    if (fclose(stream) != 0) {
        success = false;
    }
    state->read_length = got;
    return success;
}

bool deskcrop_test_stat_file(uint32_t slot, const char *relative,
                             deskcrop_test_file_info *info) {
    char *path = deskcrop_test_path(slot, relative);
    struct stat status;
    if (path == NULL || info == NULL || stat(path, &status) != 0 || status.st_size < 0) {
        return false;
    }
    info->mode = (uint32_t)(status.st_mode & 0777u);
    info->inode = (uint64_t)status.st_ino;
    info->size = (uint64_t)status.st_size;
    return true;
}

bool deskcrop_test_exists(uint32_t slot, const char *relative) {
    char *path = deskcrop_test_path(slot, relative);
    struct stat status;
    return path != NULL && stat(path, &status) == 0;
}

static bool deskcrop_test_skip_entry(const char *name) {
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

static bool deskcrop_test_matches_entry(const char *name, const char *expected_name) {
    return expected_name != NULL && strcmp(name, expected_name) == 0;
}

bool deskcrop_test_directory_has_only(uint32_t slot, const char *relative,
                                      const char *expected_name) {
    char *path = deskcrop_test_path(slot, relative);
    DIR *directory;
    struct dirent *entry;
    uint32_t entries = 0u;
    bool matched = false;
    if (path == NULL) return false;
    directory = opendir(path);
    if (directory == NULL) return false;
    while ((entry = readdir(directory)) != NULL) {
        if (deskcrop_test_skip_entry(entry->d_name)) continue;
        entries += 1u;
        if (deskcrop_test_matches_entry(entry->d_name, expected_name)) matched = true;
    }
    if (closedir(directory) != 0) return false;
    if (expected_name == NULL) return entries == 0u;
    return entries == 1u && matched;
}

static uint8_t deskcrop_test_channel(uint32_t column, uint32_t row, uint32_t channel) {
    uint32_t value;
    if (channel == 0u) {
        value = (column * 3u + row * 5u + 7u) & 255u;
    } else if (channel == 1u) {
        value = (column * 11u + row * 2u + 19u) & 255u;
    } else {
        value = (column * 7u + row * 13u + 31u) & 255u;
    }
    return (uint8_t)value;
}

bool deskcrop_test_fill_rect(const deskcrop_rect *rect, uint8_t *bytes, size_t capacity,
                             size_t *out_length) {
    size_t length;
    size_t row_span;
    if (rect == NULL || bytes == NULL || out_length == NULL) {
        return false;
    }
    length = (size_t)rect->width * (size_t)rect->height * (size_t)PIXCHECK_RGB_CHANNELS;
    if (length > capacity) {
        return false;
    }
    row_span = (size_t)rect->width * (size_t)PIXCHECK_RGB_CHANNELS;
    for (uint32_t row = 0u; row < rect->height; row++) {
        for (uint32_t column = 0u; column < rect->width; column++) {
            size_t offset = (size_t)row * row_span + (size_t)column * (size_t)PIXCHECK_RGB_CHANNELS;
            for (uint32_t channel = 0u; channel < (uint32_t)PIXCHECK_RGB_CHANNELS; channel++) {
                bytes[offset + channel] = deskcrop_test_channel(column + rect->left, row + rect->top,
                                                                channel);
            }
        }
    }
    *out_length = length;
    return true;
}

void deskcrop_test_hex(const uint8_t *digest, char out[DESKCROP_HASH_HEX_BYTES + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < (size_t)PIXCHECK_DIGEST_BYTES; index++) {
        uint32_t value = digest[index];
        out[index * 2u] = digits[(value >> 4u) & 0x0fu];
        out[index * 2u + 1u] = digits[value & 0x0fu];
    }
    out[DESKCROP_HASH_HEX_BYTES] = '\0';
}
