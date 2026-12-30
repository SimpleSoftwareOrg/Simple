#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/relbook/tests/relbook_story.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 2097152, STEPS_MOST = 40, STEPS_LEAST = 12, REFOLD_EVERY = 16, PICKS = 26, RELEASES = 12,
       PLANS = 7, PEOPLE = 40, PROJECTS = 2, SYSTEMS = 3 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
    uint32_t made;
} reader;

typedef struct witness {
    uint64_t release;
    uint32_t reach;
    uint32_t person_words;
    bool stopped;
} witness;

static const char *const plans[PLANS] = {
    relbook_story_usual, relbook_story_copy,
    "relplan 1\nstep shadow wait 1h\nstep person\nstep share country=3 good\nstep share 5%\n"
    "step share 50% wait 1d good\nstep all\nstep attach\nend\n",
    "relplan 1\nstep person\nstep share 10%\nstep share 20%\nstep all\nend\n", "relplan 1\nstep shadow yes\nstep person\nend\n",
    "relplan 1\nstep all\nend\n", "relplan 1\nstep shadow yes\nstep copy\nstep share 10%\nstep all\nend\n"};
static const char *const systems[] = {"till", "door", "bar"};

static char made[512];
static size_t made_bytes;

static witness seen[PROJECTS][256];
static bool opened;
static uint32_t runs;
static uint64_t highest[PROJECTS];
static uint64_t judged_good;
static uint32_t project = 1;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input) {
    if (input->position < input->size) return input->data[input->position++];
    input->made = input->made * 1664525u + 1013904223u;
    return input->made >> 24u;
}

static void choose_project(uint32_t pick) {
    project = pick % PROJECTS + 1u;
    relbook_story_in(project);
}

static witness *witness_of(uint32_t of_project, uint64_t release) {
    return &seen[(of_project - 1u) % PROJECTS][release % 256u];
}

static uint64_t release_near(reader *input) {
    uint32_t pick = take(input) % RELEASES;
    uint64_t last = highest[project - 1u];
    return last > pick ? last - pick : 1u;
}

static uint64_t next_number(reader *input, uint32_t pick) {
    return highest[project - 1u] + (pick % 7u == 0u ? take(input) % 3u : 1u);
}

static void add(const char *text) {
    size_t bytes = strlen(text);
    require(made_bytes + bytes < sizeof made);
    memcpy(made + made_bytes, text, bytes + 1u);
    made_bytes += bytes;
}

static void add_step(reader *input, const char *kind) {
    static const char *const words[] = {"", " yes", " wait 1h", " wait 1d good", " answers 5", " wait 1d", " good", " answers 9 yes"};
    add("step ");
    add(kind);
    add(words[take(input) % 8u]);
    add("\n");
}

static const char *made_plan(reader *input) {
    static const char *const middles[] = {"person", "copy", "person", "copy"};
    static const char *const shares[] = {"share country=3", "share 1%", "share 33.33%", "share 99.99%"};
    uint32_t pick = take(input);
    uint32_t first = pick >> 2u & 3u;
    made_bytes = 0;
    add("relplan 1\n");
    if (pick % 8u != 0u) add_step(input, "shadow");
    if (pick % 16u != 1u) add_step(input, middles[pick & 3u]);
    for (uint32_t place = first; place < first + (pick >> 4u & 3u) + 1u && place < 4u; place++) add_step(input, shares[place]);
    if (pick < 192u) add_step(input, "all");
    if (pick % 5u == 0u) add_step(input, "attach");
    add("end\n");
    return made;
}

static const char *plan_of(reader *input) {
    uint32_t pick = take(input) % (3u * PLANS);
    return pick < PLANS ? plans[pick] : made_plan(input);
}

static void step_order(reader *input) {
    uint32_t pick = take(input);
    uint64_t *last = &highest[project - 1u];
    relbook_story story = relbook_story_of(next_number(input, pick), plan_of(input));
    bool is_new = story.release == *last + 1u;
    story.system = systems[pick % SYSTEMS];
    story.after = (uint8_t)(take(input) % 6u + 1u);
    story.before = pick % 6u == 0u ? (uint8_t)(take(input) % 6u + 1u) : relbook_story_served(story.project, story.system);
    story.approval = take(input) % 32u;
    story.approval_what = take(input) % (RELBOOK_KINDS + 1u) & UINT8_MAX;
    story.replay = pick % 5u == 0u ? RELEASE_NOT_PROVEN : RELEASE_GREEN;
    story.way = pick % 4u == 0u ? RELEASE_AS_SWITCH : RELEASE_AS_FILE;
    if (pick % 13u == 0u) story.way = RELEASE_AS_WHOLE;
    story.nobody = pick % 11u == 0u;
    if (strstr(story.plan, "step copy") != NULL) story.declaration = "reldecl 1\nperson no shared\nend\n";
    if (is_new) *last = story.release;
    require(relbook_story_order(&story));
    require(relbook_last(relbook_bench_book(), project) == *last);
    if (is_new && story.way == RELEASE_AS_WHOLE) require(relbook_story_reason(story.release) == RELEASE_WAY_NOT_SERVED);
}

