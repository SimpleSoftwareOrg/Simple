#include "apps/club/exchange/tests/states_kit.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/exchange/exchange_before.h"
#include "apps/club/exchange/tests/states_file.h"
#include "apps/club/host/club_rooms.h"
#include "lib/base/core/buf.h"
#include "lib/drv/rootapp/rootapp.h"

enum { SEAT_TURNS = 64, RUNS_MOST = 40000, KEPT_BYTES = 167772160, REFUSALS = 16, WHOLE_TURN = 200000000, WORDS_BYTES = 128 };

extern const rootapp_export simple_application;

static states_change tools_before;
static rootapp seats[STATES_APPLICATIONS];
static evhost_code codes[STATES_APPLICATIONS][EV_MAX_SYSTEMS];
static evhost_config hostings[STATES_APPLICATIONS];
static evhost serving;
static evhost_beside beside;
static evhost_report report;
static char words[WORDS_BYTES];
static _Alignas(16) unsigned char resumed[KEPT_BYTES];

static bool take(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static bool seated(states_application which) {
    rootapp *seat = &seats[which];
    rootapp_export exported = simple_application;
    const rootload_pages *pages = &club_host_rooms.page_rooms[which];
    const rootapp_host host = {.room = &club_rooms[which], .page_room = pages->start, .page_room_bytes = pages->bytes};
    rootapp_state state;
    if (seat->seat.states_used > 0) memset(club_rooms[which].states, 0, seat->seat.states_used);
    if (which == STATES_BEFORE) exported.config = tools_before == NULL ? &exchange_before_config : states_tools_changed(&exchange_before_config, tools_before);
    if (exported.config == NULL) return false;
    state = rootapp_begin(seat, &exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < SEAT_TURNS; turn++) state = rootapp_turn(seat);
    return state == ROOTAPP_READY && seat->seat.states_used <= sizeof resumed;
}

static evhost_config *hosting(states_application which) {
    evhost_config *config = &hostings[which];
    *config = seats[which].seat.hosting;
    states_file_ports(config);
    config->outlet = (evhost_outlet){.deliver = take};
    config->refusal_limit = REFUSALS;
    config->codes = codes[which];
    config->code_count = config->application->system_count;
    for (uint16_t system = 0; system < config->code_count; system++) {
        codes[which][system].form = EV_VERSION_SHARED_OBJECT;
        memset(codes[which][system].digest, (int)which + 1, sizeof codes[which][system].digest);
    }
    config->reserve_bytes = evhost_drain_bytes(config);
    return config;
}

static bool opened(states_application which, evhost_beside *resume) {
    evhost_config *config = hosting(which);
    config->resume = resume;
    return evhost_open(&serving, config, &report) == EVHOST_OK;
}

static bool idle(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t runs = 0; result == EVHOST_OK && runs < RUNS_MOST; runs++) {
        result = evhost_run(&serving, NULL);
        states_file_later();
    }
    report.result = result;
    return result == EVHOST_IDLE;
}

static bool sealed(void) {
    evhost_hurry(&serving, true);
    for (uint32_t runs = 0; runs < RUNS_MOST; runs++) {
        if (evhost_seal(&serving)) return true;
        if (evhost_run(&serving, NULL) > EVHOST_IDLE) return false;
        states_file_later();
    }
    return false;
}

static bool folded(void) {
    evhost_behind behind = {.bytes = 1};
    for (uint32_t turns = 0; turns < SEAT_TURNS && behind.bytes > 0; turns++) {
        if (evhost_beside_turn(&beside, WHOLE_TURN, &behind) != EVHOST_OK) return false;
    }
    return behind.bytes == 0;
}

static bool serve(states_application which) {
    return seated(which) && opened(which, NULL) && idle();
}

static void number(core_buf_t *line, const char *what, uint64_t value) {
    core_buf_put_str(line, core_str_from_cstr(what));
    core_buf_put_u64(line, value);
}

