#include "lib/sim/landline/landline_sim.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/landorder/landorder.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum { MARK_TREE = 1, MARK_COMMIT = 2, MARK_CHANGE = 3, NO_CHANGE = 0xffff, PLACES = 5, JUDGE = 7, LOOK = 8, HOSTED_JOBS = 37, TARGETS = 2 };

typedef struct sim_state {
    order_sim_faults faults;
    order_sim_counts counts;
    uint32_t offered;
    uint8_t main[ORDER_WORLD_ID_BYTES];
    uint8_t guilty[LANDWORLD_ROWS];
    char red_names[BUILDASK_REDS][32];
    char reply[ORDER_WORLD_TEXT_BYTES];
} sim_state;

static sim_state sim;
static landworld_plan plan;
static landworld repository;
static landorder order;
static landorder reply;
static landworld_answer built;
static buildask_answer answer;
static order_world_settings settings;

static void write_id(uint8_t *into, uint8_t mark, uint32_t base, uint32_t change) {
    uint32_t words[PLACES] = {base, change, 0x01010101u, 0x02020202u, mark};
    memset(into, 0, LANDING_DIGEST_BYTES);
    memcpy(into, words, sizeof words);
}

static uint32_t word_at(const uint8_t *digest, uint32_t place) {
    uint32_t word = 0;
    memcpy(&word, digest + place * sizeof word, sizeof word);
    return word;
}

static core_str_t hex_of(char *into, const uint8_t *bytes, uint32_t count) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < count; index++) {
        into[index * 2] = digits[bytes[index] / 16];
        into[index * 2 + 1] = digits[bytes[index] % 16];
    }
    return (core_str_t){into, count * 2};
}

