#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/boxask/tests/boxaskkit.h"

enum { FUZZ_FRAMES = 6 };

typedef struct fuzz_option {
    const char *text;
    bool whole;
} fuzz_option;

typedef struct fuzz_frame {
    const char *from;
    const char *until;
    const char *before;
} fuzz_frame;

static const fuzz_option fuzz_options[] = {
    {"--init", true},
    {"--name=", false},
    {"--label=boxask=1", true},
    {"--user=1000:1001", true},
    {"--cap-drop=ALL", true},
    {"--security-opt=no-new-privileges", true},
    {"--read-only", true},
    {"--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824", true},
    {"--tmpfs=/run/scratch:rw,exec,nosuid,nodev,size=1048576,mode=1777", true},
    {"--network=bridge", true},
    {"--network=none", true},
    {"--env=HOME=/tmp/home", true},
    {"--volume=/srv/factory/", false},
    {"--volume=/run/example/way.sock:/", false},
    {"--memory=", false},
    {"--memory-swap=", false},
    {"--ulimit=core=0", true},
    {"--cpus=", false},
    {"--pids-limit=", false},
    {"--device-read-iops=/dev/example:", false},
    {"--device-write-iops=/dev/example:", false},
};

static const char fuzz_volume[] = "--volume=";
static const char fuzz_secret[] = "/srv/factory/secrets";

static const fuzz_frame fuzz_frames[FUZZ_FRAMES] = {
    {"boxask 1\n", "end\n", ""},
    {"name ", "user ", ""},
    {"write ", "end\n", ""},
    {"word task.json\n", "end\n", ""},
    {"briefs/42 ", " /work/brief", ""},
    {"briefs/42 ", " /work/brief", "secrets/"},
};

static char fuzz_text[BOXASK_TEXT + 1];
static char fuzz_again[BOXASK_TEXT + 1];
static char fuzz_list[BOXASK_LIST];
static boxask fuzz_ask;
static boxask_policy fuzz_policy;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool fuzz_known(const char *word) {
    for (size_t index = 0; index < sizeof fuzz_options / sizeof fuzz_options[0]; index++) {
        const fuzz_option *option = &fuzz_options[index];
        if (option->whole ? strcmp(word, option->text) == 0 : strncmp(word, option->text, strlen(option->text)) == 0) return true;
    }
    return false;
}

static bool fuzz_shows_secret(const char *word) {
    size_t shared = strlen(fuzz_secret);
    size_t len;
    if (strncmp(word, fuzz_volume, strlen(fuzz_volume)) != 0) return false;
    word += strlen(fuzz_volume);
    len = strcspn(word, ":");
    shared = len < shared ? len : shared;
    if (strncmp(word, fuzz_secret, shared) != 0) return false;
    return (len == shared || word[shared] == '/') && (fuzz_secret[shared] == '\0' || fuzz_secret[shared] == '/');
}

static void fuzz_secret_stays_offline(size_t place, size_t used) {
    bool online = false;
    bool secret = false;
    for (; place < used && fuzz_list[place] == '-'; place += strlen(fuzz_list + place) + 1u) {
        online = online || strcmp(fuzz_list + place, "--network=bridge") == 0;
        secret = secret || fuzz_shows_secret(fuzz_list + place);
    }
    fuzz_require(!(online && secret));
}

static void fuzz_words(size_t used) {
    size_t place = strlen(fuzz_list) + 1u;
    uint32_t words = 0;
    fuzz_require(strcmp(fuzz_list, "/usr/bin/docker") == 0 && strcmp(fuzz_list + place, "run") == 0);
    place += strlen(fuzz_list + place) + 1u;
    fuzz_secret_stays_offline(place, used);
    while (place < used && fuzz_list[place] == '-') {
        fuzz_require(fuzz_known(fuzz_list + place) && strstr(fuzz_list + place, "/../") == NULL);
        place += strlen(fuzz_list + place) + 1u;
    }
    fuzz_require(place < used && strcmp(fuzz_list + place, boxaskkit_image) == 0);
    for (place += strlen(fuzz_list + place) + 1u; place < used; place += strlen(fuzz_list + place) + 1u) words++;
    fuzz_require(place == used && words == fuzz_ask.command_count);
}

static void fuzz_judge(void) {
    size_t used;
    boxask_refusal refusal = boxask_judge(&fuzz_ask, &fuzz_policy);
    fuzz_require(boxask_list(fuzz_list, &used, &fuzz_ask, &fuzz_policy) == refusal);
    fuzz_require((refusal == BOXASK_FINE) == (used > 0u));
    if (refusal == BOXASK_FINE) fuzz_words(used);
}

static void fuzz_read(size_t len) {
    fuzz_require(boxask_policy_read(&fuzz_policy, core_str_from_cstr(boxaskkit_policy)) == BOXASK_FINE);
    if (boxask_read(&fuzz_ask, (core_str_t){fuzz_text, len}) == BOXASK_FINE) {
        fuzz_require(boxask_write(fuzz_again, &fuzz_ask) == len);
        fuzz_require(memcmp(fuzz_again, fuzz_text, len) == 0);
        fuzz_judge();
    }
    if (boxask_policy_read(&fuzz_policy, (core_str_t){fuzz_text, len}) == BOXASK_FINE) {
        fuzz_require(fuzz_policy.numbers[BOXASK_USER] > 0u && fuzz_policy.numbers[BOXASK_GROUP] > 0u && fuzz_policy.disk_count > 0u);
    }
}

static size_t fuzz_fill(size_t used, const void *bytes, size_t len) {
    size_t room = sizeof fuzz_text - used;
    size_t count = len < room ? len : room;
    if (count > 0u) memcpy(fuzz_text + used, bytes, count);
    return used + count;
}

static void fuzz_inside(const fuzz_frame *frame, const uint8_t *data, size_t size) {
    const char *from = strstr(boxaskkit_ask, frame->from);
    const char *until = strstr(boxaskkit_ask, frame->until);
    size_t used;
    fuzz_require(from != NULL && until != NULL);
    used = fuzz_fill(0, boxaskkit_ask, (size_t)(from - boxaskkit_ask));
    used = fuzz_fill(used, frame->before, strlen(frame->before));
    used = fuzz_fill(used, data, size);
    used = fuzz_fill(used, until, strlen(until));
    fuzz_read(used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_read(fuzz_fill(0, data, size));
    for (size_t index = 0; index < FUZZ_FRAMES; index++) fuzz_inside(&fuzz_frames[index], data, size);
    return 0;
}
