#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/landing/order/tests/order_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 3, OPS_MOST = 64, SPOILS = 11, ROUNDS = 8, CHANGES = 5, PROJECTS = 2, FIRST_LANDING = 4 };

typedef struct fuzz_line {
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t landing;
    uint32_t opened;
    bool hosted;
    bool moving;
} fuzz_line;

typedef struct fuzz_world {
    fuzz_line lines[PROJECTS + 1];
    uint8_t guards[CHANGES + 1];
    uint32_t versions[CHANGES + 1];
    uint32_t newest_build;
    uint32_t marks;
    uint64_t starts;
    bool says_red;
    bool says_moved;
} fuzz_world;

typedef void (*fuzz_op)(const uint8_t *code);

static fuzz_world world;

static void need(bool fine) {
    if (!fine) abort();
}

static uint32_t change_of(uint8_t code) {
    return 1u + code % CHANGES;
}

static uint32_t project_of(uint32_t change) {
    return 1u + change % PROJECTS;
}

static const order_line *line_at(uint8_t code) {
    return order_kit_line(1u + code % PROJECTS);
}

static void look_at_asked(const landing_asked *event) {
    need(event->build == world.newest_build + 1);
    world.newest_build = event->build;
    need(!world.lines[event->project].moving && world.guards[event->change] == LANDING_GUARD_NOBODY);
    if (event->form != LANDING_FORM_HOSTED) world.lines[event->project].hosted = false;
}

static void look_at_opened(const landing_opened *event) {
    fuzz_line *line = &world.lines[event->project];
    uint32_t change = order_kit_line(event->project)->now.change;
    need(!line->moving && line->build != 0 && event->build == line->build);
    need(memcmp(event->to_tree, line->tree, sizeof line->tree) == 0);
    need(line->hosted || event->project != 1);
    need(event->landing == line->landing + 1 && world.guards[change] == LANDING_GUARD_NOBODY);
    line->opened = event->landing;
    line->moving = true;
}

static void look_at_landed(const landing_landed *event) {
    fuzz_line *line = &world.lines[event->project];
    need(world.says_moved && line->moving && event->landing == line->opened);
    *line = (fuzz_line){.landing = event->landing > line->landing ? event->landing : line->landing};
}

static void look_at_left(const landing_left *event) {
    need(event->why != LANDING_LEFT_RED || world.says_red);
    need(!world.lines[event->project].moving || order_kit_line(event->project)->now.change != event->change);
}

static void look_at_questions(void) {
    landing_asked asked;
    landing_left left;
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_ASKED, which, &asked, sizeof asked); which++) look_at_asked(&asked);
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_LEFT, which, &left, sizeof left); which++) look_at_left(&left);
}

static void look_at_said(void) {
    landing_said said;
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_SAID, which, &said, sizeof said); which++) {
        if (said.result != LANDING_SAID_NOT_KNOWN) world.lines[said.project].moving = false;
    }
}

static void look_at_moves(void) {
    landing_opened opened;
    landing_landed landed;
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_LANDED, which, &landed, sizeof landed); which++) look_at_landed(&landed);
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_OPENED, which, &opened, sizeof opened); which++) look_at_opened(&opened);
}

static void look_at_latest(void) {
    for (uint32_t project = 1; project <= PROJECTS; project++) {
        const order_line *line = order_kit_line(project);
        const intake_latest *latest = intake_latest_of(order_kit_intake(), project);
        need(line->landing == world.lines[project].landing && latest->landing == line->landing);
        need(memcmp(line->commit, latest->commit, sizeof line->commit) == 0 && memcmp(line->tree, latest->tree, sizeof line->tree) == 0);
    }
}

static void look(void) {
    look_at_moves();
    look_at_said();
    look_at_questions();
    look_at_latest();
    world.says_red = false;
    world.says_moved = false;
}

static bool is_moving(uint32_t change) {
    const order_line *line = order_kit_line(project_of(change));
    return world.lines[line->project].moving && line->now.change == change;
}

static void op_offer(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    if (is_moving(change)) return;
    if (order_change_of(order_kit_book(), change) != NULL) need(order_kit_leaves(change));
    world.versions[change]++;
    world.guards[change] = LANDING_GUARD_NOT_KNOWN;
    need(order_kit_offer(change, world.versions[change], project_of(change)));
    look();
}

