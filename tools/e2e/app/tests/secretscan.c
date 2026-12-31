#include "tools/e2e/app/tests/secretscan.h"

#include <string.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/e2e/app/tests/newkit.h"

enum { NEEDLE_MAX = 1024, WINDOW = 65536, DIRENTS = 16, HEX_DIGITS = 2, NIBBLE = 4, LOW_NIBBLE = 15, JWT_PARTS = 3, TOKEN_START = 48 };

typedef struct scan {
    core_str_t needle;
    bool found;
    size_t kept;
    char window[WINDOW];
} scan;

typedef struct secret_row {
    const char *name;
    const char *value;
} secret_row;

typedef struct token_row {
    const char *name;
    const char *token;
    uint32_t part;
} token_row;

static const char *const place_names[SECRETSCAN_PLACES] = {"event file", "lake rows", "blobs", "log", "replies"};

static const secret_row plain_secrets[] = {
    {"iCash key", "paritycanaryicashkey4c8e1f"},
    {"iCash secret", "paritycanaryicashsecret9d2b7a"},
    {"iCash session", "InventedSession03"},
    {"D1 token", "paritycanaryd1token5e7a3c"},
    {"D1 manage key", "5f4e3d2c1b0a99887766554433221100ffeeddccbbaa00112233445566778899"},
    {"Viva key", "paritycanaryvivakey3f9e1d"},
    {"Viva client secret", "paritycanaryvivasecret1a6c8f"},
    {"Viva token", "InventedVivaToken04"},
    {"Viva merchant in base64", "MGI3ZTNjMWEtNmQyZi00ZThhLTljNWItMWEyYjNjNGQ1ZTZmOnBhcml0eWNhbmFyeXZpdmFrZXkzZjllMWQ="},
    {"Viva client in base64", "cGFyaXR5Y2FuYXJ5dml2YWNsaWVudDdiMmQ0ZTpwYXJpdHljYW5hcnl2aXZhc2VjcmV0MWE2Yzhm"},
};

static const token_row tokens[] = {
    {"Access token claims of a person", "caller01", 1},
    {"Access token signature of a person", "caller01", 2},
    {"Access token claims of the service", "service_reader", 1},
    {"Access token signature of the service", "service_reader", 2},
    {"Access token signature of a refused person", "expired", 2},
};

enum { SECRETS = sizeof plain_secrets / sizeof plain_secrets[0], TOKENS = sizeof tokens / sizeof tokens[0] };

static scan looking;
static char hex_needle[NEEDLE_MAX * HEX_DIGITS];
static _Alignas(8) unsigned char lake_memory[LAKEPRINT_MAX_MEMORY_BYTES];
static lakeprint_marks lake_marks;

const char *secretscan_place_name(secretscan_place place) {
    return place_names[place];
}

uint32_t secretscan_secrets(void) {
    return SECRETS + TOKENS;
}

const char *secretscan_secret_name(uint32_t index) {
    return index < SECRETS ? plain_secrets[index].name : tokens[index - SECRETS].name;
}

static core_str_t token_part(const token_row *row) {
    core_str_t rest = hostsim_token(row->token);
    core_str_t part = {NULL, 0};
    for (uint32_t index = 0; index <= row->part && index < JWT_PARTS; index++) {
        (void)core_str_split_once(rest, core_str_from_cstr("."), &part, &rest);
    }
    if (part.len > TOKEN_START) part.len = TOKEN_START;
    return part;
}

core_str_t secretscan_secret(uint32_t index) {
    return index < SECRETS ? core_str_from_cstr(plain_secrets[index].value) : token_part(&tokens[index - SECRETS]);
}

static void begin(core_str_t needle) {
    looking.needle = needle;
    looking.found = false;
    looking.kept = 0;
}

