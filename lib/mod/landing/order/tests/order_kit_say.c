#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { SAY_BLOBS = 6, SAY_BLOB_ROOM = 8192, SAY_TEXTS = 32, SAY_READER = 9000 };

enum { SAY_CHANGE = 100, SAY_TREE = 100000, SAY_COMMIT = 200000, SAY_LANDS = 300000 };

typedef struct say_blob {
    uint8_t hash[LANDING_DIGEST_BYTES];
    uint32_t bytes;
    char text[SAY_BLOB_ROOM];
} say_blob;

static say_blob blobs[SAY_BLOBS];
static uint32_t next_blob;
static buildask_answer answer;

const unsigned char *order_kit_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    for (uint32_t index = 0; index < SAY_BLOBS; index++) {
        if (blobs[index].bytes == 0 || memcmp(blobs[index].hash, hash, sizeof blobs[index].hash) != 0) continue;
        *bytes = blobs[index].bytes;
        return (const unsigned char *)blobs[index].text;
    }
    return NULL;
}

static void forget(const uint8_t hash[LANDING_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < SAY_BLOBS; index++) {
        if (memcmp(blobs[index].hash, hash, sizeof blobs[index].hash) == 0) blobs[index].bytes = 0;
    }
}

static uint32_t keep(core_str_t text, uint8_t hash[LANDING_DIGEST_BYTES], bool lost) {
    say_blob *blob = &blobs[next_blob % SAY_BLOBS];
    if (text.len == 0 || text.len > sizeof blob->text || !sha256_of(text.ptr, text.len, hash)) return 0;
    next_blob++;
    forget(hash);
    memcpy(blob->hash, hash, sizeof blob->hash);
    memcpy(blob->text, text.ptr, text.len);
    blob->bytes = lost ? 0 : text.len & UINT32_MAX;
    return text.len & UINT32_MAX;
}

void order_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark) {
    memset(place, 0, LANDING_DIGEST_BYTES);
    memset(place, 7, ORDER_KIT_ID_BYTES);
    memcpy(place, &mark, sizeof mark);
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    return order_kit_step(kind, payload, bytes) == EVTEST_OK;
}

bool order_kit_latest(uint32_t project, uint32_t landing, uint32_t mark) {
    landing_moved_outside event = {.landing = landing, .project = project, .line = LANDING_LINE_LATEST, .id_bytes = ORDER_KIT_ID_BYTES,
                                   .tree_kind = LANDING_TREE_GIT};
    order_kit_id(event.commit, SAY_COMMIT + mark);
    order_kit_id(event.tree, SAY_TREE + mark);
    return step(ORDER_WORLD_MOVED_OUTSIDE, &event, sizeof event);
}

landing_moved_outside order_kit_opened_place(uint32_t project) {
    const order_try *now = &order_kit_line(project)->now;
    landing_moved_outside event = {.landing = now->landing, .project = project, .line = LANDING_LINE_LATEST, .id_bytes = ORDER_KIT_ID_BYTES,
                                   .tree_kind = LANDING_TREE_GIT};
    memcpy(event.commit, now->commit, sizeof event.commit);
    memcpy(event.tree, now->tree, sizeof event.tree);
    return event;
}

bool order_kit_seen_outside(const landing_moved_outside *event) {
    return step(ORDER_WORLD_MOVED_OUTSIDE, event, sizeof *event);
}

static uint32_t version_of(uint32_t change) {
    const order_change *row = order_change_of(order_kit_book(), change);
    return row == NULL ? 1 : row->version;
}

static uint32_t project_of(uint32_t change) {
    const order_change *row = order_change_of(order_kit_book(), change);
    return row == NULL ? 1 : row->project;
}

