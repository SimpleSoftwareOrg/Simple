#include "lib/drv/agebox/tests/agebox_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <asm/fcntl.h>
#include <errno.h>
#include <string.h>

extern int64_t simproc_sys_read(void *ctx, int32_t descriptor, void *memory, size_t capacity);
extern int64_t simproc_sys_close(void *ctx, int64_t descriptor);
extern int64_t simproc_sys_write(void *ctx, int32_t descriptor, const void *memory, size_t length);

const char agebox_kit_file[] = "pretend age 1.4.0\n";
const uint8_t agebox_kit_digest[AGEBOX_DIGEST_BYTES] = {
    0xb6, 0x51, 0x8f, 0x60, 0x33, 0x06, 0x8f, 0x97, 0x5b, 0x26, 0x63, 0x15, 0x9e, 0x36, 0x33, 0x14,
    0xa0, 0x69, 0x65, 0x61, 0xb3, 0xcc, 0x96, 0xa0, 0x39, 0x26, 0x75, 0x41, 0x08, 0x08, 0x38, 0x88,
};
const char agebox_kit_plain[] = "planted-clear-bytes";
const size_t agebox_kit_plain_len = AGEBOX_KIT_PLAIN_LEN;
const char agebox_kit_locked[] = "age-encryption.org/v1\nLOCKED";
const size_t agebox_kit_locked_len = AGEBOX_KIT_LOCKED_LEN;
const char agebox_kit_opener_one[] = "age1pq1qqqq";
const char agebox_kit_opener_two[] = "age1pq1pppp";
const char agebox_kit_opener_three[] = "age1pq1zzzz";

static agebox_kit_state agebox_kit;
static simproc_chunk agebox_kit_lock_chunk;
static simproc_chunk agebox_kit_open_chunk;
static core_str_t agebox_kit_three_rows[3];

static void agebox_kit_note_open(const char *path, int32_t flags) {
    if (agebox_kit.open_count < AGEBOX_KIT_OPENS) {
        agebox_kit_open_note *note = &agebox_kit.opens[agebox_kit.open_count];
        size_t len = strlen(path);
        if (len >= sizeof note->path) {
            len = sizeof note->path - 1u;
        }
        memcpy(note->path, path, len);
        note->path[len] = '\0';
        note->flags = flags;
    }
    agebox_kit.open_count++;
}

static int64_t agebox_kit_open_call(void *context, const char *path, int32_t flags, int32_t mode) {
    const simproc *world = context;
    (void)mode;
    if (world->building >= 0) {
        return strcmp(path, "/dev/null") == 0 ? SIMPROC_NULL_FD : -(int64_t)ENOENT;
    }
    agebox_kit_note_open(path, flags);
    if (strncmp(path, "/sim/", 5) == 0) {
        agebox_kit.program_opens++;
        agebox_kit.program_pos = 0;
        return agebox_kit.open_error != 0 ? -(int64_t)agebox_kit.open_error : AGEBOX_KIT_PROGRAM_FD;
    }
    if (strcmp(path, "/empty") == 0) {
        agebox_kit.folder_opens++;
        return AGEBOX_KIT_FOLDER_FD;
    }
    return -(int64_t)ENOENT;
}

static int64_t agebox_kit_read_program(void *buffer, size_t capacity) {
    size_t left;
    size_t count;
    if (agebox_kit.read_error != 0) {
        return -(int64_t)agebox_kit.read_error;
    }
    left = agebox_kit.program_size - agebox_kit.program_pos;
    count = left < capacity ? left : capacity;
    if (agebox_kit.program_zeros) {
        memset(buffer, 0, count);
    } else if (count > 0u) {
        memcpy(buffer, agebox_kit.program_bytes + agebox_kit.program_pos, count);
    }
    agebox_kit.program_pos += count;
    return (int64_t)count;
}

static int64_t agebox_kit_read_call(void *context, int32_t descriptor, void *buffer, size_t capacity) {
    const simproc *world = context;
    if (world->building < 0 && descriptor == AGEBOX_KIT_PROGRAM_FD) {
        return agebox_kit_read_program(buffer, capacity);
    }
    return simproc_sys_read(context, descriptor, buffer, capacity);
}

static int64_t agebox_kit_close_call(void *context, int64_t descriptor) {
    const simproc *world = context;
    if (world->building < 0 && descriptor == AGEBOX_KIT_PROGRAM_FD) {
        agebox_kit.program_closes++;
        return 0;
    }
    if (world->building < 0 && descriptor == AGEBOX_KIT_FOLDER_FD) {
        agebox_kit.folder_closes++;
        return 0;
    }
    return simproc_sys_close(context, descriptor);
}

static uint32_t agebox_kit_scan_words(char *const words[]) {
    uint32_t count = 0;
    while (words != NULL && words[count] != NULL) {
        if (strstr(words[count], agebox_kit_plain) != NULL) {
            agebox_kit.saw_plain = true;
        }
        count++;
    }
    return count;
}

static int64_t agebox_kit_execve_call(void *context, const char *path, char *const argv[], char *const envp[]) {
    agebox_kit.last_args = agebox_kit_scan_words(argv);
    agebox_kit.last_envs = agebox_kit_scan_words(envp);
    return simproc_sys_execve(context, path, argv, envp);
}

