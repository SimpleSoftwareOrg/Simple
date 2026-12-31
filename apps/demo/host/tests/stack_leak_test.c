#include <arpa/inet.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/file/demo_probe.h"
#include "apps/demo/file/demo_probe_one_so_bytes.h"
#include "apps/demo/file/demo_probe_two_so_bytes.h"
#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_own/posix_own.h"

enum {
    SLOT_ALIGN = 4096,
    PATH_ROOM = 1200,
    CREDS_ROOM = 512,
    WORD_COUNT = 8,
    FOLDER_MODE = 0700,
    CREDS_MODE = 0600,
    LIMIT_MS = 7000,
    HOST_SCAN_BYTES = 16384
};

typedef struct probe_page_slot {
    _Alignas(SLOT_ALIGN) unsigned char bytes[DEMO_PROBE_PAGE_ROOM_BYTES];
} probe_page_slot;

typedef struct leak_report {
    uint32_t stage;
    int32_t status;
    bool finished;
    bool back_mode;
    bool ordered_two;
    bool settled_failed;
    bool saw_old_span;
    bool checked_before;
    uint32_t visits[DEMO_PROBE_PHASES];
    uint32_t turn_visits;
    uint64_t control;
    uint64_t before_start;
    uint64_t seat;
    uint64_t told;
    uint64_t owned;
    uint64_t turn;
    uintptr_t stack_look;
} leak_report;

static probe_page_slot page_slots[DEMO_ROOMS];
static demo_probe_page_room room_copy;
static demo_probe_watch_room watch_copy;
static rootload_next loader;
static rootswap_port inner_port;
static pdl_span span_one;
static pdl_span span_two;
static leak_report child_report;
static bool stop_sent;
static bool clock_started;
static int32_t mem_fd = -1;
static uintptr_t stack_buf[HOST_SCAN_BYTES / sizeof(uintptr_t)];
static uint64_t start_ms;
static char data_dir[PATH_ROOM];
static char creds_path[PATH_ROOM];
static char port_text[16];

static uint16_t free_port(void) {
    struct sockaddr_in place = {.sin_family = AF_INET, .sin_addr = {.s_addr = htonl(INADDR_LOOPBACK)}};
    struct sockaddr plain;
    socklen_t size = sizeof plain;
    int32_t descriptor = socket(AF_INET, SOCK_STREAM, 0);
    bool found = false;
    memcpy(&plain, &place, sizeof plain);
    if (descriptor >= 0 && bind(descriptor, &plain, sizeof plain) == 0 && getsockname(descriptor, &plain, &size) == 0) {
        memcpy(&place, &plain, sizeof place);
        found = true;
    }
    if (descriptor >= 0) (void)close(descriptor);
    return found ? ntohs(place.sin_port) : 0;
}

static uint64_t count_in_span(const uintptr_t *words, uint32_t count, pdl_span span) {
    uint64_t hits = 0;
    if (span.start >= span.end) return 0;
    for (uint32_t index = 0; index < count; index++) {
        if (words[index] >= span.start && words[index] < span.end) hits++;
    }
    return hits;
}

static bool read_mem_exact(uintptr_t start, void *into, size_t bytes) {
    size_t done = 0;
    if (lseek(mem_fd, (off_t)start, SEEK_SET) != (off_t)start) return false;
    while (done < bytes) {
        const ssize_t chunk = read(mem_fd, (unsigned char *)into + done, bytes - done);
        if (chunk <= 0) return false;
        done += (size_t)chunk;
    }
    return true;
}

static uint64_t scan_below(uintptr_t top, const pdl_span *span) {
    const uintptr_t start = top - HOST_SCAN_BYTES;
    uint64_t hits = 0;
    if (mem_fd < 0 || top <= HOST_SCAN_BYTES || span->start >= span->end) return 0;
    if (!read_mem_exact(start, stack_buf, sizeof stack_buf)) return 0;
    for (uint32_t index = 0; index < HOST_SCAN_BYTES / sizeof(uintptr_t); index++) {
        const uintptr_t value = stack_buf[index];
        if (value >= span->start && value < span->end) hits++;
    }
    return hits;
}

static void read_room(uint8_t which) {
    memcpy(&room_copy, page_slots[which].bytes, sizeof room_copy);
}