static void read_hex(core_str_t text, uint8_t into[LANDING_DIGEST_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    memset(into, 0, LANDING_DIGEST_BYTES);
    for (size_t index = 0; index + 1 < text.len && index / 2 < LANDING_DIGEST_BYTES; index += 2) {
        const char *high = memchr(digits, text.ptr[index], 16);
        const char *low = memchr(digits, text.ptr[index + 1], 16);
        if (high != NULL && low != NULL) into[index / 2] = testfit_signed_u8((high - digits) * 16 + (low - digits));
    }
}

static bool is_time(uint32_t which, uint32_t count) {
    return which != 0 && which == count;
}

static void put_reply(order_world_end *end) {
    core_buf_t into;
    if (!core_buf_init(&into, end->output.bytes, sizeof end->output.bytes) || landorder_write(&into, &reply) != LANDORDER_FINE) {
        sim.counts.strange++;
        return;
    }
    end->output.length = testfit_u32(core_buf_len(&into));
    end->after_s = 2;
}

static void fill_step(landorder_step *step, const uint8_t *tree, const uint8_t *made) {
    static char names[2][LANDING_DIGEST_BYTES * 2];
    memset(step, 0, sizeof *step);
    step->tree = hex_of(names[0], tree, ORDER_WORLD_ID_BYTES);
    step->made = hex_of(names[1], made, ORDER_WORLD_ID_BYTES);
    step->built_on = LANDORDER_BUILT_ON_NOTHING;
    step->layout = LANDORDER_LAYOUT_NO;
    step->protected = LANDORDER_PROTECTED_NOBODY;
    step->folders = 1;
    step->folder[0].folder = core_str_from_cstr("lib/a");
}

static bool is_silent_now(void) {
    if (sim.faults.silent_s == 0 || sim.counts.moved + 1 < sim.faults.silent_after || sim.counts.commits < sim.faults.silent_commit) return false;
    if (sim.counts.silent_from_s == 0) sim.counts.silent_from_s = order_world_now_s();
    return order_world_now_s() - sim.counts.silent_from_s < sim.faults.silent_s;
}

static bool is_among(uint32_t changes, const uint8_t *change) {
    uint32_t number = word_at(change, 1);
    return number < 32 && (changes >> number & 1u) != 0;
}

static bool is_never_answered(const uint8_t *change, uint32_t make) {
    uint32_t silent = sim.faults.silent_changes | (make == LANDORDER_MAKE_COMMITS ? sim.faults.never_made : 0);
    if (sim.counts.moved != 0) silent |= sim.faults.silent_later;
    return is_among(silent, change);
}

static void say_not_here(landorder_fitted *said) {
    said->result = LANDORDER_FITTED_NOT_HERE;
    said->why = core_str_from_cstr("latest commit missing");
    said->steps = 0;
}

static void make_step(const landorder_fit *asked, const uint8_t *latest, const uint8_t *change, landorder_step *step) {
    uint8_t made[LANDING_DIGEST_BYTES] = {0};
    uint8_t tree[LANDING_DIGEST_BYTES];
    write_id(tree, MARK_TREE, word_at(latest, 0) + 1, word_at(change, 1));
    sim.counts.commits += asked->make == LANDORDER_MAKE_COMMITS;
    if (asked->make == LANDORDER_MAKE_COMMITS) write_id(made, MARK_COMMIT, word_at(latest, 0) + 1, word_at(change, 1));
    fill_step(step, tree, made);
}

static void fit(order_world_end *end) {
    const landorder_fit *asked = &order.content.fit;
    landorder_fitted *said = &reply.content.fitted;
    uint8_t latest[LANDING_DIGEST_BYTES];
    uint8_t change[LANDING_DIGEST_BYTES];
    read_hex(asked->latest, latest);
    read_hex(asked->change[0].commit, change);
    reply.form = LANDORDER_FORM_FITTED;
    said->result = LANDORDER_FITTED_FITS;
    said->steps = 1;
    make_step(asked, latest, change, &said->step[0]);
    if (is_time(sim.faults.sealed_change, word_at(change, 1) + 1)) said->step[0].protected = LANDORDER_PROTECTED_TWO_READERS;
    if (is_among(sim.faults.missing_changes, change)) say_not_here(said);
    put_reply(end);
    end->lost = is_silent_now() || is_never_answered(change, asked->make);
}

static bool move_world(const uint8_t *commit) {
    landworld_stack stack = {.changes = {testfit_u16(word_at(commit, 1))}, .count = 1};
    if (landworld_move_main(&repository, &stack, word_at(commit, 0)) != LANDWORLD_OK) return false;
    memcpy(sim.main, commit, sizeof sim.main);
    sim.counts.moved++;
    return true;
}

static uint32_t result_of(const uint8_t *from, const uint8_t *into) {
    if (memcmp(sim.main, into, sizeof sim.main) == 0) return LANDORDER_MOVED_WAS_DONE;
    if (is_time(sim.faults.other_writer, sim.counts.moves)) write_id(sim.main, MARK_COMMIT, word_at(sim.main, 0) + 1, NO_CHANGE);
    if (memcmp(sim.main, from, sizeof sim.main) != 0) return LANDORDER_MOVED_MOVED_BY_OTHER;
    return move_world(into) ? LANDORDER_MOVED_MOVED : LANDORDER_MOVED_NOT_DONE;
}

static void move(order_world_end *end) {
    static char name[LANDING_DIGEST_BYTES * 2];
    const landorder_move *asked = &order.content.move;
    uint8_t from[LANDING_DIGEST_BYTES];
    uint8_t into[LANDING_DIGEST_BYTES];
    sim.counts.moves++;
    read_hex(asked->old, from);
    read_hex(asked->new, into);
    reply.form = LANDORDER_FORM_MOVED;
    reply.content.moved.result = result_of(from, into);
    reply.content.moved.commit = hex_of(name, sim.main, ORDER_WORLD_ID_BYTES);
    reply.content.moved.landing = word_at(sim.main, 0) + 1;
    if (reply.content.moved.result == LANDORDER_MOVED_NOT_DONE) reply.content.moved.why = core_str_from_cstr("nothing moved");
    put_reply(end);
    if (is_time(sim.faults.lost_move, sim.counts.moves)) end->lost = true;
}

static void start_build(void *context, const order_world_asked *asked, order_world_built *into);

static bool read_wish(const order_world_started *started, landing_asked *into) {
    static buildask_order wish;
    enum { HEX_BYTES = ORDER_WORLD_ID_BYTES * 2 };
    core_str_t text = started->order;
    if (core_str_eq(started->program, core_str_from_cstr("landing-hosted"))) {
        if (text.len <= HEX_BYTES) return false;
        *into = (landing_asked){.form = LANDING_FORM_HOSTED};
        read_hex((core_str_t){text.ptr + text.len - HEX_BYTES - 1, HEX_BYTES}, into->question);
        memcpy(into->tree, into->question, sizeof into->tree);
        memcpy(into->key, started->digest, sizeof into->key);
        return true;
    }
    if (!buildask_order_read(text, &wish)) return false;
    *into = (landing_asked){.form = wish.question.kind == BUILDASK_REQUIRED ? LANDING_FORM_LIST : LANDING_FORM_GREEN};
    memcpy(into->key, wish.question.key.bytes, sizeof into->key);
    memcpy(into->question, wish.question.asker.bytes, sizeof into->question);
    memcpy(into->tree, wish.question.tree.bytes, sizeof into->tree);
    return true;
}

static void run_builder(const order_world_started *started, order_world_end *end) {
    static order_world_asked asked;
    static order_world_built said;
    memset(&said, 0, sizeof said);
    if (!read_wish(started, &asked.event)) {
        sim.counts.strange++;
        end->lost = true;
        return;
    }
    start_build(NULL, &asked, &said);
    end->output = said.answer;
    end->after_s = said.after_s;
    end->lost = said.silent;
}

static bool touches_the_repository(core_str_t program) {
    return core_str_eq(program, core_str_from_cstr("landing-move")) || core_str_eq(program, core_str_from_cstr("landing-fit"));
}

static void run_repository(const order_world_started *started, order_world_end *end) {
    static char digest[LANDING_DIGEST_BYTES * 2];
    bool moves = core_str_eq(started->program, core_str_from_cstr("landing-move"));
    landorder_refusal refusal = landorder_read(&order, moves ? LANDORDER_FORM_MOVE : LANDORDER_FORM_FIT, started->order);
    if (refusal.fault != LANDORDER_FINE) {
        sim.counts.strange++;
        end->lost = true;
        return;
    }
    memset(&reply, 0, sizeof reply);
    core_str_t name = hex_of(digest, started->digest, LANDING_DIGEST_BYTES);
    if (moves) reply.content.moved.order = name;
    else reply.content.fitted.order = name;
    if (moves) move(end);
    else fit(end);
}

static void run(void *context, const order_world_started *started, order_world_end *end) {
    (void)context;
    if (touches_the_repository(started->program)) run_repository(started, end);
    else run_builder(started, end);
}

static void put_text(order_world_text *text, const char *words) {
    text->length = testfit_u32(strlen(words));
    memcpy(text->bytes, words, text->length);
}

static void put_answer(order_world_built *into) {
    core_buf_t text;
    if (!core_buf_init(&text, into->answer.bytes, sizeof into->answer.bytes) || !buildask_answer_write(&text, &answer)) sim.counts.strange++;
    into->answer.length = testfit_u32(core_buf_len(&text));
}

static void begin_answer(const landing_asked *event, uint32_t engine, uint64_t required) {
    memset(&answer, 0, sizeof answer);
    memcpy(answer.key.bytes, event->key, sizeof answer.key.bytes);
    memcpy(answer.asker.bytes, event->question, sizeof answer.asker.bytes);
    memset(answer.engine.bytes, engine & UINT8_MAX, sizeof answer.engine.bytes);
    answer.verdict = BUILDASK_GREEN;
    answer.level = BUILDASK_CLEAN_MACHINE;
    answer.engine_class = engine == JUDGE ? BUILDASK_JUDGE : BUILDASK_QUICK;
    answer.machine = 3;
    answer.required = required;
    answer.covered = required;
    answer.ran = required;
    answer.ended_ms = 5000;
    answer.check_count = 1;
    answer.checks[0] = (buildask_check_row){.name = core_str_from_cstr("structure"), .said = BUILDASK_CHECK_GREEN, .why = BUILDASK_ALWAYS};
    memset(answer.checks[0].version.bytes, 1, sizeof answer.checks[0].version.bytes);
}

static void add_red(uint32_t index, uint32_t check) {
    (void)snprintf(sim.red_names[index], sizeof sim.red_names[index], "//lib/check%u:test", check + 1);
    answer.reds[index] = (buildask_red){core_str_from_cstr(sim.red_names[index]), core_str_from_cstr("want 1, got 2"), answer.machine};
    answer.red = index + 1;
    answer.verdict = BUILDASK_RED;
}

static void put_lists(const landing_asked *event, order_world_built *into) {
    sim.counts.lists++;
    (void)event;
    put_text(&into->answer, "//lib/a:one //lib/b:two\n//lib/a:one //lib/a:zero\n");
    into->after_s = 5;
}

static void build(const landing_asked *event, order_world_built *into) {
    uint32_t change = word_at(event->tree, 1);
    landworld_order asked = {.stack = {.changes = {testfit_u16(change)}, .count = 1}, .slots = 8};
    sim.counts.builds++;
    begin_answer(event, JUDGE, (uint64_t)TARGETS * LANDPROOF_MODE_COUNT);
    if (landworld_build(&repository, &asked, &built) != LANDWORLD_OK) sim.counts.strange++;
    for (uint32_t index = 0; index < built.reds && index < BUILDASK_REDS; index++) add_red(index, built.red[index]);
    if (built.reds != 0 && change < LANDWORLD_ROWS) sim.guilty[change] = 1;
    if (sim.faults.always_fails || is_time(sim.faults.failed_build, sim.counts.builds)) answer.verdict = BUILDASK_MACHINE_FAULT;
    if (is_time(sim.faults.not_covered, change + 1)) answer.not_covered = core_str_from_cstr("the search for new inputs");
    if (is_time(sim.faults.stored, sim.counts.builds)) answer.stored = 1;
    landworld_keep(&repository, &built);
    put_answer(into);
    into->after_s = built.time_s;
    into->silent = is_time(sim.faults.silent_build, sim.counts.builds);
}

static void run_hosted(const landing_asked *event, order_world_built *into) {
    uint32_t change = word_at(event->question, 1);
    sim.counts.hosted++;
    if (word_at(event->question, 4) != MARK_COMMIT || change != word_at(event->tree, 1)) sim.counts.strange++;
    begin_answer(event, JUDGE, HOSTED_JOBS);
    if (is_time(sim.faults.red_hosted, change + 1)) add_red(0, 0);
    put_answer(into);
    into->after_s = 600;
}

static void start_build(void *context, const order_world_asked *asked, order_world_built *into) {
    (void)context;
    if (!landworld_advance(&repository, order_world_now_s())) sim.counts.strange++;
    switch (asked->event.form) {
        case LANDING_FORM_LIST: put_lists(&asked->event, into); break;
        case LANDING_FORM_HOSTED: run_hosted(&asked->event, into); break;
        default: build(&asked->event, into); break;
    }
}

static void leave_out(order_sim_gap gap) {
    if (gap == ORDER_SIM_NO_HOME) settings.hands.rows[0].project = 0;
    if (gap == ORDER_SIM_NO_REPOSITORY) settings.hands.rows[0].repository[0] = 0;
    if (gap == ORDER_SIM_NO_PROOF_SETTINGS) settings.order.rows[0].project = 0;
}

static void fill_settings(void) {
    order_project *project = &settings.order.rows[0];
    hands_project *home = &settings.hands.rows[0];
    memset(&settings, 0, sizeof settings);
    memset(project->image, 5, sizeof project->image);
    memset(project->rules, 6, sizeof project->rules);
    memset(project->program, JUDGE, sizeof project->program);
    memset(project->look, LOOK, sizeof project->look);
    memset(project->judge, 9, sizeof project->judge);
    project->project = ORDER_SIM_PROJECT;
    project->checks = 1;
    project->limit_ms = 1200000;
    project->hosted_checks = HOSTED_JOBS;
    project->without_hosted = sim.faults.without_hosted ? 1 : 0;
    home->project = ORDER_SIM_PROJECT;
    home->memory_limit_bytes = 8000000000;
    memcpy(home->repository, "/homes/one", sizeof "/homes/one");
    memcpy(home->build_name, "one", sizeof "one");
}

static const order_world_ops sim_world_ops_programs = {.run = run, .build = NULL};
static const order_world_ops sim_world_ops_build = {.run = run, .build = start_build};

bool order_sim_open(const landworld_config *config, const order_sim_faults *faults) {
    order_world_port port = {NULL, faults->with_programs ? &sim_world_ops_programs : &sim_world_ops_build};
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    memset(&sim, 0, sizeof sim);
    sim.faults = *faults;
    fill_settings();
    leave_out(faults->gap);
    if (!landworld_invent(&plan, config) || !landworld_start(&repository, &plan)) return false;
    write_id(commit, MARK_COMMIT, 0, NO_CHANGE);
    write_id(tree, MARK_TREE, 0, NO_CHANGE);
    memcpy(sim.main, commit, sizeof sim.main);
    if (!order_world_open(&port, &settings)) return false;
    order_world_restart_at(faults->restart_at);
    return order_world_first(ORDER_SIM_PROJECT, commit, tree);
}

void order_sim_change(const order_sim_faults *faults) {
    sim.faults = *faults;
}

bool order_sim_offer(void) {
    uint8_t commit[LANDING_DIGEST_BYTES];
    write_id(commit, MARK_CHANGE, 0, sim.offered);
    if (!order_world_offer(sim.offered + 1, ORDER_SIM_PROJECT, commit)) return false;
    sim.offered++;
    return order_world_agree(sim.offered, 9000 + sim.offered);
}

bool order_sim_restart(void) {
    sim.counts.restarts++;
    return order_world_open_again();
}

bool order_sim_run(uint32_t steps) {
    for (uint32_t step = 0; step < steps && !order_sim_over(); step++) {
        while (sim.offered < plan.config.changes && plan.changes[sim.offered].arrives_s <= order_world_now_s()) {
            if (!order_sim_offer()) return false;
        }
        if (!order_world_pass(ORDER_SIM_STEP_S)) return false;
        if (sim.faults.restart_every != 0 && step % sim.faults.restart_every == 0 && !order_sim_restart()) return false;
    }
    return true;
}

bool order_sim_over(void) {
    uint32_t gone = 0;
    for (uint32_t index = 0; index < order_world_count(); index++) {
        const order_world_record *record = order_world_at(index);
        gone += record->kind == ORDER_WORLD_LANDED || record->kind == ORDER_WORLD_LEFT;
    }
    return gone >= plan.config.changes;
}

const order_sim_counts *order_sim_seen(void) {
    return &sim.counts;
}

bool order_sim_is_guilty(uint32_t change) {
    return change != 0 && sim.guilty[change - 1] != 0;
}

bool order_sim_is_in_main(uint32_t change) {
    return change != 0 && repository.in_main[change - 1];
}

uint32_t order_sim_main_count(void) {
    return word_at(sim.main, 0);
}

uint32_t order_sim_count(uint16_t kind, uint8_t what) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < order_world_count(); index++) {
        const order_world_record *record = order_world_at(index);
        count += record->kind == kind && (what == 0 || record->what == what);
    }
    return count;
}

const order_world_record *order_sim_last(uint16_t kind) {
    for (uint32_t index = order_world_count(); index > 0; index--) {
        if (order_world_at(index - 1)->kind == kind) return order_world_at(index - 1);
    }
    return NULL;
}