static bool agebox_kit_child_has_output(simproc *world, int32_t descriptor) {
    const simproc_fd *entry;
    const simproc_pipe *pipe_entry;
    const simproc_child *child;
    if (descriptor < SIMPROC_FIRST_FD || descriptor >= SIMPROC_FIRST_FD + SIMPROC_FDS) {
        return false;
    }
    entry = &world->fds[descriptor - SIMPROC_FIRST_FD];
    if (entry->kind != SIMPROC_FD_WRITE || entry->pipe_index < 0 || entry->pipe_index >= SIMPROC_PIPES) {
        return false;
    }
    pipe_entry = &world->pipes[entry->pipe_index];
    if (!pipe_entry->input || pipe_entry->child < 0) {
        return false;
    }
    simproc_settle(world);
    child = simproc_child_of(world, world->children[pipe_entry->child].pid);
    return child != NULL && child->buffered[0] > 0u;
}

static int64_t agebox_kit_write_call(void *context, int32_t descriptor, const void *buffer, size_t length) {
    simproc *world = context;
    if (agebox_kit.holds_input && world->building < 0 && agebox_kit_child_has_output(world, descriptor)) {
        return -(int64_t)EAGAIN;
    }
    return simproc_sys_write(context, descriptor, buffer, length);
}

agebox_kit_state *agebox_kit_begin(uint64_t seed) {
    memset(&agebox_kit, 0, sizeof agebox_kit);
    agebox_kit.sys = *simproc_table();
    agebox_kit.sys.open = agebox_kit_open_call;
    agebox_kit.sys.read = agebox_kit_read_call;
    agebox_kit.sys.close = agebox_kit_close_call;
    agebox_kit.sys.execve = agebox_kit_execve_call;
    agebox_kit.sys.write = agebox_kit_write_call;
    agebox_kit.program_bytes = agebox_kit_file;
    agebox_kit.program_size = sizeof agebox_kit_file - 1u;
    simclock_init(&agebox_kit.clock, AGEBOX_KIT_START_MS);
    testfit_sure(simproc_init(&agebox_kit.world, simclock_port(&agebox_kit.clock), seed));
    return &agebox_kit;
}

void agebox_kit_add_program(const simproc_program *program) {
    testfit_sure(simproc_program_add(&agebox_kit.world, program));
}

static void add_unless_given(const simproc_program *program) {
    for (int32_t index = 0; index < agebox_kit.world.program_count; index++) {
        const simproc_program *given = &agebox_kit.world.programs[index];
        if (strcmp(given->path, program->path) == 0 && given->word != NULL && strcmp(given->word, program->word) == 0) return;
    }
    agebox_kit_add_program(program);
}

void agebox_kit_add_defaults(void) {
    simproc_program lock_prog;
    simproc_program open_prog;
    agebox_kit_lock_chunk = (simproc_chunk){0, agebox_kit_locked, AGEBOX_KIT_LOCKED_LEN, PPROC_STDOUT};
    agebox_kit_open_chunk = (simproc_chunk){0, agebox_kit_plain, AGEBOX_KIT_PLAIN_LEN, PPROC_STDOUT};
    lock_prog = (simproc_program){.path = "/sim/age", .word = "-r", .chunks = &agebox_kit_lock_chunk, .chunk_count = 1, .reads_input = true};
    open_prog = (simproc_program){.path = "/sim/age", .word = "-d", .chunks = &agebox_kit_open_chunk, .chunk_count = 1, .reads_input = true};
    add_unless_given(&lock_prog);
    add_unless_given(&open_prog);
}

agebox_config agebox_kit_config(void) {
    agebox_config config = {
        .sys = &agebox_kit.sys,
        .sys_context = &agebox_kit.world,
        .clock = simclock_port(&agebox_kit.clock),
        .pause = agebox_kit_pause,
        .pause_context = NULL,
        .program = "/sim/age",
        .own_opener = "/keys/own",
        .folder = "/empty",
    };
    memcpy(config.digest, agebox_kit_digest, sizeof config.digest);
    return config;
}

agebox_rc agebox_kit_init(void) {
    agebox_config config = agebox_kit_config();
    return agebox_init(&agebox_kit.box, &config);
}

void agebox_kit_pause(void *context, uint64_t milliseconds) {
    (void)context;
    simclock_advance(&agebox_kit.clock, milliseconds);
    if (agebox_kit.try_nested_open && agebox_kit.nested_rc == AGEBOX_OK) {
        agebox_room inner = {agebox_kit.nested_bytes, agebox_kit.nested_cap, 0};
        agebox_kit.nested_rc = agebox_open(&agebox_kit.box, core_str_from_cstr(agebox_kit_locked), &inner);
    }
}

uint64_t agebox_kit_now(void) {
    ports_clock_t clock = simclock_port(&agebox_kit.clock);
    return clock.ops->now_ms(clock.ctx);
}

bool agebox_kit_zero(const void *bytes, size_t len) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) {
        if (cursor[index] != 0u) {
            return false;
        }
    }
    return true;
}

bool agebox_kit_open_flags_clean(void) {
    int32_t bad = O_WRONLY | O_RDWR | O_CREAT;
    for (uint32_t index = 0; index < agebox_kit.open_count && index < AGEBOX_KIT_OPENS; index++) {
        if ((agebox_kit.opens[index].flags & bad) != 0) {
            return false;
        }
    }
    return true;
}

agebox_openers agebox_kit_three(void) {
    agebox_kit_three_rows[0] = core_str_from_cstr(agebox_kit_opener_one);
    agebox_kit_three_rows[1] = core_str_from_cstr(agebox_kit_opener_two);
    agebox_kit_three_rows[2] = core_str_from_cstr(agebox_kit_opener_three);
    return (agebox_openers){agebox_kit_three_rows, 3};
}
