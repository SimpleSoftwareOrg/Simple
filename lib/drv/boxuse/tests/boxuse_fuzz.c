#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/boxuse/boxuse.h"

enum { FUZZ_DISKS = 3, FUZZ_COLUMNS = 4, FUZZ_SAMPLES = 8, FUZZ_WILD_SAMPLES = 200, FUZZ_TEXT = 1024, FUZZ_NUMBER_BYTES = 8 };
enum { FUZZ_WORDS = 16, FUZZ_KIB = 1024, FUZZ_US = 1000, FUZZ_PARTS = 20 };

typedef enum fuzz_file { FUZZ_CPU = 0, FUZZ_PEAK, FUZZ_LIMIT, FUZZ_STOPS, FUZZ_STAT, FUZZ_NET, FUZZ_DISK, FUZZ_FILES } fuzz_file;

typedef struct fuzz_moment {
    uint64_t value[FUZZ_FILES];
    uint64_t second[FUZZ_FILES];
    uint64_t disk[FUZZ_DISKS][FUZZ_COLUMNS];
    uint32_t missing;
} fuzz_moment;

typedef struct fuzz_world {
    const uint8_t *data;
    size_t size;
    size_t used;
    uint64_t further;
    fuzz_moment start;
    fuzz_moment now;
    const fuzz_moment *moment;
    uint64_t samples[FUZZ_SAMPLES];
    uint32_t sampled;
    bool wild;
} fuzz_world;

typedef struct fuzz_total {
    uint64_t amount;
    bool known;
} fuzz_total;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const paths[FUZZ_FILES] = {
    "/groups/box/cpu.stat",      "/groups/box/memory.peak", "/groups/box/memory.max", "/groups/box/memory.events",
    "/groups/box/memory.stat",   "/proc/71/net/dev",        "/groups/box/io.stat",
};
static fuzz_world world;
static boxuse use;
static char text[FUZZ_TEXT];

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t next(void) {
    if (world.used < world.size) {
        world.further = world.further * 31u + world.data[world.used];
        return world.data[world.used++];
    }
    world.further = world.further * 6364136223846793005u + 1442695040888963407u;
    return (world.further >> 56u) & 0xffu;
}

static uint64_t next_number(void) {
    uint32_t shift = next() % 64u;
    uint64_t number = 0;
    for (uint32_t place = 0; place < FUZZ_NUMBER_BYTES; place++) {
        number = (number << 8u) | next();
    }
    return number >> shift;
}

static uint64_t next_after(uint64_t before) {
    uint64_t more = next_number();
    return next() < 230u && more <= UINT64_MAX - before ? before + more : more;
}

static size_t print_disks(void) {
    static const char *const names[FUZZ_DISKS] = {"259:0", "8:16", "253:0"};
    size_t used = 0;
    for (uint32_t place = 0; place < FUZZ_DISKS; place++) {
        const uint64_t *disk = world.moment->disk[place];
        used += (size_t)snprintf(text + used, sizeof text - used, "%s rbytes=%llu wbytes=%llu ", names[place], (unsigned long long)disk[0],
                                 (unsigned long long)disk[1]);
        used += (size_t)snprintf(text + used, sizeof text - used, "rios=%llu wios=%llu dbytes=0 dios=0\n", (unsigned long long)disk[2],
                                 (unsigned long long)disk[3]);
    }
    return used;
}

static size_t print_file(uint32_t file) {
    unsigned long long value = world.moment->value[file];
    unsigned long long second = world.moment->second[file];
    switch (file) {
    case FUZZ_CPU: return (size_t)snprintf(text, sizeof text, "usage_usec %llu\nuser_usec %llu\n", value, second);
    case FUZZ_STOPS: return (size_t)snprintf(text, sizeof text, "oom 9\noom_kill %llu\noom_group_kill %llu\n", value, second);
    case FUZZ_STAT: return (size_t)snprintf(text, sizeof text, "anon %llu\nfile 5\nshmem %llu\n", value, second);
    case FUZZ_NET:
        return (size_t)snprintf(text, sizeof text,
                                "head | of | it\n lo: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16\n"
                                "eth0: %llu 0 0 0 0 0 0 0 %llu 0 0 0 0 0 0 0\n",
                                value, second);
    case FUZZ_DISK: return print_disks();
    default: return (size_t)snprintf(text, sizeof text, "%llu\n", value);
    }
}