static void read_watch(uint8_t which) {
    memcpy(&watch_copy, rootswap_memories[which].watch.room, sizeof watch_copy);
}

static bool write_credentials(uint16_t page_port) {
    static char text[CREDS_ROOM];
    int32_t length;
    FILE *file;
    bool whole;
    length = snprintf(text, sizeof text,
                      "ACCESS_MODE=log\nACCESS_ISSUER=https://issuer.invalid\nACCESS_AUDIENCE=connector\n"
                      "PAGE_PORT=%u\nPAGE_ORIGIN=https://page.example.org\n"
                      "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
                      page_port);
    if (length <= 0 || (size_t)length >= sizeof text) return false;
    file = fopen(creds_path, "wb");
    if (file == NULL) return false;
    whole = fwrite(text, 1, (size_t)length, file) == (size_t)length;
    return fclose(file) == 0 && whole && chmod(creds_path, CREDS_MODE) == 0;
}

static bool prepare_folders(void) {
    const order_kit_file one = {.bytes = demo_probe_one_so_bytes, .size = demo_probe_one_so_bytes_len, .number = 1};
    const uint16_t serve_port = free_port();
    const uint16_t page_port = free_port();
    if (serve_port == 0 || page_port == 0 || !order_kit_give(one)) return false;
    (void)snprintf(data_dir, sizeof data_dir, "%s/data", order_kit_folder);
    (void)snprintf(creds_path, sizeof creds_path, "%s/credentials", order_kit_folder);
    (void)snprintf(port_text, sizeof port_text, "%u", serve_port);
    (void)mkdir(data_dir, FOLDER_MODE);
    return write_credentials(page_port);
}

static void record_forward(void) {
    read_room(0);
    child_report.control = count_in_span(room_copy.words[DEMO_PROBE_SEAT], DEMO_PROBE_WORDS, span_one);
    read_room(1);
    read_watch(1);
    for (uint32_t phase = 0; phase < DEMO_PROBE_PHASES; phase++) child_report.visits[phase] = room_copy.visits[phase];
    child_report.turn_visits = watch_copy.visits;
    child_report.seat = count_in_span(room_copy.words[DEMO_PROBE_SEAT], DEMO_PROBE_WORDS, span_one);
    child_report.told = count_in_span(room_copy.words[DEMO_PROBE_TOLD], DEMO_PROBE_WORDS, span_one);
    child_report.owned = count_in_span(room_copy.words[DEMO_PROBE_OWNED], DEMO_PROBE_WORDS, span_one);
    child_report.turn = count_in_span(watch_copy.words[0], DEMO_PROBE_WORDS, span_one) +
                        count_in_span(watch_copy.words[1], DEMO_PROBE_WORDS, span_one);
    child_report.saw_old_span = span_one.start < span_one.end;
    child_report.finished = true;
}

static void record_back(void) {
    read_room(0);
    read_watch(0);
    for (uint32_t phase = 0; phase < DEMO_PROBE_PHASES; phase++) child_report.visits[phase] = room_copy.visits[phase];
    child_report.turn_visits = watch_copy.visits;
    child_report.told = count_in_span(room_copy.words[DEMO_PROBE_TOLD], DEMO_PROBE_WORDS, span_two);
    child_report.owned = count_in_span(room_copy.words[DEMO_PROBE_OWNED], DEMO_PROBE_WORDS, span_two);
    child_report.turn = count_in_span(watch_copy.words[0], DEMO_PROBE_WORDS, span_two) +
                        count_in_span(watch_copy.words[1], DEMO_PROBE_WORDS, span_two);
    child_report.saw_old_span = span_two.start < span_two.end;
    child_report.finished = true;
}

static void maybe_order_two(void) {
    const order_kit_file two = {.bytes = demo_probe_two_so_bytes, .size = demo_probe_two_so_bytes_len, .number = 2};
    if (child_report.ordered_two || loader.running != 0) return;
    read_watch(0);
    if (watch_copy.visits == 0) return;
    if (order_kit_give(two)) child_report.ordered_two = true;
}

static bool forward_done(void) {
    if (loader.running != 1 || rootswap_one.step != ROOTSWAP_LOOKING) return false;
    read_watch(1);
    return watch_copy.visits >= 2u;
}

