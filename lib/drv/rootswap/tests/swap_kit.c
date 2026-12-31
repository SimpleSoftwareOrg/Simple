#include "lib/drv/rootswap/tests/swap_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootapp/rootapp.h"
#include "lib/drv/rootserve/rootserve.h"

enum { ROOMS = 2, STATE_BYTES = 8388608, TABLE_BYTES = 4194304, BUFFER_BYTES = 4194304, SCRATCH = 131072, PLAN_ROWS = 512 };
enum { WORDS = 8, WORD_BYTES = 64, SEAT_TURNS = 64, INSTANCES = 4, SYSTEMS = 2 };

typedef struct kit_room {
    _Alignas(16) unsigned char states[STATE_BYTES];
    _Alignas(16) unsigned char tables[TABLE_BYTES];
    _Alignas(16) unsigned char buffers[BUFFER_BYTES];
    _Alignas(16) unsigned char scratch[SCRATCH];
    evplan_kind kinds[PLAN_ROWS];
    evplan_ref refs[PLAN_ROWS];
    evplan_instance instances[PLAN_ROWS];
} kit_room;

swap_kit_book swap_kit;

static kit_room rooms[ROOMS];
static rootapp seats[ROOMS];
typedef struct kit_bare {
    ev_instance instances[INSTANCES];
    ev_subsystem subsystem;
    ev_system system;
} kit_bare;

static evhost_code codes[ROOMS][SYSTEMS];
static kit_bare bares[SYSTEMS];
static const ev_system *const bare_systems[SYSTEMS] = {&bares[0].system, &bares[1].system};
static ev_application bare_application;
static evhost_config bare_host;
static root_config bare;
static char word_bytes[WORDS][WORD_BYTES] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--credentials", "/etc/demo/credentials"};
static char *words[WORDS];

uint8_t swap_kit_running(void) {
    return rootswap_one.running.config == &seats[0].config ? 0 : 1;
}

uint32_t swap_kit_keys(void) {
    const signin_store *keys = root_keys_of(rootswap_one.running.memory);
    return keys == NULL || keys->age_known != 1 ? 0 : keys->store.n_keys;
}

static bool seated(uint8_t which) {
    kit_room *mine = &rooms[which];
    const evseat_room room = {.states = mine->states, .state_bytes = STATE_BYTES, .tables = mine->tables, .table_bytes = TABLE_BYTES,
                              .plan = {.kinds = mine->kinds, .kind_cap = PLAN_ROWS, .refs = mine->refs, .ref_cap = PLAN_ROWS,
                                       .instances = mine->instances, .instance_cap = PLAN_ROWS},
                              .memory = {.bytes = mine->buffers, .size = BUFFER_BYTES}, .scratch = mine->scratch, .scratch_bytes = SCRATCH};
    const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                     .shape = ROOTAPP_SHAPE, .config = &bare};
    const rootapp_host host = {.room = &room};
    rootapp_state state = rootapp_begin(&seats[which], &exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < SEAT_TURNS; turn++) state = rootapp_turn(&seats[which]);
    for (uint32_t system = 0; system < SYSTEMS; system++) {
        codes[which][system] = (evhost_code){.form = EV_VERSION_SHARED_OBJECT};
        memset(codes[which][system].digest, which + 1, sizeof codes[which][system].digest);
    }
    seats[which].seat.hosting.codes = codes[which];
    seats[which].seat.hosting.code_count = bare_application.system_count;
    return state == ROOTAPP_READY;
}

static rootswap_found look(void *context, const rootswap_sight *sight, const root_config **config) {
    swap_kit_book *book = context;
    const uint8_t other = 1u - swap_kit_running();
    (void)sight;
    if (!book->offered) return ROOTSWAP_NOTHING;
    book->offered = false;
    if (!seated(other)) return ROOTSWAP_NOTHING;
    *config = &seats[other].config;
    return ROOTSWAP_FOUND;
}

static bool instead(void *context, const root_config **config) {
    (void)context;
    (void)config;
    return false;
}

static void write_late(swap_kit_book *book) {
    const evhost_input input = {.system = 0};
    if (book->writes_late) book->late = evhost_push(&rootswap_one.running.memory->host, &input);
}

static uint64_t answers_of(const evhost *host) {
    uint32_t bytes = 0;
    const fx_book *book = evhost_state(host, FX_FRONT, evhost_selector(host, FX_FRONT, "desk.book"), &bytes);
    return book == NULL || bytes != sizeof *book ? 0 : book->answers;
}

static bool begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    swap_kit_book *book = context;
    const uint8_t other = 1u - swap_kit_running();
    book->begins++;
    book->outside_calls_at_begin = fx_exchanges;
    book->read_at_begin = simfs_bytes_read(&fx_data_fs);
    if (book->does_not_fit) rootswap_one.beside.open = false;
    book->answers_at_begin = answers_of(&rootswap_one.running.memory->host);
    if (book->refuses_the_place) return false;
    book->begun = true;
    book->begun_ms = sight->now_ms;
    book->left.place = *place;
    memcpy(book->left.digest, codes[other][0].digest, sizeof book->left.digest);
    write_late(book);
    return true;
}

