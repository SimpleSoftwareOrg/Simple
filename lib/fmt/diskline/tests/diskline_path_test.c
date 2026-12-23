#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/diskline/diskline.h"

static char dkpath_room[DISKLINE_MAX * 2 + 16];
static diskline dkpath_parsed;
static diskline dkpath_zero;
static core_buf_t dkpath_buf;
static char dkpath_bad_len[DISKLINE_PATH_MAX + 2];

static const char *const dkpath_refused_lines[] = {
    "dk1 F 0 0 53687091200 107374182400 10737418240 .\n",
    "dk1 F 0 0 1 2 0 // .\n",
    "dk1 F 0 0 1 2 0 srv/data .\n",
    "dk1 F 0 0 1 2 0 /srv/data/ .\n",
    "dk1 F 0 0 1 2 0 /a//b .\n",
    "dk1 F 0 0 1 2 0 /./a .\n",
    "dk1 F 0 0 1 2 0 /a/. .\n",
    "dk1 F 0 0 1 2 0 /../a .\n",
    "dk1 F 0 0 1 2 0 /a/.. .\n",
    "dk1 F 0 0 1 2 0 /a%00b .\n",
    "dk1 F 0 0 1 2 0 /a:b .\n",
    "dk1 F 0 0 1 2 0 /a%3Ab .\n",
    "dk1 F 0 0 1 2 0 /a%2Fb .\n",
    "dk1 F 0 0 1 2 0 /%41 .\n",
    "dk1 F 0 0 1 2 0 /%61 .\n",
    "dk1 F 0 0 1 2 0 /%30 .\n",
    "dk1 F 0 0 1 2 0 /%2E .\n",
    "dk1 F 0 0 1 2 0 /%5F .\n",
    "dk1 F 0 0 1 2 0 /%2D .\n",
    "dk1 F 0 0 1 2 0 /a%2f .\n",
    "dk1 F 0 0 1 2 0 /a%0a .\n",
    "dk1 F 0 0 1 2 0 /a%2b .\n",
    "dk1 F 0 0 1 2 0 /a%2 .\n",
    "dk1 F 0 0 1 2 0 /a% .\n",
    "dk1 F 0 0 1 2 0 /a\tb .\n",
    "dk1 F 0 0 1 2 0 /aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa .\n",
};

static bool dkpath_same(const diskline *left, const diskline *right) {
    return memcmp(left, right, sizeof *left) == 0;
}

static bool dkpath_roundtrip(ctest_t *test, const diskline *value) {
    core_str_t written;
    if (!core_buf_init(&dkpath_buf, dkpath_room, sizeof dkpath_room)) {
        return false;
    }
    if (!diskline_write(&dkpath_buf, value)) {
        return false;
    }
    written = core_buf_str(&dkpath_buf);
    memset(&dkpath_parsed, 0x5A, sizeof dkpath_parsed);
    CHECK(test, diskline_read(written, &dkpath_parsed));
    CHECK(test, dkpath_same(value, &dkpath_parsed));
    return true;
}

static void dkpath_init_free(diskline *item, uint8_t state, const uint8_t *path, uint8_t len) {
    memset(item, 0, sizeof *item);
    item->kind = DISKLINE_FREE;
    item->state = state;
    item->size_bytes = state == DISKLINE_STATE_WHOLE ? 100u : 0u;
    item->free_bytes = state == DISKLINE_STATE_WHOLE ? 50u : 0u;
    item->floor_bytes = 10u;
    item->path_len = len;
    if (len > 0u) {
        memcpy(item->path, path, len);
    }
}

static void dkpath_refuse_write(ctest_t *test, const diskline *item) {
    CHECK(test, core_buf_init(&dkpath_buf, dkpath_room, sizeof dkpath_room));
    CHECK(test, !diskline_write(&dkpath_buf, item));
    CHECK_EQ_U64(test, core_buf_len(&dkpath_buf), 0u);
}

static void dkpath_test_roundtrip_short_and_plain(ctest_t *test) {
    diskline item;
    uint8_t plain[DISKLINE_PATH_MAX];
    const uint8_t short_path[] = "/a";
    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, short_path, 2u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 0 50 100 10 /a .\n");

    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, short_path, 1u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 0 50 100 10 / .\n");

    dkpath_init_free(&item, DISKLINE_STATE_UNREAD, short_path, 2u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 2 0 0 10 /a .\n");

    memset(plain, 'a', sizeof plain);
    plain[0] = '/';
    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, plain, DISKLINE_PATH_MAX);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_U64(test, item.path_len, DISKLINE_PATH_MAX);
}

