#include <string.h>

#include "lib/edge/sessioncheck/sessioncheck.h"
#include "lib/edge/sessioncheck/src/sessioncheck_internal.h"

enum { SMALL_BIT = 0x20 };

static const char head_end[] = "\r\n\r\n";
static const char cookie_field[] = "cookie:";

typedef struct wipe_job {
    unsigned char *bytes;
    size_t len;
    size_t head_len;
    unsigned char signs[SESSIONCHECK_TOKEN_SIGNS];
    bool signs_known;
} wipe_job;

static size_t next_place(const unsigned char *bytes, size_t end, size_t from, core_str_t word) {
    core_str_t rest = {(const char *)bytes + from, end - from};
    size_t found = core_str_find(rest, word);
    return found == CORE_NPOS ? end : from + found;
}

static size_t value_start(const wipe_job *job, size_t name_end) {
    size_t index = name_end;
    while (index < job->head_len && (job->bytes[index] == ' ' || job->bytes[index] == '\t')) {
        index++;
    }
    return index < job->head_len && job->bytes[index] == '=' ? index + 1u : name_end;
}

static bool value_byte(unsigned char byte) { return byte != ';' && byte != '\r' && byte != '\n'; }

static bool signs_taken(wipe_job *job, core_str_t value) {
    if (!job->signs_known && value.len >= sizeof job->signs) {
        memcpy(job->signs, value.ptr, sizeof job->signs);
        job->signs_known = true;
    }
    return job->signs_known;
}

static bool is_cookie_line(core_str_t line) {
    size_t same = 0;
    while (same < line.len && cookie_field[same] != '\0' && ((unsigned char)line.ptr[same] | SMALL_BIT) == (unsigned char)cookie_field[same]) {
        same++;
    }
    return cookie_field[same] == '\0';
}

static void signs_of_line(wipe_job *job, core_str_t line) {
    core_str_t tail = {line.ptr + sizeof cookie_field - 1u, line.len - (sizeof cookie_field - 1u)};
    core_str_t pair;
    core_str_t rest;
    bool more = true;
    while (more) {
        more = core_str_split_once(tail, core_str_from_cstr(";"), &pair, &tail);
        if (sessioncheck_door_cookie(pair, &rest) && rest.len != 0 && rest.ptr[0] == '=' &&
            signs_taken(job, (core_str_t){rest.ptr + 1, rest.len - 1u})) {
            return;
        }
    }
}

static void signs_of_cookie(wipe_job *job) {
    core_str_t tail = {(const char *)job->bytes, job->head_len};
    core_str_t line;
    bool more = true;
    while (more && !job->signs_known) {
        more = core_str_split_once(tail, core_str_from_cstr("\n"), &line, &tail);
        core_str_halve(line, core_str_from_cstr("\r"), &line, NULL);
        if (is_cookie_line(line)) {
            signs_of_line(job, line);
        }
    }
}

static size_t value_wiped(wipe_job *job, size_t name_end) {
    size_t start = value_start(job, name_end);
    size_t stop = start;
    if (start == name_end) {
        return name_end;
    }
    while (stop < job->head_len && value_byte(job->bytes[stop])) {
        stop++;
    }
    (void)signs_taken(job, (core_str_t){(const char *)job->bytes + start, stop - start});
    sessioncheck_clear(job->bytes + start, stop - start);
    return stop;
}

static void values_wiped(wipe_job *job) {
    core_str_t name = sessioncheck_cookie_name();
    size_t place = next_place(job->bytes, job->head_len, 0, name);
    while (place < job->head_len) {
        size_t after = value_wiped(job, place + name.len);
        place = next_place(job->bytes, job->head_len, after, name);
    }
}

static void copies_wiped(const wipe_job *job) {
    core_str_t signs = {(const char *)job->signs, sizeof job->signs};
    size_t place = next_place(job->bytes, job->len, 0, signs);
    while (place < job->len) {
        sessioncheck_clear(job->bytes + place, signs.len);
        place = next_place(job->bytes, job->len, place + signs.len, signs);
    }
}

void sessioncheck_wipe(unsigned char *bytes, size_t len) {
    wipe_job job = {.bytes = bytes, .len = len};
    if (bytes == NULL) {
        return;
    }
    job.head_len = next_place(bytes, len, 0, (core_str_t){head_end, sizeof head_end - 1u});
    signs_of_cookie(&job);
    values_wiped(&job);
    if (job.signs_known) {
        copies_wiped(&job);
    }
    sessioncheck_clear(job.signs, sizeof job.signs);
}