static bool begun(void *context, evhost_left *left) {
    const swap_kit_book *book = context;
    *left = book->left;
    return book->begun;
}

static bool starts(void *context, const rootswap_sight *sight) {
    swap_kit_book *book = context;
    book->starts++;
    book->held_at_start = fx_lock_held;
    return sight->data->ops != NULL;
}

static bool settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    swap_kit_book *book = context;
    (void)snprintf(book->sentence, sizeof book->sentence, "%s", how->sentence);
    book->settles++;
    book->settled_ms = sight->now_ms;
    book->outside_calls_at_settle = fx_exchanges;
    book->keys_at_settle = swap_kit_keys();
    book->read_at_settle = simfs_bytes_read(&fx_data_fs);
    if (book->has_no_room_aside && !simfs_fault(&fx_data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NO_SPACE, .arg = 1})) return false;
    if (book->names_another) book->left.digest[0] ^= 1u;
    if (book->settles_that_fail > 0) {
        book->settles_that_fail--;
        return false;
    }
    book->begun = false;
    return true;
}

static bool stopped(void *context, const rootswap_sight *sight) {
    swap_kit_book *book = context;
    (void)sight;
    book->stops++;
    return true;
}

static bool gives_up(void *context, const rootswap_sight *sight) {
    (void)context;
    (void)sight;
    return false;
}

static bool wants_back(void *context, const rootswap_sight *sight) {
    (void)context;
    (void)sight;
    return false;
}

static void ended(void *context, const rootswap_ended *how) {
    swap_kit_book *book = context;
    book->ends++;
    book->end = how->end;
}

static bool system_without_states(kit_bare *bare_one, const ev_system *system) {
    const ev_subsystem *whole = &system->subsystems[0];
    if (system->subsystem_count != 1 || whole->instance_count > INSTANCES) return false;
    memcpy(bare_one->instances, whole->instances, whole->instance_count * sizeof bare_one->instances[0]);
    for (uint32_t index = 0; index < whole->instance_count; index++) bare_one->instances[index].state = NULL;
    bare_one->subsystem = *whole;
    bare_one->subsystem.instances = bare_one->instances;
    bare_one->system = *system;
    bare_one->system.subsystems = &bare_one->subsystem;
    return true;
}

static bool application_without_states(void) {
    bool taken = fx_serving->system_count <= SYSTEMS;
    bare_application = *fx_serving;
    for (uint16_t system = 0; taken && system < fx_serving->system_count; system++) taken = system_without_states(&bares[system], fx_serving->systems[system]);
    bare_application.systems = bare_systems;
    return taken;
}

static bool whole_is_bare(void) {
    bare = fx_config;
    bare_host = fx_template();
    bare_host.application = &bare_application;
    bare_host.tables = (evplan_tables){.kinds = NULL};
    bare_host.memory = (evhost_memory){.bytes = NULL};
    bare_host.scratch = NULL;
    bare.host = &bare_host;
    return application_without_states();
}

bool swap_kit_starts(void) {
    const rootswap_port port = {.context = &swap_kit, .look = look, .instead = instead, .starts = starts, .begins = begins, .begun = begun, .settled = settled,
                                .stopped = stopped, .gives_up = gives_up, .wants_back = wants_back, .ended = ended};
    for (uint32_t index = 0; index < WORDS; index++) words[index] = word_bytes[index];
    memset(&swap_kit, 0, sizeof swap_kit);
    memset(&rootswap_one, 0, sizeof rootswap_one);
    memset(rootswap_memories, 0, sizeof rootswap_memories);
    fx_turns_left = UINT32_MAX;
    if (!whole_is_bare() || !seated(0)) return false;
    rootswap_one.port = port;
    rootswap_one.words = (root_words){.count = WORDS, .words = words};
    rootswap_watch(&rootswap_one, &fx_world);
    rootswap_one.running = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[0], .config = &seats[0].config};
    rootswap_one.other = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[1]};
    swap_kit.code_at_start = rootswap_start(&rootswap_one);
    return swap_kit.code_at_start == ROOT_GOING;
}

static int32_t turn_and_wipe(void) {
    if (rootswap_one.owes_wipe) rootswap_part_ways(&rootswap_one);
    return rootswap_turn(&rootswap_one);
}

int32_t swap_kit_turns(uint32_t turns) {
    int32_t code = rootswap_one.running.config == NULL ? ROOT_EXIT_FAILED : ROOT_GOING;
    for (uint32_t turn = 0; code == ROOT_GOING && turn < turns; turn++) code = turn_and_wipe();
    return code;
}

static bool is_told(uint32_t ends) {
    return swap_kit.ends >= ends && rootswap_one.step < ROOTSWAP_RETURNING;
}

int32_t swap_kit_turns_until(uint32_t ends) {
    int32_t code = rootswap_one.running.config == NULL ? ROOT_EXIT_FAILED : ROOT_GOING;
    for (uint32_t turn = 0; code == ROOT_GOING && !is_told(ends) && turn < SWAP_KIT_TURNS; turn++) code = turn_and_wipe();
    return code;
}