static void look(void) {
    size_t overlap = looking.needle.len - 1u;
    core_str_t text = {looking.window, looking.kept};
    if (core_str_find(text, looking.needle) != CORE_NPOS) looking.found = true;
    if (looking.kept <= overlap) return;
    memmove(looking.window, looking.window + looking.kept - overlap, overlap);
    looking.kept = overlap;
}

static bool take(void *context, const char *text, size_t length) {
    (void)context;
    while (length > 0) {
        size_t room = sizeof looking.window - looking.kept;
        size_t part = length < room ? length : room;
        memcpy(looking.window + looking.kept, text, part);
        looking.kept += part;
        text += part;
        length -= part;
        if (looking.kept == sizeof looking.window) look();
    }
    return true;
}

static bool take_file(ports_kfs_t files, core_str_t name) {
    static char chunk[WINDOW];
    uint64_t offset = 0;
    size_t count = 1;
    while (count > 0) {
        if (files.ops->read_at(files.ctx, name, (ports_kfs_window_t){offset, chunk, sizeof chunk}, &count) != PORTS_KFS_OK) return false;
        (void)take(NULL, chunk, count);
        offset += count;
    }
    return true;
}

static uint32_t take_blobs(void) {
    static ports_kfs_dirent_t entries[DIRENTS];
    ports_kfs_t files = hostsim_files(&newkit_runner()->sim, HOSTSIM_PLACE_BLOBS);
    core_str_t after = {NULL, 0};
    uint32_t total = 0;
    uint32_t count = 0;
    bool more = true;
    while (more) {
        if (files.ops->list(files.ctx, after, (ports_kfs_page_t){entries, DIRENTS, &count, &more}) != PORTS_KFS_OK || count == 0) return total;
        for (uint32_t index = 0; index < count; index++) {
            if (!take_file(files, core_str_from_cstr(entries[index].name))) return 0;
        }
        total += count;
        after = core_str_from_cstr(entries[count - 1u].name);
    }
    return total;
}

static bool take_lake(void) {
    lakeprint_args args = {newkit_files(), e2e_file_name(), take, NULL, lake_memory, sizeof lake_memory};
    return lakeprint_marks_read(&lake_marks, "", 0) && lakeprint_run(&args, &lake_marks) == LAKEPRINT_OK;
}

static bool take_logs(void) {
    const hostsim *sim = &newkit_runner()->sim;
    uint32_t count = hostsim_line_count(sim);
    for (uint32_t index = 0; index < count; index++) {
        const char *text = hostsim_line_at(sim, index)->text;
        (void)take(NULL, text, strlen(text));
        (void)take(NULL, "\n", 1);
    }
    return count > 0 && count < HOSTSIM_LINES;
}

static bool take_place(secretscan_place place) {
    const char *replies = newkit_transcript();
    if (place == SECRETSCAN_EVENTS) return take_file(newkit_files(), e2e_file_name());
    if (place == SECRETSCAN_LAKE) return take_lake();
    if (place == SECRETSCAN_BLOBS) return take_blobs() > 0;
    if (place == SECRETSCAN_LOGS) return take_logs();
    return take(NULL, replies, strlen(replies));
}

static core_str_t hex_of(core_str_t needle) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < needle.len; index++) {
        unsigned char byte = (unsigned char)needle.ptr[index];
        hex_needle[index * HEX_DIGITS] = digits[byte >> NIBBLE];
        hex_needle[index * HEX_DIGITS + 1u] = digits[byte & LOW_NIBBLE];
    }
    return (core_str_t){hex_needle, needle.len * HEX_DIGITS};
}

bool secretscan_readable(secretscan_place place) {
    begin(core_str_from_cstr("?"));
    return take_place(place);
}

bool secretscan_holds(secretscan_place place, core_str_t needle) {
    if (needle.len == 0 || needle.len > NEEDLE_MAX) return true;
    begin(place == SECRETSCAN_LAKE ? hex_of(needle) : needle);
    if (!take_place(place)) return true;
    look();
    return looking.found;
}
