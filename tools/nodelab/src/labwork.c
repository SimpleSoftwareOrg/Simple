#include "tools/nodelab/labwork.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "tools/nodelab/labdigest.h"
#include "tools/nodelab/labline.h"

enum { LABWORK_WORDS = 6, LABWORK_MORE_WORDS = 8, LABWORK_PATH = 1024, LABWORK_SHORT = 64, LABWORK_KEEPER = 4096 };
enum { LABWORK_MS_MOST = 3600000, LABWORK_CODE_MOST = 255, LABWORK_PAGE = 4096, LABWORK_MIB = 1048576, LABWORK_MODE = 0600 };

typedef struct labtask {
    core_str_t key;
    uint64_t node;
    uint64_t job;
    uint64_t lasts_ms;
    uint64_t code;
    uint64_t memory_mib;
    FILE *witness;
} labtask;

static posix_clock_t steady;
static volatile char memory[(size_t)LABWORK_MIB_MOST * LABWORK_MIB];

static int32_t complain(const char *what, int32_t code) {
    (void)fprintf(stderr, "labwork: %s\n", what);
    return code;
}

static bool number_of(const char *word, uint64_t most, uint64_t *number) {
    return core_parse_u64(core_str_from_cstr(word), number) && *number <= most;
}

static bool read_words(int32_t count, char **words, labtask *task) {
    if (count != LABWORK_WORDS && (count != LABWORK_MORE_WORDS || strcmp(words[6], "memory") != 0)) return false;
    if (count == LABWORK_MORE_WORDS && !number_of(words[7], LABWORK_MIB_MOST, &task->memory_mib)) return false;
    if (strcmp(words[2], "exclusive") != 0 && strcmp(words[2], "pure") != 0) return false;
    return number_of(words[1], INT64_MAX, &task->job) && number_of(words[3], LABWORK_MS_MOST, &task->lasts_ms)
        && number_of(words[4], LABWORK_CODE_MOST, &task->code);
}

static uint64_t now_ms(void) {
    ports_clock_t clock = posix_clock_port(&steady);
    return clock.ops->now_ms(clock.ctx);
}

static void wait_until(uint64_t end_ms) {
    for (uint64_t now = now_ms(); now < end_ms; now = now_ms()) (void)poll(NULL, 0, (int32_t)(end_ms - now));
}

static bool note(const labtask *task, const char *what, const char *name, uint64_t number) {
    int32_t len = fprintf(task->witness, "%s %.*s %" PRIu64 " %s=%" PRIu64, what, (int32_t)task->key.len, task->key.ptr, task->job, name, number);
    return len > 0;
}

static bool note_time(const labtask *task, uint64_t at_ms) {
    return fprintf(task->witness, " at=%" PRIu64 "\n", at_ms) > 0 && fflush(task->witness) == 0;
}

static bool note_start(const labtask *task, uint64_t at_ms) {
    return note(task, "start", "node", task->node) && fprintf(task->witness, " pid=%d", getpid()) > 0 && note_time(task, at_ms);
}

static bool take_alone(const labtask *task, const char *witness) {
    const char *slash = strrchr(witness, '/');
    static char path[LABWORK_PATH];
    core_buf_t into;
    int32_t alone;
    (void)core_buf_init(&into, path, sizeof path);
    core_buf_put(&into, witness, slash == NULL ? 0 : (size_t)(slash - witness) + 1);
    core_buf_put_str(&into, core_str_from_cstr("alone-"));
    core_buf_put_u64(&into, task->job);
    alone = core_buf_overflow(&into) ? -1 : open(path, O_RDWR | O_CREAT, LABWORK_MODE);
    if (alone < 0) return false;
    if (flock(alone, LOCK_EX | LOCK_NB) == 0) return true;
    return errno == EWOULDBLOCK && note(task, "twice", "node", task->node) && fputc('\n', task->witness) != EOF && fflush(task->witness) == 0;
}

static bool print_output(const labtask *task) {
    char text[LAB_OUTPUT_BYTES];
    core_buf_t output;
    (void)core_buf_init(&output, text, sizeof text);
    if (!labdigest_output(task->job, task->key, &output)) return false;
    return fwrite(text, 1, core_buf_len(&output), stdout) == core_buf_len(&output) && fflush(stdout) == 0;
}

int32_t labwork_run(int32_t count, char **words, core_str_t key, uint64_t node) {
    labtask task = {.key = key, .node = node};
    uint64_t start_ms;
    (void)posix_clock_init_real(&steady);
    start_ms = now_ms();
    if (!read_words(count, words, &task)) return complain("JOB pure|exclusive MS CODE WITNESS [memory MB]", LABWORK_REFUSED);
    task.witness = fopen(words[5], "ab");
    if (task.witness == NULL || !note_start(&task, start_ms)) return complain("the witness cannot be written", LABWORK_BROKEN);
    if (strcmp(words[2], "exclusive") == 0 && !take_alone(&task, words[5])) return complain("the lock beside the witness failed", LABWORK_BROKEN);
    for (size_t place = 0; place < task.memory_mib * LABWORK_MIB; place += LABWORK_PAGE) memory[place] = 1;
    wait_until(start_ms + task.lasts_ms);
    if (!print_output(&task) || !note(&task, "end", "code", task.code) || !note_time(&task, now_ms())) {
        return complain("the output or the witness cannot be written", LABWORK_BROKEN);
    }
    return (int32_t)task.code;
}

static bool read_kernel(const char *path, char *text, size_t capacity, core_str_t *found) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) return false;
    *found = (core_str_t){text, fread(text, 1, capacity, stream)};
    (void)fclose(stream);
    return found->len < capacity;
}

bool labwork_key(int32_t keeper, core_str_t *key) {
    static char text[LABWORK_KEEPER];
    char path[LABWORK_SHORT];
    core_str_t words[3] = {{"", 0}, {"", 0}, {"", 0}};
    core_str_t rest;
    uint64_t placed;
    (void)snprintf(path, sizeof path, "/proc/%d/cmdline", keeper);
    if (!read_kernel(path, text, sizeof text, &rest)) return false;
    while (rest.len > 0) {
        words[0] = words[1];
        words[1] = words[2];
        (void)core_str_split_once(rest, (core_str_t){"", 1}, &words[2], &rest);
    }
    *key = words[2];
    return core_str_eq(words[0], core_str_from_cstr("start")) && labline_key(*key, &placed);
}

int32_t labwork_main(int32_t count, char **words) {
    char text[LABWORK_SHORT];
    core_str_t host;
    core_str_t key;
    uint64_t node;
    if (!read_kernel("/proc/sys/kernel/hostname", text, sizeof text, &host) || !core_parse_u64(core_str_trim(host), &node)) {
        return complain("the host name is not the number of a node", LABWORK_REFUSED);
    }
    if (!labwork_key(getppid(), &key)) return complain("the parent is no keeper: ... start DIR KEY", LABWORK_REFUSED);
    return labwork_run(count, words, key, node);
}
