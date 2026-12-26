#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxargs/tests/boxargskit.h"

enum { FIELDS = 15, STATES = FIELDS + 1 };

typedef struct digest {
    uint8_t bytes[BOXARGS_DIGEST_BYTES];
} digest;

_Static_assert(sizeof(boxargs_limits) == 5u * sizeof(uint64_t), "a new limit needs a case in change_limits");
_Static_assert(sizeof(boxargs_mount) == 4u * sizeof(uint64_t), "a new field of a mount needs a case in change_mount");
_Static_assert(sizeof(boxargs_pair) == 2u * sizeof(char *), "a new field of a pair needs a case in change_rest");
_Static_assert(sizeof(boxargs) == sizeof(char *) + sizeof(boxargs_limits) + BOXARGS_MOUNTS * sizeof(boxargs_mount)
                                      + BOXARGS_PAIRS * sizeof(boxargs_pair) + 2u * sizeof(uint32_t),
               "a new field of the box needs a case in change_rest");

static const char script_text[] =
    "box 1\ncpu_ms 60000\nwall_ms 60000\nmemory_bytes 2147483648\nprocesses 256\nopen_files 1024\nwork 9:/tree/lib\n"
    "read-only 0 8:/history 19:/srv/work/7/history\nmemory 268435456 4:/tmp 0:\nwritable 0 5:/tree 16:/srv/work/7/tree\n"
    "read-only 0 4:/usr 4:/usr\nvalue 4:HOME 4:/tmp\nvalue 4:PATH 8:/usr/bin\n";

static boxargs box;
static char store[BOXARGS_STORE];
static digest digests[STATES];

static digest digest_of(ctest_t *test) {
    digest sum;
    CHECK_EQ_U64(test, boxargs_digest(&box, store, sum.bytes), BOXARGS_FINE);
    return sum;
}

static bool same(const digest *left, const digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

static void t_the_digest_is_over_the_whole_record(ctest_t *test) {
    static const digest fixed = {{
        0x72, 0xa2, 0xff, 0xeb, 0x6b, 0xa8, 0x88, 0x95, 0x5d, 0xff, 0x7e, 0xba, 0x1b, 0x68, 0x11, 0xd0,
        0x53, 0xeb, 0x53, 0x26, 0xd0, 0x55, 0xc1, 0xd0, 0x47, 0x51, 0x50, 0x18, 0xca, 0xd9, 0xb1, 0x1f,
    }};
    digest sum;
    boxargskit_script(&box);
    sum = digest_of(test);
    CHECK_EQ_STR(test, store, script_text);
    CHECK_EQ_MEM(test, sum.bytes, sizeof sum.bytes, fixed.bytes, sizeof fixed.bytes);
}

static void change_limits(uint32_t field) {
    switch (field) {
        case 0: box.limits.cpu_ms++; break;
        case 1: box.limits.wall_ms++; break;
        case 2: box.limits.memory_bytes++; break;
        case 3: box.limits.processes++; break;
        default: box.limits.open_files++; break;
    }
}

static void change_mount(uint32_t field) {
    switch (field) {
        case 5: box.mounts[2].from = "/usr2"; break;
        case 6: box.mounts[2].to = "/usr2"; break;
        case 7: box.mounts[2].access = BOXARGS_WRITABLE; break;
        case 8: box.mounts[3].size++; break;
        default: box.mount_count--; break;
    }
}

static void change_rest(uint32_t field) {
    switch (field) {
        case 10: box.work = "/tree"; break;
        case 11: box.pairs[0].name = "PATH2"; break;
        case 12: box.pairs[0].value = "/usr/bin2"; break;
        case 13: box.pair_count--; break;
        default: box.pair_count = 0; break;
    }
}

static void change(uint32_t field) {
    if (field < 5u) {
        change_limits(field);
    } else if (field < 10u) {
        change_mount(field);
    } else {
        change_rest(field);
    }
}

static void t_every_field_changes_the_digest(ctest_t *test) {
    for (uint32_t state = 0; state < STATES; state++) {
        boxargskit_script(&box);
        if (state > 0u) {
            change(state - 1u);
        }
        digests[state] = digest_of(test);
        for (uint32_t before = 0; before < state; before++) {
            CHECK(test, !same(&digests[state], &digests[before]));
        }
    }
}

static void differ(ctest_t *test, const char *what) {
    digest first = digests[0];
    digest second = digest_of(test);
    CHECK_EQ_STR(test, same(&first, &second) ? what : "", "");
    digests[0] = second;
}

static void t_a_border_between_two_fields_cannot_move(ctest_t *test) {
    boxargskit_script(&box);
    box.pairs[0] = (boxargs_pair){"AB", "C"};
    digests[0] = digest_of(test);
    box.pairs[0] = (boxargs_pair){"A", "BC"};
    differ(test, "name and value");
    box.pairs[1] = (boxargs_pair){"B", "1\nvalue 1:C 1:2"};
    differ(test, "a line break in a value");
    box.pairs[1] = (boxargs_pair){"B", "1"};
    box.pairs[2] = (boxargs_pair){"C", "2"};
    box.pair_count = 3;
    differ(test, "one value and two");
}

static void t_the_same_box_has_the_same_digest(ctest_t *test) {
    digest sum;
    boxargskit_step(&box);
    digests[0] = digest_of(test);
    boxargskit_turn(&box);
    CHECK_EQ_STR(test, box.pairs[0].name, "EMPTY");
    sum = digest_of(test);
    CHECK(test, same(&sum, &digests[0]));
    box.mounts[box.mount_count] = (boxargs_mount){.from = "/unused", .to = "/unused", .access = BOXARGS_READ_ONLY};
    sum = digest_of(test);
    CHECK(test, same(&sum, &digests[0]));
}

static void t_a_refused_box_has_no_digest(ctest_t *test) {
    static const digest zeros;
    digest sum;
    memset(&sum, 1, sizeof sum);
    boxargskit_script(&box);
    box.limits.wall_ms = 0;
    CHECK_EQ_U64(test, boxargs_digest(&box, store, sum.bytes), BOXARGS_NO_LIMIT);
    CHECK(test, same(&sum, &zeros));
}

CTEST_SUITE("boxargs_digest", {"the_digest_is_over_the_whole_record", t_the_digest_is_over_the_whole_record},
            {"every_field_changes_the_digest", t_every_field_changes_the_digest},
            {"a_border_between_two_fields_cannot_move", t_a_border_between_two_fields_cannot_move},
            {"the_same_box_has_the_same_digest", t_the_same_box_has_the_same_digest},
            {"a_refused_box_has_no_digest", t_a_refused_box_has_no_digest})