static bool back_done(void) {
    if (!child_report.settled_failed || loader.running != 0 || rootswap_one.step != ROOTSWAP_LOOKING) return false;
    read_room(0);
    read_watch(0);
    return room_copy.visits[DEMO_PROBE_OWNED] >= 2u && watch_copy.visits >= 2u;
}

static void finish_child(bool ready) {
    if (stop_sent) return;
    if (ready && child_report.back_mode) record_back();
    else if (ready) record_forward();
    stop_sent = true;
    (void)raise(SIGTERM);
}

static rootswap_found wrapped_look(void *context, const rootswap_sight *sight, const root_config **config) {
    uintptr_t local_marker = 0;
    rootswap_found found;
    child_report.stack_look = pown_address(&local_marker);
    if (!clock_started) {
        clock_started = true;
        start_ms = sight->now_ms;
    }
    maybe_order_two();
    if (child_report.back_mode ? back_done() : forward_done()) {
        finish_child(true);
        return ROOTSWAP_NOTHING;
    }
    if (sight->now_ms - start_ms >= LIMIT_MS) {
        finish_child(false);
        return ROOTSWAP_NOTHING;
    }
    found = inner_port.look(context, sight, config);
    if (found == ROOTSWAP_FOUND && !pdl_range(&loader.files[1].file, &span_two)) span_two = (pdl_span){0};
    return found;
}

static bool wrapped_begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    if (!child_report.back_mode && !child_report.checked_before) {
        child_report.checked_before = true;
        child_report.before_start = scan_below(child_report.stack_look, &span_one);
    }
    return inner_port.begins(context, sight, place);
}

static bool wrapped_begun(void *context, evhost_left *left) {
    if (child_report.settled_failed && !child_report.checked_before) {
        child_report.checked_before = true;
        child_report.before_start = scan_below(child_report.stack_look, &span_two);
    }
    return inner_port.begun(context, left);
}

static bool wrapped_settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    if (child_report.back_mode && !child_report.settled_failed && how != NULL && how->end == ROOTSWAP_SWITCHED) {
        read_room(1);
        child_report.control = count_in_span(room_copy.words[DEMO_PROBE_SEAT], DEMO_PROBE_WORDS, span_two);
        child_report.settled_failed = true;
        return false;
    }
    return inner_port.settled(context, sight, how);
}

