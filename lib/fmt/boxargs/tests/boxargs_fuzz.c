#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/boxargs/tests/boxargskit.h"

enum { FUZZ_TEXT = 2048, FUZZ_WORDS = 64, FUZZ_ACCESSES = 5, FUZZ_PIECES = 128 };

typedef struct fuzz_input {
    const uint8_t *bytes;
    size_t left;
} fuzz_input;

static char fuzz_text[FUZZ_TEXT + 1];
static char *fuzz_words[FUZZ_WORDS];
static boxargs fuzz_box;
static boxargs_list fuzz_list;
static boxargs_list fuzz_again;
static char fuzz_store[BOXARGS_STORE];
static char fuzz_lines[BOXARGSKIT_TEXT];
static char fuzz_lines_again[BOXARGSKIT_TEXT];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t fuzz_next(fuzz_input *input) {
    if (input->left == 0u) {
        return 0;
    }
    input->bytes++;
    input->left--;
    return input->bytes[-1];
}

static void fuzz_expand(fuzz_input *input) {
    static const char *const pieces[] = {
        "\n/a", "\n/b", "\n/a/b", "\n/a/b/c", "\nA", "\nB", "\n/", "\n/proc", "\n--share-net", "/a", "/..", "/.", "/", "\n",
    };
    core_buf_t into;
    memset(fuzz_text, 0, sizeof fuzz_text);
    if (!core_buf_init(&into, fuzz_text, sizeof fuzz_text)) {
        return;
    }
    while (input->left > 0u) {
        uint32_t byte = fuzz_next(input);
        if (byte < FUZZ_PIECES) {
            core_buf_put(&into, input->bytes - 1, 1);
        } else {
            core_buf_put_str(&into, core_str_from_cstr(pieces[byte % (sizeof pieces / sizeof pieces[0])]));
        }
    }
}

static void fuzz_split(void) {
    size_t place = fuzz_text[0] == '\n' ? 1u : 0u;
    for (size_t word = 0; word < FUZZ_WORDS; word++) {
        fuzz_words[word] = fuzz_text + place;
        place += strcspn(fuzz_text + place, "\n");
        if (fuzz_text[place] == '\n') {
            fuzz_text[place] = '\0';
            place++;
        }
    }
}

static void fuzz_fill(fuzz_input *input, uint32_t mounts, uint32_t pairs) {
    memset(&fuzz_box, 0, sizeof fuzz_box);
    fuzz_box.limits = (boxargs_limits){1, 2, 3, 4, 5};
    fuzz_box.mount_count = mounts;
    fuzz_box.pair_count = pairs;
    for (uint32_t place = 0; place < mounts; place++) {
        fuzz_box.mounts[place].access = fuzz_next(input) % FUZZ_ACCESSES;
        fuzz_box.mounts[place].size = fuzz_box.mounts[place].access == BOXARGS_MEMORY ? 1u + fuzz_next(input) : 0u;
    }
    fuzz_expand(input);
    fuzz_split();
    fuzz_box.work = fuzz_words[0];
    for (uint32_t place = 0; place < mounts; place++) {
        fuzz_box.mounts[place].to = fuzz_words[1u + 2u * place];
        fuzz_box.mounts[place].from = fuzz_box.mounts[place].access == BOXARGS_MEMORY ? NULL : fuzz_words[2u + 2u * place];
    }
    for (uint32_t place = 0; place < pairs; place++) {
        fuzz_box.pairs[place] = (boxargs_pair){fuzz_words[1u + 2u * (mounts + place)], fuzz_words[2u + 2u * (mounts + place)]};
    }
}

static bool fuzz_climbs(const char *path) {
    size_t len = strlen(path);
    return path[0] != '/' || strstr(path, "/../") != NULL || strstr(path, "/./") != NULL || strstr(path, "//") != NULL
        || (len >= 3u && strcmp(path + len - 3u, "/..") == 0);
}

static bool fuzz_holds(const char *outer, const char *inner) {
    size_t len = strlen(outer);
    return strlen(inner) > len && memcmp(outer, inner, len) == 0 && inner[len] == '/';
}

static void fuzz_mounts(void) {
    for (uint32_t outer = 0; outer < fuzz_box.mount_count; outer++) {
        const boxargs_mount *mount = &fuzz_box.mounts[outer];
        fuzz_require(!fuzz_climbs(mount->to) && (mount->from == NULL || !fuzz_climbs(mount->from)));
        for (uint32_t inner = 0; inner < fuzz_box.mount_count; inner++) {
            const boxargs_mount *second = &fuzz_box.mounts[inner];
            fuzz_require(!fuzz_holds(mount->to, second->to) || mount->access == BOXARGS_READ_ONLY || second->access != BOXARGS_READ_ONLY);
        }
    }
}

static void fuzz_accepted(char *const *command, const uint8_t *digest) {
    uint8_t second[BOXARGS_DIGEST_BYTES];
    size_t mounts;
    fuzz_require(boxargskit_is_sealed(&fuzz_list, &mounts));
    fuzz_require(mounts == fuzz_box.mount_count);
    fuzz_mounts();
    boxargskit_turn(&fuzz_box);
    fuzz_require(boxargs_make(&fuzz_again, &fuzz_box, command, NULL) == BOXARGS_FINE);
    fuzz_require(strcmp(boxargskit_lines(fuzz_lines, &fuzz_list), boxargskit_lines(fuzz_lines_again, &fuzz_again)) == 0);
    fuzz_require(boxargs_digest(&fuzz_box, fuzz_store, second) == BOXARGS_FINE);
    fuzz_require(memcmp(digest, second, sizeof second) == 0);
}

static void fuzz_record(const uint8_t *data, size_t size) {
    static char *const command[] = {"/program", "--share-net", NULL};
    fuzz_input input = {data, size};
    uint8_t digest[BOXARGS_DIGEST_BYTES];
    uint32_t mounts = fuzz_next(&input) % 7u;
    uint32_t pairs = fuzz_next(&input) % 5u;
    boxargs_refusal refusal;
    fuzz_fill(&input, mounts, pairs);
    refusal = boxargs_make(&fuzz_list, &fuzz_box, command, NULL);
    fuzz_require(boxargs_digest(&fuzz_box, fuzz_store, digest) == refusal);
    if (refusal == BOXARGS_FINE) {
        fuzz_accepted(command, digest);
    } else {
        fuzz_require(fuzz_list.count == 0u);
    }
}

static void fuzz_version(const uint8_t *data, size_t size) {
    static const char name[] = "bubblewrap ";
    static char text[FUZZ_TEXT];
    boxargs_versions versions;
    size_t len = size < sizeof text - sizeof name ? size : sizeof text - sizeof name;
    memcpy(text, name, sizeof name);
    if (len > 0u) {
        memcpy(text + sizeof name - 1u, data, len);
    }
    if (boxargs_version((core_str_t){text, sizeof name - 1u + len}, &versions) == BOXARGS_FINE) {
        fuzz_require(versions.found[0] > 0u || versions.found[1] >= 13u);
        fuzz_require(versions.found[0] > 0u || versions.found[1] > 13u || versions.found[2] >= 1u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_record(data, size);
    fuzz_version(data, size);
    return 0;
}