static size_t print_wild(void) {
    static const char *const words[FUZZ_WORDS] = {
        "\n", "usage_usec ", "oom_kill ", "anon ", "\nshmem ", "eth0: ", "259:0 ", "8:16 ", "rbytes=1 wbytes=2 rios=3 wios=4\n", "max\n",
        "18446744073709551615", "4398046510080", " 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16\n", "253:0 rbytes=", "7", " ",
    };
    size_t used = 0;
    uint32_t count = next() % 12u;
    for (uint32_t place = 0; place < count; place++) {
        uint8_t choice = next();
        if (choice < 240u) {
            used += (size_t)snprintf(text + used, sizeof text - used, "%s", words[choice % FUZZ_WORDS]);
        } else {
            text[used++] = (char)next();
        }
    }
    return used;
}

static int64_t give(size_t length, char *bytes, size_t capacity) {
    size_t given = length < capacity ? length : capacity;
    memset(bytes, '9', capacity);
    memcpy(bytes, text, given);
    return (int64_t)given;
}

static int64_t read_device(const char *path) {
    if (world.wild && next() > 250u) {
        return -EIO;
    }
    if (strcmp(path, "/sys/dev/block/259:0/device/uevent") == 0 || strcmp(path, "/sys/dev/block/8:16/device/uevent") == 0) {
        return 0;
    }
    return strcmp(path, "/sys/dev/block/253:0/uevent") == 0 ? 0 : -ENOENT;
}

static int64_t fuzz_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    require(ctx == &world && capacity > 0);
    if (strncmp(path, "/sys/dev/block/", 15) == 0) {
        return read_device(path);
    }
    for (uint32_t file = 0; file < FUZZ_FILES; file++) {
        if (strcmp(path, paths[file]) == 0) {
            if ((world.moment->missing >> file & 1u) != 0u) {
                return -ENOENT;
            }
            return give(world.wild ? print_wild() : print_file(file), bytes, capacity);
        }
    }
    abort();
}

static void draw_moments(void) {
    for (uint32_t file = 0; file < FUZZ_FILES; file++) {
        world.start.value[file] = next_number();
        world.start.second[file] = next_number();
        world.now.value[file] = next_after(world.start.value[file]);
        world.now.second[file] = next_after(world.start.second[file]);
    }
    for (uint32_t place = 0; place < FUZZ_DISKS * FUZZ_COLUMNS; place++) {
        uint64_t *before = &world.start.disk[place / FUZZ_COLUMNS][place % FUZZ_COLUMNS];
        *before = next_number();
        world.now.disk[place / FUZZ_COLUMNS][place % FUZZ_COLUMNS] = next_after(*before);
    }
    world.start.value[FUZZ_PEAK] = next() < 128u ? 0u : world.start.value[FUZZ_PEAK];
    world.now.value[FUZZ_LIMIT] = next() < 200u ? next_after(world.now.value[FUZZ_PEAK]) : world.now.value[FUZZ_LIMIT];
    world.now.value[FUZZ_STOPS] = next() < 128u ? world.start.value[FUZZ_STOPS] : world.now.value[FUZZ_STOPS];
    world.start.missing = next() & next() & next();
    world.now.missing = next() & next() & next();
}

static void take_samples(void) {
    uint32_t count = next() % (world.wild ? FUZZ_WILD_SAMPLES : FUZZ_SAMPLES + 1u);
    for (uint32_t place = 0; place < count; place++) {
        uint64_t own = next_number();
        uint64_t shared = next_number();
        world.now.value[FUZZ_STAT] = own;
        world.now.second[FUZZ_STAT] = shared;
        boxuse_sample(&use);
        if (!world.wild && (world.now.missing >> FUZZ_STAT & 1u) == 0u) {
            world.samples[world.sampled++] = own > UINT64_MAX - shared ? UINT64_MAX : own + shared;
        }
    }
    require(use.kept <= BOXUSE_SAMPLES);
}

static bool both_read(fuzz_file file) {
    return ((world.start.missing | world.now.missing) >> file & 1u) == 0u;
}

static fuzz_total grown(uint64_t before, uint64_t after, bool known) {
    return (fuzz_total){known && after >= before ? after - before : 0u, known && after >= before};
}

static fuzz_total grown_pair(const uint64_t before[2], const uint64_t after[2], bool known) {
    bool fits = before[0] <= UINT64_MAX - before[1] && after[0] <= UINT64_MAX - after[1];
    return grown(before[0] + before[1], after[0] + after[1], known && fits);
}