static void op_fits(const uint8_t *code) {
    static const uint8_t guards[] = {LANDING_GUARD_NOBODY, LANDING_GUARD_NOBODY, LANDING_GUARD_NOBODY, LANDING_GUARD_TWO_READERS};
    uint32_t change = change_of(code[1]);
    if (order_change_of(order_kit_book(), change) == NULL || is_moving(change)) return;
    world.guards[change] = guards[code[2] % 4u];
    need(order_kit_fits(change, world.guards[change]));
    look();
}

static void op_tried(const uint8_t *code) {
    static const uint8_t results[] = {LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_LATEST_NOT_HERE};
    uint32_t change = change_of(code[1]);
    if (order_change_of(order_kit_book(), change) == NULL || is_moving(change)) return;
    need(order_kit_tried(change, results[code[2] % 4u]));
    look();
}

static void op_yes(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    if (order_change_of(order_kit_book(), change) == NULL || is_moving(change)) return;
    need(order_kit_yes(change, 1u + code[2] % 3u));
    look();
}

static void op_ready(const uint8_t *code) {
    const uint8_t fits[] = {0, code[1], 0};
    op_offer(code);
    op_fits(fits);
    op_yes(code);
}

static void op_leaves(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    if (order_change_of(order_kit_book(), change) == NULL || is_moving(change)) return;
    need(order_kit_leaves(change));
    look();
}

static void op_outside(const uint8_t *code) {
    uint32_t project = 1u + code[1] % PROJECTS;
    fuzz_line *line = &world.lines[project];
    bool own = line->moving && code[2] % 4u == 0;
    uint32_t landing = own ? line->opened : line->landing + code[2] % 3u;
    landing_moved_outside mine = order_kit_opened_place(project);
    *line = (fuzz_line){.landing = landing, .opened = line->opened, .moving = line->moving};
    world.marks++;
    need(own ? order_kit_seen_outside(&mine) : order_kit_latest(project, landing, world.marks));
    look();
}

static void keep_proof(const order_line *line) {
    fuzz_line *mine = &world.lines[line->project];
    if (line->now.out == 0) return;
    if (line->now.stage == ORDER_HOSTED) mine->hosted = true;
    if (line->now.stage != ORDER_BUILDS) return;
    mine->build = line->now.build;
    memcpy(mine->tree, line->now.tree, sizeof mine->tree);
}

static order_kit_reply spoiled(uint8_t code) {
    order_kit_reply says = {.verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4};
    if (code == 0) says.stored = 1;
    if (code == 1) says.not_covered = "one";
    if (code == 2) says.covered = 3;
    if (code == 3) says.level = BUILDASK_REHEARSAL;
    if (code == 4) says.verdict = BUILDASK_MACHINE_FAULT;
    if (code == 5) says.what = LANDING_CAME_WITHDRAWN;
    if (code == 6) says.required = 0;
    says.another_key = code == 7;
    says.another_answer = code == 8;
    says.lost = code == 9;
    says.fewer_checks = code == 10;
    return says;
}

static void op_green(const uint8_t *code) {
    const order_line *line = line_at(code[1]);
    if (line->now.build == 0) return;
    if (line->now.stage == ORDER_LISTS) {
        need(order_kit_lists(line->project));
    } else {
        keep_proof(line);
        need(order_kit_green(line->project));
    }
    look();
}

static bool is_fine_when_hosted(uint8_t spoil) {
    return spoil == 0 || spoil == 3 || spoil == 10;
}

static void op_says_little(const uint8_t *code) {
    const order_line *line = line_at(code[1]);
    if (line->now.build == 0) return;
    order_kit_reply says = spoiled(code[2] % SPOILS);
    uint8_t stage = line->now.stage;
    uint8_t out = line->now.out;
    if (stage == ORDER_HOSTED && is_fine_when_hosted(code[2] % SPOILS)) return;
    need(order_kit_answers(line->project, &says));
    need(line->now.stage == stage || stage == ORDER_LISTS);
    need(says.another_key ? line->now.out == out : true);
    look();
}

static void op_red(const uint8_t *code) {
    const order_line *line = line_at(code[1]);
    if (line->now.build == 0) return;
    order_kit_reply says = {.verdict = BUILDASK_RED, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4};
    says.red = 1u + code[2] % 3u;
    says.red_checks = code[2] / 4u % 2u;
    world.says_red = line->now.out != 0 && (line->now.stage == ORDER_BUILDS || line->now.stage == ORDER_HOSTED);
    need(order_kit_answers(line->project, &says));
    look();
}