bool order_kit_offer(uint32_t change, uint32_t version, uint32_t project) {
    landing_offered event = {.item = {.seq = change, .cluster = 1, .epoch = 1}, .brought = 1, .word = change, .project = project,
                             .change = change, .version = version, .person = 4, .word_kind = LANDING_WORD_ITEM,
                             .source = LANDING_SOURCE_HOOK, .id_bytes = ORDER_KIT_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    order_kit_id(event.commit, change * SAY_CHANGE + version);
    return step(ORDER_WORLD_OFFERED, &event, sizeof event);
}

static uint64_t want(uint32_t change, const order_line *line) {
    struct {
        landing_fit_wanted event;
        landing_fit_row row;
    } order = {.event = {.on_landing = line->landing, .changes = 1, .what = LANDING_FIT_TREES, .id_bytes = ORDER_KIT_ID_BYTES},
               .row = {.change = change, .version = version_of(change)}};
    memcpy(order.event.on_commit, line->commit, sizeof order.event.on_commit);
    order_kit_id(order.row.commit, change * SAY_CHANGE + order.row.version);
    return step(ORDER_WORLD_FIT_WANTED, &order, sizeof order.event + sizeof order.row) ? order_kit_seq() : 0;
}

static landing_fitted fitted_of(uint64_t wanted, uint32_t change, const order_line *line) {
    return (landing_fitted){.wanted = wanted, .change = change, .version = version_of(change), .on_landing = line->landing, .step = 1,
                            .steps = 1, .result = LANDING_FITTED_FITS, .built_on = LANDING_BUILT_ON_NOTHING, .layout = LANDING_LAYOUT_SAME,
                            .protected = LANDING_GUARD_NOBODY, .id_bytes = ORDER_KIT_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
}

static uint32_t tree_mark(uint32_t change, const order_line *line) {
    return SAY_TREE + line->landing * SAY_CHANGE + change;
}

bool order_kit_fits(uint32_t change, uint8_t guard) {
    const order_line *line = order_kit_line(project_of(change));
    if (line == NULL) return false;
    uint64_t wanted = want(change, line);
    line = order_kit_line(project_of(change));
    landing_fitted event = fitted_of(wanted, change, line);
    event.protected = guard;
    order_kit_id(event.tree, tree_mark(change, line));
    return wanted != 0 && step(ORDER_WORLD_FITTED, &event, sizeof event);
}

bool order_kit_tried(uint32_t change, uint8_t result) {
    const order_line *line = order_kit_line(project_of(change));
    if (line == NULL) return false;
    uint64_t wanted = want(change, line);
    landing_fitted event = fitted_of(wanted, change, order_kit_line(project_of(change)));
    event.result = result;
    event.protected = LANDING_GUARD_NOT_KNOWN;
    return wanted != 0 && step(ORDER_WORLD_FITTED, &event, sizeof event);
}

bool order_kit_yes(uint32_t change, uint32_t reader) {
    landing_agreed event = {.run = {.seq = reader, .cluster = 1, .epoch = 1}, .answer_to = 1, .change = change,
                            .version = version_of(change), .kind = LANDING_AGREES_READ, .role = LANDING_ROLE_READER,
                            .id_bytes = ORDER_KIT_ID_BYTES};
    order_kit_id(event.commit, change * SAY_CHANGE + event.version);
    if (!step(ORDER_WORLD_AGREED, &event, sizeof event)) return false;
    landing_answered taken = {.about = order_kit_seq(), .answer_to = 1, .change = change, .version = event.version, .result = LANDING_RESULT_TAKEN};
    return step(ORDER_WORLD_ANSWERED, &taken, sizeof taken);
}

bool order_kit_joins(uint32_t change, uint32_t seat, uint8_t class) {
    landing_joined event = {.seat = seat, .change = change, .version = version_of(change), .project = project_of(change), .class = class};
    return step(ORDER_WORLD_JOINED, &event, sizeof event);
}

bool order_kit_holds(uint32_t change, uint8_t why) {
    const order_change *row = order_change_of(order_kit_book(), change);
    landing_held event = {.seat = row == NULL ? 0 : row->seat, .change = change, .version = version_of(change), .project = project_of(change),
                          .why = why};
    return step(ORDER_WORLD_HELD, &event, sizeof event);
}

bool order_kit_leaves(uint32_t change) {
    const order_change *row = order_change_of(order_kit_book(), change);
    landing_left event = {.change = change, .version = version_of(change), .seat = row == NULL ? 0 : row->seat, .project = project_of(change),
                          .why = LANDING_LEFT_WITHDRAWN, .person = 4, .id_bytes = ORDER_KIT_ID_BYTES};
    return step(ORDER_WORLD_LEFT, &event, sizeof event);
}

bool order_kit_ready(uint32_t change, uint32_t project) {
    return order_kit_offer(change, 1, project) && order_kit_fits(change, LANDING_GUARD_NOBODY) && order_kit_yes(change, SAY_READER)
        && order_kit_joins(change, change, 0);
}

bool order_kit_wish(uint8_t what, uint8_t reason) {
    landing_wished event = {.answer_to = 1, .person = 4, .what = what, .reason = reason};
    return step(ORDER_WORLD_WISHED, &event, sizeof event);
}

static void add_reds(const order_kit_reply *says) {
    static const char *const names[] = {"//lib/a:a_test", "//lib/b:b_test"};
    answer.red = says->red;
    for (uint32_t index = 0; index < says->red && index < BUILDASK_REDS; index++) {
        answer.reds[index] = (buildask_red){core_str_from_cstr(names[index % 2]), core_str_from_cstr("want 1, got 2"), answer.machine};
    }
}

static void add_checks(const order_kit_reply *says, uint32_t greens) {
    static const char *const names[] = {"structure", "words", "sizes"};
    answer.check_count = says->without_checks ? 0 : greens + says->red_checks;
    for (uint32_t index = 0; index < answer.check_count && index < BUILDASK_CHECKS; index++) {
        answer.checks[index] = (buildask_check_row){.name = core_str_from_cstr(index < greens ? names[index % 3] : "ranges"),
                                                    .said = index < greens ? BUILDASK_CHECK_GREEN : BUILDASK_CHECK_RED, .why = BUILDASK_ALWAYS};
        if (index >= greens && says->red_on_trial) answer.checks[index].why = BUILDASK_TRIAL;
        memset(answer.checks[index].version.bytes, 1, sizeof answer.checks[index].version.bytes);
    }
    if (says->idle_check) answer.checks[0].said = BUILDASK_CHECK_DID_NOT_RUN;
    if (says->trial_check) answer.checks[0].why = BUILDASK_TRIAL;
}

static void begin_answer(const order_try *now, bool another) {
    memset(&answer, 0, sizeof answer);
    memcpy(answer.key.bytes, now->key, sizeof answer.key.bytes);
    if (another) answer.key.bytes[0] ^= 1u;
    memcpy(answer.asker.bytes, now->question, sizeof answer.asker.bytes);
}

static void fill_answer(const order_line *line, const order_kit_reply *says) {
    const order_project *project = order_kit_project(line->project);
    begin_answer(&line->now, says->another_answer);
    memcpy(answer.engine.bytes, project->program, sizeof answer.engine.bytes);
    answer.verdict = says->verdict;
    answer.level = says->level;
    answer.engine_class = BUILDASK_JUDGE;
    answer.machine = 3;
    answer.required = says->required;
    answer.covered = says->covered;
    answer.ran = says->covered;
    answer.stored = says->stored;
    answer.ended_ms = 4000;
    if (says->not_covered != NULL) answer.not_covered = core_str_from_cstr(says->not_covered);
    add_reds(says);
    add_checks(says, says->fewer_checks ? project->checks - 1 : project->checks);
}

static core_str_t write_answer(const order_line *line, const order_kit_reply *says) {
    static char room[SAY_BLOB_ROOM];
    core_buf_t into;
    if (says->lists != NULL) return core_str_from_cstr(says->lists);
    fill_answer(line, says);
    if (!core_buf_init(&into, room, sizeof room) || !buildask_answer_write(&into, &answer)) return (core_str_t){NULL, 0};
    return core_buf_str(&into);
}

bool order_kit_answers(uint32_t project, const order_kit_reply *says) {
    const order_line *line = order_kit_line(project);
    if (line == NULL) return false;
    landing_answer_came event = {.build = line->now.build, .what = says->what == 0 ? LANDING_CAME_ANSWER : says->what};
    memcpy(event.key, line->now.key, sizeof event.key);
    if (says->another_key) event.key[0] ^= 1u;
    event.answer_bytes = keep(write_answer(line, says), event.answer, says->lost);
    if (says->cut) event.answer_bytes++;
    if (says->with_log) event.log_bytes = keep(core_str_from_cstr("what the build said"), event.log, false);
    return event.answer_bytes != 0 && step(ORDER_WORLD_ANSWER_CAME, &event, sizeof event);
}

bool order_kit_lists(uint32_t project) {
    return order_kit_answers(project, &(order_kit_reply){.lists = "//a:t //b:t\n//a:t //c:t\n"});
}

bool order_kit_green(uint32_t project) {
    const order_line *line = order_kit_line(project);
    uint32_t count = line != NULL && line->now.stage == ORDER_HOSTED ? ORDER_KIT_JOBS : 4;
    order_kit_reply says = {.verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE, .required = count, .covered = count};
    return order_kit_answers(project, &says);
}

bool order_kit_commits(uint32_t project, uint8_t result) {
    const order_line *line = order_kit_line(project);
    if (line == NULL) return false;
    landing_fitted event = fitted_of(line->now.wanted, line->now.change, line);
    event.result = result;
    if (result == LANDING_FITTED_FITS) {
        memcpy(event.tree, line->now.tree, sizeof event.tree);
        order_kit_id(event.commit, SAY_LANDS + line->now.change);
    }
    return step(ORDER_WORLD_FITTED, &event, sizeof event);
}

landing_said order_kit_word(uint32_t project, uint8_t result) {
    const order_line *line = order_kit_line(project);
    landing_said event = {.order = line->now.wanted, .try = 1, .attempt = order_kit_book()->newest_attempt, .program = LANDING_PROGRAM_MOVE,
                          .result = result, .id_bytes = ORDER_KIT_ID_BYTES, .project = project};
    if (result == LANDING_SAID_REFUSED) event.refusal = LANDING_WONT_NO_PROOF;
    if (result == LANDING_SAID_DONE || result == LANDING_SAID_WAS_DONE) {
        memcpy(event.commit, line->now.commit, sizeof event.commit);
        memcpy(event.tree, line->now.tree, sizeof event.tree);
        event.newest_landing = line->landing + 1;
    }
    return event;
}

bool order_kit_says(const landing_said *event) {
    return step(ORDER_WORLD_SAID, event, sizeof *event);
}

bool order_kit_says_moved(uint32_t project, uint8_t result) {
    if (order_kit_line(project) == NULL) return false;
    landing_said event = order_kit_word(project, result);
    return order_kit_says(&event);
}

static bool go_on(uint32_t project) {
    const order_try *now = &order_kit_line(project)->now;
    if (now->out == 0) return order_kit_tick(1);
    if (now->stage == ORDER_LISTS) return order_kit_lists(project);
    if (now->stage == ORDER_COMMITS) return order_kit_commits(project, LANDING_FITTED_FITS);
    return order_kit_green(project);
}

bool order_kit_until(uint32_t project, order_stage stage) {
    for (uint32_t turn = 0; turn < SAY_TEXTS; turn++) {
        const order_try *now = &order_kit_line(project)->now;
        if (now->stage == stage && now->out != 0) return true;
        if (!go_on(project)) return false;
    }
    return false;
}

bool order_kit_begins(uint32_t change) {
    return order_kit_open() && order_kit_latest(1, 4, 1) && order_kit_ready(change, 1);
}

bool order_kit_stands_at(uint32_t change, order_stage stage) {
    return order_kit_begins(change) && order_kit_until(1, stage);
}

const landing_told *order_kit_last_told(void) {
    static const landing_told nothing;
    static landing_told told;
    return order_kit_out(ORDER_WORLD_TOLD, 0, &told, sizeof told) ? &told : &nothing;
}

const landing_left *order_kit_last_left(void) {
    static const landing_left nothing;
    static landing_left left;
    return order_kit_out(ORDER_WORLD_LEFT, 0, &left, sizeof left) ? &left : &nothing;
}