static fuzz_total expected_disk(uint32_t column) {
    fuzz_total first = grown_pair(&world.start.disk[0][column], &world.now.disk[0][column], both_read(FUZZ_DISK));
    fuzz_total last = grown_pair(&world.start.disk[1][column], &world.now.disk[1][column], both_read(FUZZ_DISK));
    return (fuzz_total){first.amount + last.amount, first.known && last.known && first.amount <= UINT64_MAX - last.amount};
}

static fuzz_total expected_network(void) {
    const uint64_t before[2] = {world.start.value[FUZZ_NET], world.start.second[FUZZ_NET]};
    const uint64_t after[2] = {world.now.value[FUZZ_NET], world.now.second[FUZZ_NET]};
    return grown_pair(before, after, both_read(FUZZ_NET));
}

static void sort_samples(void) {
    for (uint32_t end = world.sampled; end > 1; end--) {
        for (uint32_t place = 1; place < end; place++) {
            uint64_t left = world.samples[place - 1u];
            if (left > world.samples[place]) {
                world.samples[place - 1u] = world.samples[place];
                world.samples[place] = left;
            }
        }
    }
}

static fuzz_total expected_memory(void) {
    uint64_t peak = world.now.value[FUZZ_PEAK];
    uint64_t limit = world.now.value[FUZZ_LIMIT];
    uint64_t old_peak = world.start.value[FUZZ_PEAK];
    fuzz_total stops = grown(world.start.value[FUZZ_STOPS], world.now.value[FUZZ_STOPS], both_read(FUZZ_STOPS));
    if (!both_read(FUZZ_PEAK) || (world.now.missing >> FUZZ_LIMIT & 1u) != 0u || (old_peak != 0u && peak <= old_peak)) {
        return (fuzz_total){0, false};
    }
    if ((limit > peak && limit - peak > limit / FUZZ_PARTS) || stops.amount > 0u) {
        return (fuzz_total){peak, true};
    }
    return stops.known && world.sampled > 0u ? (fuzz_total){world.samples[world.sampled - 1u], true} : (fuzz_total){0, false};
}

static void check(uint32_t figure, bool known, fuzz_total total, uint64_t unit) {
    uint64_t units = total.amount / unit + (total.amount % unit > 0u);
    bool fits = total.known && units < BOXUSE_UNKNOWN;
    require(known == (figure != BOXUSE_UNKNOWN));
    require(world.wild || (fits ? figure == units : figure == BOXUSE_UNKNOWN));
}

static void check_report(uint64_t run_ms, uint64_t space_bytes) {
    fuzz_total processor = grown(world.start.value[FUZZ_CPU], world.now.value[FUZZ_CPU], both_read(FUZZ_CPU));
    fuzz_total rest = {0, false};
    boxuse_figures got;
    boxuse_report(&use, run_ms, space_bytes, &got);
    sort_samples();
    if (world.sampled > 0u) {
        rest = (fuzz_total){world.samples[(world.sampled - 1u) / 2u], true};
    }
    check(got.run_ms, (got.known & BOXUSE_RUN) != 0u, (fuzz_total){run_ms, true}, 1);
    check(got.processor_ms, (got.known & BOXUSE_PROCESSOR) != 0u, processor, FUZZ_US);
    check(got.memory_kib, (got.known & BOXUSE_MEMORY) != 0u, expected_memory(), FUZZ_KIB);
    check(got.space_kib, (got.known & BOXUSE_SPACE) != 0u, (fuzz_total){space_bytes, true}, FUZZ_KIB);
    check(got.disk_operations, (got.known & BOXUSE_OPERATIONS) != 0u, expected_disk(2), 1);
    check(got.disk_kib, (got.known & BOXUSE_DISK) != 0u, expected_disk(0), FUZZ_KIB);
    check(got.network_kib, (got.known & BOXUSE_NETWORK) != 0u, expected_network(), FUZZ_KIB);
    check(got.rest_kib, (got.known & BOXUSE_REST) != 0u, rest, FUZZ_KIB);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const boxuse_sys sys = {fuzz_read};
    const boxuse_config config = {&sys, &world, core_str_from_cstr("/groups/box"), core_str_from_cstr("/proc/71/net/dev"), core_str_from_cstr("eth0")};
    uint64_t run_ms;
    uint64_t space_bytes;
    world = (fuzz_world){.data = data, .size = size};
    world.wild = next() % 2u == 1u;
    world.moment = &world.start;
    draw_moments();
    run_ms = next_number();
    space_bytes = next_number();
    require(boxuse_begin(&use, &config));
    world.moment = &world.now;
    take_samples();
    check_report(run_ms, space_bytes);
    return 0;
}