static void op_commits(const uint8_t *code) {
    static const uint8_t results[] = {LANDING_FITTED_FITS, LANDING_FITTED_FITS, LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_NOT_LATEST};
    const order_line *line = line_at(code[1]);
    if (line->now.stage != ORDER_COMMITS || line->now.out == 0) return;
    need(order_kit_commits(line->project, results[code[2] % 4u]));
    look();
}

static void op_moved(const uint8_t *code) {
    static const uint8_t results[] = {LANDING_SAID_DONE, LANDING_SAID_WAS_DONE, LANDING_SAID_REFUSED, LANDING_SAID_NOT_DONE,
                                      LANDING_SAID_MOVED_BY_OTHER, LANDING_SAID_STOP_THE_LINE, LANDING_SAID_NOT_KNOWN};
    const order_line *line = line_at(code[1]);
    uint8_t result = results[code[2] % sizeof results];
    if (!world.lines[line->project].moving) return;
    if (result == LANDING_SAID_NOT_KNOWN && !order_kit_stores_move(line->project)) return;
    bool moved = result == LANDING_SAID_DONE || result == LANDING_SAID_WAS_DONE;
    world.says_moved = moved;
    need(order_kit_says_moved(line->project, result));
    need(order_kit_count(ORDER_WORLD_LANDED) == (moved ? 1 : 0));
    if (!moved && result != LANDING_SAID_NOT_KNOWN) world.lines[line->project].moving = false;
    look();
}

static void op_time(const uint8_t *code) {
    static const uint32_t seconds[] = {1, 1, 1, 1, 10, 60, 600, ORDER_KIT_LONG_S};
    need(order_kit_tick(seconds[code[1] % 8u]));
    look();
}

static void op_onward(const uint8_t *code) {
    static const uint8_t well[] = {0, 0, 0};
    const uint8_t mine[] = {0, code[1], 0};
    for (uint32_t round = 0; round < code[2] % ROUNDS; round++) {
        const order_try *now = &line_at(code[1])->now;
        if (now->out == 0) op_time(well);
        else if (now->stage == ORDER_COMMITS) op_commits(mine);
        else if (now->stage == ORDER_MOVES) op_moved(mine);
        else op_green(mine);
    }
}

static void op_wish(const uint8_t *code) {
    static const uint8_t reasons[] = {LANDING_REASON_STOPPED, LANDING_REASON_OTHER_WRITER, LANDING_REASON_OLD_NUMBER, LANDING_REASON_WRONG_TREE};
    bool stops = code[1] % 4u == 0;
    need(order_kit_wish(stops ? LANDING_WISH_STOP : LANDING_WISH_OPEN, stops ? 0 : reasons[code[2] % 4u]));
    look();
}

static void op_clock(const uint8_t *code) {
    static const int32_t jumps[] = {-1, -700, -100000, 3, 700, 100000, 0, 0};
    order_kit_clock(jumps[code[1] % 8u]);
    order_kit_clock_known(code[2] % 4u != 0);
    need(order_kit_tick(1));
    look();
}

static void op_start(const uint8_t *code) {
    if (code[1] % 4u != 0) return;
    world.starts++;
    need(order_kit_start(world.starts));
    look();
}

static const fuzz_op ops[] = {op_ready, op_ready, op_ready, op_offer, op_fits, op_tried, op_yes, op_leaves, op_outside, op_green, op_onward, op_onward,
                              op_onward, op_onward, op_says_little, op_red, op_commits, op_commits, op_moved, op_moved, op_wish, op_time,
                              op_time, op_time, op_time, op_time, op_time, op_clock, op_start};

static void begin(void) {
    memset(&world, 0, sizeof world);
    world.starts = 1;
    need(order_kit_open());
    for (uint32_t project = 1; project <= PROJECTS; project++) {
        world.lines[project].landing = FIRST_LANDING;
        need(order_kit_latest(project, FIRST_LANDING, project + OPS_MOST));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t used = 0;
    begin();
    for (uint32_t steps = 0; steps < OPS_MOST && size - used >= OP_BYTES; steps++) {
        ops[data[used] % (sizeof ops / sizeof ops[0])](data + used);
        used += OP_BYTES;
    }
    order_kit_clock_known(true);
    need(order_kit_tick(1));
    look();
    need(order_kit_folds_again());
    return 0;
}