static bool load_initial(const rootload_host *host) {
    posix_fs_t data_fs = {0};
    ports_kfs_t data_port;
    const char *refusal;
    child_report.stage = 1;
    if (!prepare_folders()) return false;
    child_report.stage = 2;
    mem_fd = open("/proc/self/mem", O_RDONLY);
    if (mem_fd < 0 || !pown_open()) return false;
    child_report.stage = 3;
    if (posix_fs_open(&data_fs, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){data_dir, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    data_port = posix_fs_port(&data_fs);
    loader = (rootload_next){.host = host, .place = {.folder = order_kit_folder, .own_allowed = true}};
    child_report.stage = 4;
    refusal = rootload_answer_load(&loader, &data_port);
    if (refusal == NULL) {
        child_report.stage = 5;
        refusal = rootload_first(&loader);
    }
    posix_fs_close(&data_fs);
    if (refusal != NULL) return false;
    child_report.stage = 6;
    return pdl_range(&loader.files[0].file, &span_one);
}

static void write_and_exit(int32_t out_fd, int32_t code) {
    ssize_t wrote = write(out_fd, &child_report, sizeof child_report);
    (void)close(out_fd);
    _exit(wrote == (ssize_t)sizeof child_report ? code : 6);
}

static const rootload_host *probe_host(void) {
    static const rootload_pages probe_page_rooms[DEMO_ROOMS] = {
        {page_slots[0].bytes, DEMO_PROBE_PAGE_ROOM_BYTES},
        {page_slots[1].bytes, DEMO_PROBE_PAGE_ROOM_BYTES},
    };
    static const rootload_host host = {
        .program = "demo_host", .rooms = demo_rooms, .pages = demo_room_pages,
        .page_rooms = probe_page_rooms, .own_folder_allowed = true, .local_allowed = true,
    };
    return &host;
}

static void run_child(int32_t out_fd, bool back_mode) {
    static char word_program[] = "demo_host";
    static char word_serve[] = "serve";
    static char word_dir[] = "--dir";
    static char word_port[] = "--port";
    static char word_creds[] = "--credentials";
    char *word_list[WORD_COUNT] = {word_program, word_serve, word_dir, data_dir, word_port, port_text, word_creds, creds_path};
    const root_words words = {.count = WORD_COUNT, .words = word_list};
    rootswap_port port;
    child_report = (leak_report){.back_mode = back_mode};
    if (!load_initial(probe_host())) write_and_exit(out_fd, 2);
    child_report.stage = 7;
    inner_port = rootload_next_port(&loader);
    port = inner_port;
    port.look = wrapped_look;
    port.begins = wrapped_begins;
    port.begun = wrapped_begun;
    port.settled = wrapped_settled;
    child_report.status = rootswap_main(&loader.seats[loader.running].config, &port, &words);
    child_report.stage = 8;
    if (mem_fd >= 0) (void)close(mem_fd);
    write_and_exit(out_fd, 0);
}

static bool run_scenario(bool back_mode, leak_report *report) {
    int32_t pipe_fds[2] = {-1, -1};
    pid_t child;
    int32_t status = 0;
    size_t got = 0;
    memset(report, 0, sizeof *report);
    if (pipe(pipe_fds) != 0) return false;
    child = fork();
    if (child == 0) {
        (void)close(pipe_fds[0]);
        run_child(pipe_fds[1], back_mode);
    }
    (void)close(pipe_fds[1]);
    while (got < sizeof *report) {
        ssize_t chunk = read(pipe_fds[0], (unsigned char *)report + got, sizeof *report - got);
        if (chunk <= 0) break;
        got += (size_t)chunk;
    }
    (void)close(pipe_fds[0]);
    if (child <= 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0) return false;
    return got == sizeof *report;
}

static uint64_t pack_state(bool ran, const leak_report *report) {
    const uint64_t flags = (ran ? 1u : 0u) | (report->finished ? 2u : 0u) | (report->ordered_two ? 4u : 0u) |
                           (report->settled_failed ? 8u : 0u) | (report->saw_old_span ? 16u : 0u) |
                           (report->checked_before ? 32u : 0u);
    return (uint64_t)report->stage * 1000000u + (uint64_t)(uint32_t)report->status * 1000u + flags;
}

static uint64_t pack_visits(const leak_report *report) {
    return (uint64_t)(report->control > 0 ? 1u : 0u) * 10000u + (uint64_t)report->visits[DEMO_PROBE_SEAT] * 1000u +
           (uint64_t)report->visits[DEMO_PROBE_TOLD] * 100u + (uint64_t)report->visits[DEMO_PROBE_OWNED] * 10u +
           (uint64_t)(report->turn_visits >= 2u ? 1u : 0u);
}

static uint64_t pack_counts(const leak_report *report) {
    return report->before_start * 1000000000000ULL + report->seat * 1000000000ULL + report->told * 1000000ULL +
           report->owned * 1000ULL + report->turn;
}

static void t_forward_exchange_leaves_no_old_return_addresses(ctest_t *test) {
    leak_report report;
    const bool ran = run_scenario(false, &report);
    CHECK_EQ_U64(test, pack_state(ran, &report), 8000055u);
    CHECK_EQ_U64(test, pack_visits(&report), 11111u);
    CHECK_EQ_U64(test, pack_counts(&report), 0);
}

static void t_way_back_leaves_no_failed_return_addresses(ctest_t *test) {
    leak_report report;
    const bool ran = run_scenario(true, &report);
    CHECK_EQ_U64(test, pack_state(ran, &report), 8000063u);
    CHECK_EQ_U64(test, pack_visits(&report), 11221u);
    CHECK_EQ_U64(test, pack_counts(&report), 0);
}

CTEST_SUITE("stack_leak",
            {"forward_exchange_leaves_no_old_return_addresses", t_forward_exchange_leaves_no_old_return_addresses},
            {"way_back_leaves_no_failed_return_addresses", t_way_back_leaves_no_failed_return_addresses})