static uint32_t rounds[RELBOOK_OPEN];

static void note_rounds(void) {
    for (uint32_t place = 0; place < relbook_bench_book()->count; place++) rounds[place] = relbook_bench_book()->rows[place].round;
}

static void forget_words(void) {
    const relbook_book *book = relbook_bench_book();
    for (uint32_t place = 0; place < book->count; place++) {
        const relbook_row *row = &book->rows[place];
        if (row->round != rounds[place]) witness_of(row->project, row->release)->person_words &= (2u << row->step) - 1u;
    }
}

static void step_found(reader *input) {
    uint32_t pick = take(input);
    uint8_t digest = (uint8_t)(take(input) % 6u + 1u);
    uint32_t bars = relbook_bench_book()->bar_count;
    const char *system = systems[pick % SYSTEMS];
    uint32_t before = take(input) % 6u;
    const relbook_pair *pair;
    note_rounds();
    require(relbook_story_runs(project, system, digest, before & UINT8_MAX));
    forget_words();
    pair = relbook_story_pair(project, system);
    require(pair != NULL && (pair->new_digest[0] == digest || relbook_story_served(project, system) == digest));
    require(relbook_bench_book()->bar_count == bars);
}

static void step_freeze(reader *input) {
    release_frozen event = {.person = take(input) % 2u};
    event.is_on = take(input) % 2u & 1u;
    event.reason = (uint8_t)(take(input) % 3u + 1u);
    event.project = take(input) % (PROJECTS + 1u);
    require(relbook_bench_step(RELBOOK_BENCH_FROZEN, &event, sizeof event));
}

static void step_figures(reader *input) {
    release_figures event = relbook_story_figures(release_near(input), take(input) * 3u, take(input) % 4u);
    uint32_t pick = take(input);
    event.ready = pick % 8u != 0u;
    event.named = pick % 3u != 0u;
    if (pick % 13u == 0u) event.step = (uint16_t)(event.step + 1u) % RELEASE_STEPS_MOST;
    if (event.ready != 0u && event.judged == RELEASE_JUDGED_NOT_WORSE) judged_good = event.release;
    require(relbook_story_send(&event));
}

static void note_word(const release_agreed *event) {
    witness *known = witness_of(event->project, event->release);
    if (relbook_may_agree(relbook_bench_book(), event) == RELBOOK_COUNTS) known->person_words |= 1u << event->step;
}

static void step_yes(reader *input) {
    release_agreed event = {.release = release_near(input), .project = project, .number = take(input), .person = take(input) % 3u};
    const relbook_row *row = relbook_story_row(event.release);
    uint32_t pick = take(input);
    event.step = (uint16_t)(pick % 5u == 0u || row == NULL ? pick % RELEASE_STEPS_MOST + 1u : row->step + 1u);
    event.what = (uint8_t)(pick % 3u + 1u);
    event.round = row == NULL ? 0u : row->round - (pick % 23u == 0u && row->round > 0u);
    if (event.step > RELEASE_STEPS_MOST) event.step = RELEASE_STEPS_MOST;
    note_word(&event);
    require(relbook_bench_step(RELBOOK_BENCH_AGREED, &event, sizeof event));
}

static void step_other(reader *input, uint32_t pick) {
    uint64_t release = release_near(input);
    release_ended failed = {.release = release, .project = project, .result = RELEASE_WAY_BACK_FAILED};
    if (pick == 0u) require(relbook_story_stop(release, (uint8_t)(take(input) % 2u + 1u)));
    if (pick == 1u) require(relbook_story_guard(release));
    if (pick == 2u || pick == 3u) require(relbook_story_found(release, take(input) % PEOPLE));
    if (pick == 4u) require(relbook_story_copy_until(release, relbook_bench_now() + (int64_t)take(input) - 9));
    if (pick == 5u) step_freeze(input);
    if (pick == 6u) require(relbook_bench_restart());
    if (pick == 7u) require(relbook_bench_fold(RELBOOK_BENCH_ENDED, &failed, sizeof failed));
}

static uint32_t reach_of(uint32_t stage) {
    static const uint8_t reaches[] = {0, 0, 0, 1, 2, 3, 3};
    return reaches[stage];
}

static void check_first_step(const release_moved *moved) {
    const relbook_book *book = relbook_bench_book();
    uint32_t place = relbook_place(book, moved->project, moved->release);
    const relbook_row *row = place < book->count ? &book->rows[place] : NULL;
    require(row != NULL && !relbook_barred(book, row->new_digest, row->approval_what, row->approval));
    if (row != NULL && book->systems[row->system].before.live != 0u) {
        require(memcmp(book->systems[row->system].before.new_digest, row->old_digest, sizeof row->old_digest) == 0);
    }
}

