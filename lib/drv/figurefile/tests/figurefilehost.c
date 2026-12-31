#include "lib/drv/figurefile/tests/figurefilehost.h"

#include <stddef.h>
#include <string.h>

#include "lib/drv/figurefile/tests/figurefilekit.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    BOARD_NOTE = EV_SCOPE_KINDS,
    BOARD_INBOX_INPUTS = 4,
    BOARD_INBOX_BYTES = 256,
    BOARD_STEP_BYTES = 1024,
    BOARD_DATA_BYTES = 8 * 1024 * 1024,
    BOARD_STORAGE_BYTES = BOARD_DATA_BYTES + 64 * 1024,
    BOARD_MEMORY_BYTES = 512 * 1024,
    BOARD_TABLE = 16,
    BOARD_SCRATCH_BYTES = 64,
    BOARD_HOLD_BYTES = 32,
    BOARD_START_MS = 5000,
    BOARD_SEED = 7
};

typedef struct board_note {
    uint64_t value;
} board_note;

typedef struct board_state {
    uint64_t notes;
    uint64_t sum;
} board_state;

typedef struct board_room {
    evplan_kind kinds[BOARD_TABLE];
    evplan_ref refs[BOARD_TABLE];
    evplan_instance instances[BOARD_TABLE];
    _Alignas(8) unsigned char memory[BOARD_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[BOARD_SCRATCH_BYTES];
} board_room;

static board_state board;
static _Alignas(16) unsigned char storage[BOARD_STORAGE_BYTES];
static _Alignas(8) unsigned char held[BOARD_HOLD_BYTES];
static board_room room;
static simfs_t event_files;
static simclock_t board_clock;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static evhost board_host;
static drvloop board_loop;
static drv_inlet inlet;
static uint64_t next_value;

static const ev_field note_fields[] = {{.name = "value", .scalar = EV_U64, .offset = offsetof(board_note, value), .count = 1}};
static const ev_entry note_entry = {.name = "scribe.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(board_note), .fields = note_fields, .field_count = 1};
static const ev_entry *const entries[] = {&note_entry};
static const ev_catalog catalog = {.name = "board.scribe", .scope = 1, .entries = entries, .entry_count = 1};

static void on_note(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void fold_note(void *context, const ev_head *head, const unsigned char *payload) {
    board_state *state = context;
    board_note note;
    if (head->kind != BOARD_NOTE) return;
    memcpy(&note, payload, sizeof note);
    state->notes++;
    state->sum += note.value;
}

static const ev_handler handlers[] = {{.kind = BOARD_NOTE, .least = sizeof(board_note), .entry = &note_entry, .handle = on_note}};
static const ev_fold folds[] = {{.kind = BOARD_NOTE, .least = sizeof(board_note), .entry = &note_entry, .fold = fold_note}};
static const ev_selector selectors[] = {{.name = "scribe.book", .offset = 0, .bytes = sizeof(board_state), .folds = folds, .fold_count = 1}};
static const ev_module scribe = {.name = "scribe.keeper", .handlers = handlers, .handler_count = 1,
                                 .selectors = selectors, .selector_count = 1, .state_bytes = sizeof(board_state)};
static const ev_instance instances[] = {{.module = &scribe, .state = &board, .state_bytes = sizeof board}};
static const ev_subsystem subsystems[] = {{.name = "scribe", .catalog = &catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = BOARD_NOTE, .entry = &note_entry}};
static const ev_system board_system = {.name = "board", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs, .input_count = 1,
                                       .step_bytes = BOARD_STEP_BYTES, .inbox_bytes = BOARD_INBOX_BYTES, .inbox_inputs = BOARD_INBOX_INPUTS};
static const ev_system *const systems[] = {&board_system};
static const ev_application board_application = {.name = "board", .systems = systems, .system_count = 1};

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static bool scribe_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t scribe_idle(const void *self) {
    (void)self;
    return DRVLOOP_WAIT_MAX_MS;
}

static bool scribe_busy(const void *self) {
    (void)self;
    return false;
}

static void scribe_turn(void *self, const drv_turn *turn) {
    board_note note = {.value = next_value};
    evhost_input input = {.system = 0, .kind = BOARD_NOTE, .len = sizeof note, .payload = &note};
    (void)self;
    (void)turn;
    if (drv_inlet_retry(&inlet) != DRV_PUSHED) return;
    drv_inlet_give(&inlet, &input);
    next_value++;
}

static evhost_config host_config(void) {
    return (evhost_config){.application = &board_application, .files = simfs_port(&event_files), .file_name = {.ptr = "events", .len = 6},
                           .lock = {.ops = &lock_ops}, .lock_key = {.ptr = "lock", .len = 4}, .guard = &guard,
                           .wall = simclock_wall_port(&board_clock), .random = simrng_port(&rng),
                           .outlet = {.context = &board_loop, .deliver = drvloop_deliver},
                           .tables = {room.kinds, BOARD_TABLE, room.refs, BOARD_TABLE, room.instances, BOARD_TABLE},
                           .memory = {.bytes = room.memory, .size = sizeof room.memory},
                           .scratch = room.scratch, .scratch_bytes = sizeof room.scratch,
                           .group_bytes = RAWFILE_MIN_GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512,
                           .group_steps = 8, .refusal_limit = 64, .reserve_bytes = BOARD_INBOX_INPUTS * BOARD_STEP_BYTES, .check_states = true};
}

static void board_reset(void) {
    testfit_sure(simfs_init(&event_files, (simfs_storage){storage, sizeof storage}, 4, BOARD_DATA_BYTES));
    simclock_init(&board_clock, BOARD_START_MS);
    simclock_wall_set(&board_clock, FIGUREFILEKIT_WALL_S, 0);
    simrng_seed(&rng, BOARD_SEED);
    memset(&board, 0, sizeof board);
    memset(&board_host, 0, sizeof board_host);
    guard.poisoned = false;
    lock_taken = false;
    next_value = 1;
    inlet = (drv_inlet){.host = &board_host, .bytes = held, .capacity = sizeof held};
}

static const drv_ops scribe_ops = {.take = scribe_take, .idle_ms = scribe_idle,
                                   .turn = scribe_turn, .busy = scribe_busy};

static bool board_loop_ready(bool with_figures) {
    drv drivers[2] = {{.self = &inlet, .ops = &scribe_ops},
                      figurefile_driver(&figurefilekit_files)};
    drvloop_config loop = {.host = &board_host, .mono = simclock_port(&board_clock), .drivers = drivers};
    loop.driver_count = with_figures ? 2 : 1;
    return drvloop_init(&board_loop, &loop);
}

static bool board_open(void) {
    evhost_config hosting = host_config();
    return evhost_open(&board_host, &hosting, NULL) == EVHOST_OK;
}

static uint64_t board_file(unsigned char *into) {
    ports_kfs_t files = simfs_port(&event_files);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, (core_str_t){.ptr = "events", .len = 6},
            (ports_room_t){into, FIGUREFILEHOST_FILE_BYTES}, &got) != PORTS_KFS_OK) return 0;
    return got;
}

uint64_t figurefilehost_run(bool with_figures, unsigned char *into) {
    board_reset();
    if (!figurefilekit_begin(1) || !board_loop_ready(with_figures) || !board_open()) return 0;
    figurefilekit_move(0, "account\tused\nnora\t5\n");
    for (uint32_t turn = 0; turn < FIGUREFILEHOST_TURNS; turn++) {
        if (turn == 6) figurefilekit_move(0, "account\tused\nnora\t6\n");
        if (drvloop_turn(&board_loop) != DRVLOOP_OK) return 0;
        simclock_advance(&board_clock, FIGUREFILEHOST_TURN_MS);
        figurefilekit_pass(FIGUREFILEHOST_TURN_MS);
    }
    return board.notes == FIGUREFILEHOST_TURNS ? board_file(into) : 0;
}