static void dkpath_test_longest_escaped_free(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FREE;
    item.root = DISKLINE_ROOT_MAX;
    item.state = DISKLINE_STATE_WHOLE;
    item.free_bytes = UINT64_MAX;
    item.size_bytes = UINT64_MAX;
    item.floor_bytes = UINT64_MAX;
    item.path_len = DISKLINE_PATH_MAX;
    item.path[0] = '/';
    memset(item.path + 1u, 0x01, DISKLINE_PATH_MAX - 1u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_U64(test, core_buf_len(&dkpath_buf), 266u);
    CHECK_EQ_U64(test, core_buf_len(&dkpath_buf), DISKLINE_LONGEST_FREE);
}

static void dkpath_test_special_chars_and_dash(ctest_t *test) {
    diskline item;
    const uint8_t dash_path[] = "/-";
    const uint8_t dots_path[] = "/.../a.b_c-d";
    const uint8_t space_path[] = "/my dir/sub dir";
    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, dash_path, 2u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 0 50 100 10 /- .\n");

    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, dots_path, 12u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 0 50 100 10 /.../a.b_c-d .\n");

    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, space_path, 15u);
    CHECK(test, dkpath_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&dkpath_buf), "dk1 F 0 0 50 100 10 /my%20dir/sub%20dir .\n");
}

static void dkpath_test_refused_read_and_zero(ctest_t *test) {
    size_t count = sizeof dkpath_refused_lines / sizeof dkpath_refused_lines[0];
    memset(&dkpath_zero, 0, sizeof dkpath_zero);
    for (size_t index = 0u; index < count; index++) {
        core_str_t text = core_str_from_cstr(dkpath_refused_lines[index]);
        memset(&dkpath_parsed, 0xA5, sizeof dkpath_parsed);
        CHECK(test, !diskline_read(text, &dkpath_parsed));
        CHECK(test, dkpath_same(&dkpath_parsed, &dkpath_zero));
    }
}

static void dkpath_test_refused_write_rules(ctest_t *test) {
    static const char *const bad_paths[] = {
        "//",
        "srv/data",
        "/srv/data/",
        "/a//b",
        "/./a",
        "/a/.",
        "/../a",
        "/a/..",
        "/a:b",
    };
    diskline item;
    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, (const uint8_t *)"/a", 0u);
    dkpath_refuse_write(test, &item);
    for (size_t index = 0u; index < sizeof bad_paths / sizeof bad_paths[0]; index++) {
        size_t len = strlen(bad_paths[index]);
        dkpath_init_free(&item, DISKLINE_STATE_WHOLE, (const uint8_t *)bad_paths[index], (uint8_t)(len & UINT8_MAX));
        dkpath_refuse_write(test, &item);
    }
}

static void dkpath_test_refused_write_nul_and_65(ctest_t *test) {
    diskline item;
    const uint8_t nul_path[] = {'/', 'a', 0, 'b'};
    dkpath_init_free(&item, DISKLINE_STATE_WHOLE, nul_path, sizeof nul_path);
    dkpath_refuse_write(test, &item);

    memset(dkpath_bad_len, 'a', sizeof dkpath_bad_len);
    dkpath_bad_len[0] = '/';
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FREE;
    item.size_bytes = 2u;
    item.free_bytes = 1u;
    item.path_len = DISKLINE_PATH_MAX + 1u;
    memcpy(item.path, dkpath_bad_len, DISKLINE_PATH_MAX);
    dkpath_refuse_write(test, &item);
}

static void dkpath_init_non_free(diskline *item, diskline_kind kind) {
    memset(item, 0, sizeof *item);
    item->kind = kind;
    if (kind == DISKLINE_SIZE || kind == DISKLINE_FOUND || kind == DISKLINE_GONE) {
        item->number = 1u;
    }
    if (kind == DISKLINE_SIZE || kind == DISKLINE_FOUND) {
        item->name_len = 1u;
        item->name[0] = 'a';
    }
}

static void dkpath_test_other_kinds_refuse_path(ctest_t *test) {
    static const diskline_kind kinds[] = {
        DISKLINE_SIZE,
        DISKLINE_FOUND,
        DISKLINE_GONE,
        DISKLINE_END,
    };
    diskline item;
    for (size_t index = 0u; index < sizeof kinds / sizeof kinds[0]; index++) {
        dkpath_init_non_free(&item, kinds[index]);
        CHECK(test, core_buf_init(&dkpath_buf, dkpath_room, sizeof dkpath_room));
        CHECK(test, diskline_write(&dkpath_buf, &item));
        item.path_len = 2u;
        item.path[0] = '/';
        item.path[1] = 'a';
        dkpath_refuse_write(test, &item);
        item.path_len = 0u;
        item.path[0] = 0u;
        item.path[1] = 0u;
        item.path[DISKLINE_PATH_MAX - 1u] = 'x';
        dkpath_refuse_write(test, &item);
    }
}

CTEST_SUITE(
    "diskline_path",
    {"roundtrip_short_and_plain", dkpath_test_roundtrip_short_and_plain},
    {"longest_escaped_free", dkpath_test_longest_escaped_free},
    {"special_chars_and_dash", dkpath_test_special_chars_and_dash},
    {"refused_read_and_zero", dkpath_test_refused_read_and_zero},
    {"refused_write_rules", dkpath_test_refused_write_rules},
    {"refused_write_nul_and_65", dkpath_test_refused_write_nul_and_65},
    {"other_kinds_refuse_path", dkpath_test_other_kinds_refuse_path})