static void check_moved(const release_moved *moved) {
    witness *known = witness_of(moved->project, moved->release);
    const relbook_row *row = relbook_story_row(moved->release);
    bool word = (known->person_words >> moved->step & 1u) != 0u;
    if (known->release != moved->release) *known = (witness){.release = moved->release, .person_words = known->person_words};
    require(!known->stopped && (moved->by_whom == RELEASE_BY_PERSON) == word);
    require(row == NULL || !relbook_held(relbook_bench_book(), row->project));
    if (moved->step == 1u) check_first_step(moved);
    if (reach_of(moved->stage) >= 2u && known->reach < 2u) require(word);
    if (moved->stage == RELEASE_TO_ALL && !word) require(judged_good == moved->release);
    if (moved->stage == RELEASE_ATTACHED) require(word);
    require(reach_of(moved->stage) >= known->reach);
    known->reach = reach_of(moved->stage);
}

static void note_end(const release_ended *ended) {
    if (ended->result >= RELEASE_KNOWN || ended->reason == RELEASE_NUMBER_JUMPS) return;
    witness_of(ended->project, ended->release)->stopped = ended->result != RELEASE_LIVE;
}

static void check_outputs(void) {
    const evtest *bench = &relbook_bench_kit()->bench;
    for (uint32_t index = 0; index < evtest_output_count(bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        require(evtest_output(bench, index, &head, &payload));
        if (head.kind == RELBOOK_BENCH_MOVED) {
            release_moved moved;
            memcpy(&moved, payload, sizeof moved);
            check_moved(&moved);
        }
        if (head.kind == RELBOOK_BENCH_ENDED) {
            release_ended ended;
            memcpy(&ended, payload, sizeof ended);
            note_end(&ended);
        }
    }
}

static void check_shares(void) {
    const relbook_book *book = relbook_bench_book();
    for (uint32_t index = 0; index < SYSTEMS * PROJECTS; index++) {
        relbook_service service;
        uint32_t place;
        if (!relbook_share(book, index / SYSTEMS + 1u, core_str_from_cstr(systems[index % SYSTEMS]), &service)) continue;
        place = relbook_place(book, index / SYSTEMS + 1u, service.share.release);
        require(place < book->count || service.share.all);
        if (place == book->count || book->rows[place].stage >= RELEASE_TO_ALL) continue;
        require(!service.share.all && (service.share.parts == 0u || book->rows[place].stage == RELEASE_A_SHARE));
        require(service.share.always == 0u || service.share.always == book->rows[place].customer);
    }
}

static void check_book(void) {
    const relbook_book *book = relbook_bench_book();
    uint32_t waiting = 0;
    for (uint32_t place = 0; place < book->count; place++) {
        const relbook_row *row = &book->rows[place];
        if (row->step == 0u) waiting++;
        require(book->systems[row->system].project == row->project);
        for (uint32_t before = 0; before < place; before++) {
            require(row->release != book->rows[before].release || row->project != book->rows[before].project);
            require(row->system != book->rows[before].system || row->step == 0u);
        }
    }
    require(waiting <= RELBOOK_WAITING && book->ended_count <= RELBOOK_ENDED && book->bar_count <= RELBOOK_BARRED);
}

static void step_late(reader *input, uint32_t pick) {
    if (pick >= 24u) step_found(input);
    else require(relbook_story_tick(take(input) * 900u));
}

static void one_step(reader *input) {
    uint32_t choice = take(input);
    uint32_t pick = choice % PICKS;
    choose_project(choice / PICKS);
    if (pick < 8u) step_other(input, pick);
    if (pick >= 8u && pick < 11u) step_order(input);
    if (pick >= 11u && pick < 16u) step_figures(input);
    if (pick >= 16u && pick < 20u) step_yes(input);
    if (pick >= 20u) step_late(input, pick);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .made = runs};
    for (size_t place = 0; place < size; place++) input.made = (input.made ^ data[place]) * 16777619u;
    if (!opened || relbook_bench_kit()->journal_used > JOURNAL_REOPEN || highest[0] > 200u || highest[1] > 200u) {
        require(relbook_bench_open());
        memset(seen, 0, sizeof seen);
        memset(highest, 0, sizeof highest);
        opened = true;
    }
    for (uint32_t index = 0; index < STEPS_MOST && (index < STEPS_LEAST || input.position < input.size); index++) {
        judged_good = 0;
        one_step(&input);
        check_outputs();
        check_shares();
        check_book();
    }
    if (++runs % REFOLD_EVERY == 0u) require(relbook_bench_refolds());
    return 0;
}