static const char *stopped(const char *step) {
    core_buf_t line;
    core_buf_start(&line, words, sizeof words);
    core_buf_put_str(&line, core_str_from_cstr(step));
    number(&line, ", result ", (uint64_t)report.result);
    number(&line, ", system ", report.system);
    number(&line, ", file ", (uint64_t)report.file);
    number(&line, ", links ", (uint64_t)report.links);
    return core_buf_cstr(&line);
}

static const char *fold_beside(states_application into) {
    if (!seated(into)) return stopped("the new application has no seat");
    if (evhost_beside_open(&beside, &serving, hosting(into)) != EVHOST_OK) return stopped("the new application does not open beside");
    if (!folded()) return stopped("the new application does not fold");
    return sealed() ? "" : stopped("the old application finds no end");
}

static const char *take_over(states_application into) {
    evhost_close(&serving);
    if (!states_file_keep(STATES_FILE_SWITCH)) return "the file at the switch cannot be kept";
    if (!opened(into, &beside) || !idle()) return stopped("the new application does not take over");
    memcpy(resumed, club_rooms[into].states, seats[into].seat.states_used);
    return states_file_keep(STATES_FILE_RESUMED) ? "" : "the file after the exchange cannot be kept";
}

static const char *exchange(states_application from, states_application into) {
    const char *said;
    if (!states_file_old()) return "the file cannot be laid down";
    if (!serve(from)) return stopped("the old application does not serve");
    said = fold_beside(into);
    return said[0] == '\0' ? take_over(into) : said;
}

static const char *start_instead(states_application which) {
    evhost_close(&serving);
    if (!states_file_back(STATES_FILE_SWITCH)) return "the file at the switch cannot be laid down again";
    if (!serve(which)) return stopped("the new application does not start instead");
    return states_file_keep(STATES_FILE_STARTED) ? "" : "the file after the start cannot be kept";
}

const char *states_both_ways(states_application from, states_application into) {
    const char *said = exchange(from, into);
    return said[0] == '\0' ? start_instead(into) : said;
}

const char *states_both_ways_with(states_change change, states_application from, states_application into) {
    const char *said;
    tools_before = change;
    said = states_both_ways(from, into);
    tools_before = NULL;
    return said;
}

static size_t place_of(states_application which, const ev_instance *instance) {
    const unsigned char *state = instance->state;
    return (size_t)(state - (const unsigned char *)club_rooms[which].states);
}

typedef struct walk {
    states_application which;
    const char *wanted;
    bool in_front;
    const ev_instance *found;
    states_seen seen;
} walk;

static void see(walk *walked, const ev_instance *instances, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        const ev_instance *instance = &instances[index];
        if (instance->state == NULL) continue;
        if (walked->in_front && walked->wanted != NULL && strcmp(instance->module->name, walked->wanted) == 0) walked->found = instance;
        walked->seen.instances++;
        walked->seen.bytes += instance->state_bytes;
        if (walked->seen.differs != NULL) continue;
        if (memcmp(instance->state, resumed + place_of(walked->which, instance), instance->state_bytes) == 0) continue;
        walked->seen.differs = instance->module->name;
    }
}

static void see_all(walk *walked) {
    const ev_application *application = seats[walked->which].seat.hosting.application;
    if (application == NULL) return;
    for (uint16_t place = 0; place < application->system_count; place++) {
        const ev_system *system = application->systems[place];
        walked->in_front = place == CLUB_FRONT;
        for (uint16_t part = 0; part < system->subsystem_count; part++) {
            see(walked, system->subsystems[part].instances, system->subsystems[part].instance_count);
        }
        see(walked, system->shared, system->shared_count);
    }
}

states_seen states_compare(states_application which) {
    walk walked = {.which = which};
    see_all(&walked);
    walked.seen.same_file = states_file_same(STATES_FILE_RESUMED, STATES_FILE_STARTED);
    return walked.seen;
}

const void *states_kept_of_front(states_application which, const char *module) {
    walk walked = {.which = which, .wanted = module};
    see_all(&walked);
    return walked.found == NULL ? NULL : resumed + place_of(which, walked.found);
}

void states_flip(states_application which, const char *module) {
    walk walked = {.which = which, .wanted = module};
    see_all(&walked);
    if (walked.found != NULL) resumed[place_of(which, walked.found)] ^= 1u;
}
