#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/src/order_part.h"

enum { TREE_COUNT = 2, FRESH = 1, PLACE_OF_ONE = 2, MS_IN_S = 1000 };

typedef struct names {
    landask_tree trees[TREE_COUNT];
    landask_tools tools;
} names;

static core_str_t name_tree(char name[ORDER_NAME_BYTES], const uint8_t *tree, uint32_t id_bytes) {
    static const char kind[] = "git:";
    uint32_t taken = id_bytes < LANDING_DIGEST_BYTES ? id_bytes : LANDING_DIGEST_BYTES;
    memcpy(name, kind, sizeof kind - 1);
    core_hex_write(name + sizeof kind - 1, tree, taken);
    return (core_str_t){name, sizeof kind - 1 + taken * CORE_HEX_SIGNS_OF_BYTE};
}

static void name_all(const order_step *step, const order_line *line, names *into) {
    landquestion *question = &step->scratch->question;
    question->tree = name_tree(step->scratch->names[0], line->now.tree, line->id_bytes);
    question->tree_ahead = name_tree(step->scratch->names[1], line->tree, line->id_bytes);
    into->trees[0].name = question->tree;
    into->trees[1].name = question->tree_ahead;
    memcpy(into->trees[0].tree.bytes, line->now.tree, sizeof line->now.tree);
    memcpy(into->trees[1].tree.bytes, line->tree, sizeof line->tree);
    memcpy(into->tools.image.bytes, question->image_ahead.bytes, sizeof into->tools.image.bytes);
    memcpy(into->tools.engine.bytes, question->program_ahead.bytes, sizeof into->tools.engine.bytes);
}

static bool fill_settings(const order_step *step, uint32_t project) {
    const order_project *settings = order_settings(step->seen.projects, project);
    landquestion *question = &step->scratch->question;
    if (settings == NULL) return false;
    memset(question, 0, sizeof *question);
    question->use = LANDQUESTION_LATEST;
    question->required_checks_ahead = settings->checks;
    memcpy(question->rules_ahead.bytes, settings->rules, sizeof settings->rules);
    memcpy(question->image_ahead.bytes, settings->image, sizeof settings->image);
    memcpy(question->program_ahead.bytes, settings->program, sizeof settings->program);
    memcpy(question->judge.bytes, settings->judge, sizeof settings->judge);
    return true;
}

static bool fill_case(const order_step *step, uint32_t project, landask_case *given) {
    const order_project *settings = order_settings(step->seen.projects, project);
    const hands_project *home = order_home(step->seen.homes, project);
    if (settings == NULL || home == NULL) return false;
    *given = (landask_case){.question = &step->scratch->question, .project = core_str_from_cstr(home->build_name),
                            .wall_limit_ms = settings->limit_ms, .memory_limit_bytes = home->memory_limit_bytes,
                            .modes = BUILDASK_RELEASE | BUILDASK_SANITIZER, .store = BUILDASK_STORE_NONE};
    return true;
}

static landing_asked begin_asked(const order_step *step, const order_line *line) {
    bool again = line->now.failures != 0;
    const order_project *settings = order_settings(step->seen.projects, line->project);
    landing_asked event = {.build = step->after->newest_build + 1, .change = line->now.change, .version = line->now.version,
                           .landing = line->landing, .limit_ms = settings == NULL ? 1 : settings->limit_ms, .project = line->project,
                           .use = LANDING_USE_LATEST, .why = LANDING_ASKS_ALONE, .depth = 1, .fresh = FRESH, .try = 1,
                           .id_bytes = line->id_bytes, .tree_kind = LANDING_TREE_GIT};
    if (again) {
        event.why = LANDING_ASKS_AGAIN;
        event.about = line->now.build;
        event.place = PLACE_OF_ONE;
        event.try = line->now.failures < UINT8_MAX ? line->now.failures + 1 : UINT8_MAX;
    }
    memcpy(event.tree, line->now.tree, sizeof event.tree);
    memcpy(event.ahead, line->tree, sizeof event.ahead);
    return event;
}

static void ask(const order_step *step, const landing_asked *event, core_str_t text) {
    uint32_t len = 0;
    if (!core_narrow_u32(text.len, &len)) return;
    ev_bytes tail = {.bytes = (const unsigned char *)text.ptr, .len = len};
    order_put_tail(step->out, order_emit_asked(step->out, event, tail.len), tail);
    order_book_on_asked(step->after, step->head, event, tail);
}

static bool make_lists(const order_step *step, const order_line *line) {
    order_scratch *scratch = step->scratch;
    core_buf_t tree;
    core_buf_t ahead;
    landask_case given;
    names known;
    if (!fill_settings(step, line->project) || !fill_case(step, line->project, &given)) return false;
    memcpy(scratch->question.program_ahead.bytes, order_settings(step->seen.projects, line->project)->look, LANDING_DIGEST_BYTES);
    name_all(step, line, &known);
    landask_table table = {.trees = known.trees, .tree_count = TREE_COUNT, .tools = &known.tools, .tool_count = 1};
    landask_list_bufs into = {&tree, &ahead};
    if (!core_buf_init(&tree, scratch->build_text[0], sizeof scratch->build_text[0])) return false;
    if (!core_buf_init(&ahead, scratch->build_text[1], sizeof scratch->build_text[1])) return false;
    return landask_ask_lists(&into, &given, &table, &scratch->lists) == LANDASK_FINE;
}

static const order_change *change_to_ask(const order_step *step, order_line *line) {
    const order_change *row = order_change_of(step->after, line->now.change);
    if (order_holds(step->after, line)) return row;
    row = order_front(step->after, line->project);
    if (row == NULL) return NULL;
    memset(&line->now, 0, sizeof line->now);
    line->now.change = row->change;
    line->now.version = row->version;
    memcpy(line->now.tree, row->tree, sizeof line->now.tree);
    return row;
}

bool order_ask_lists(const order_step *step, const order_line *line) {
    order_line *mine = order_line_row(step->after, line->project);
    if (mine == NULL || change_to_ask(step, mine) == NULL) return false;
    if (!make_lists(step, mine)) {
        order_shut(step, mine->project, LANDING_REASON_NO_SETTINGS);
        return true;
    }
    landing_asked event = begin_asked(step, mine);
    event.form = LANDING_FORM_LIST;
    memcpy(event.key, step->scratch->lists.tree.key.bytes, sizeof event.key);
    ask(step, &event, (core_str_t){NULL, 0});
    return true;
}

bool order_make_build(const order_step *step, const order_line *line, core_str_t text) {
    order_scratch *scratch = step->scratch;
    core_buf_t into;
    landask_case given;
    names known;
    if (landquestion_read(text, &scratch->question) != LANDQUESTION_FINE || !fill_case(step, line->project, &given)) return false;
    landquestion_digest digest = scratch->question.digest;
    name_all(step, line, &known);
    scratch->question.digest = digest;
    landask_table table = {.trees = known.trees, .tree_count = TREE_COUNT, .tools = &known.tools, .tool_count = 1};
    if (!core_buf_init(&into, scratch->build_text[0], sizeof scratch->build_text[0])) return false;
    memset(&scratch->build, 0, sizeof scratch->build);
    return landask_question(&into, &given, &table, &scratch->build.question) == LANDASK_FINE;
}

void order_ask_build(const order_step *step, const order_line *line, core_str_t text) {
    landing_asked event = begin_asked(step, line);
    if (!order_make_build(step, line, text) || !core_narrow_u16(text.len, &event.question_bytes) ||
        event.question_bytes > LANDING_QUESTION_BYTES_MOST) {
        order_shut(step, line->project, LANDING_REASON_NO_SETTINGS);
        return;
    }
    event.form = LANDING_FORM_GREEN;
    memcpy(event.key, step->scratch->build.question.key.bytes, sizeof event.key);
    memcpy(event.question, step->scratch->question.digest.bytes, sizeof event.question);
    ask(step, &event, text);
}

static bool key_of_commit(const order_step *step, const order_line *line, uint8_t key[LANDING_DIGEST_BYTES]) {
    const hands_project *home = order_home(step->seen.homes, line->project);
    core_buf_t into;
    if (home == NULL || !core_buf_init(&into, step->scratch->text, sizeof step->scratch->text)) return false;
    core_buf_put_str(&into, core_str_from_cstr("hosted-1\nproject "));
    core_buf_put_str(&into, core_str_from_cstr(home->build_name));
    core_buf_put_str(&into, core_str_from_cstr("\ncommit "));
    core_buf_put_str(&into, name_tree(step->scratch->names[0], line->now.commit, line->id_bytes));
    core_buf_put_str(&into, core_str_from_cstr("\n"));
    core_str_t text = core_buf_str(&into);
    return !core_buf_overflow(&into) && sha256_of(text.ptr, text.len, key);
}

bool order_ask_hosted(const order_step *step, const order_line *line) {
    landing_asked event = begin_asked(step, line);
    event.form = LANDING_FORM_HOSTED;
    event.limit_ms = ORDER_HOSTED_MOST_S * MS_IN_S;
    memcpy(event.question, line->now.commit, sizeof event.question);
    if (!key_of_commit(step, line, event.key)) {
        order_shut(step, line->project, LANDING_REASON_NO_SETTINGS);
        return true;
    }
    ask(step, &event, (core_str_t){NULL, 0});
    return true;
}

bool order_write_question(const order_step *step, const order_line *line, const landing_listed *listed, core_str_t *text) {
    landquestion *question = &step->scratch->question;
    core_buf_t into;
    names known;
    uint64_t gone_count = question->gone_count;
    landquestion_digest gone = question->gone;
    if (!fill_settings(step, line->project) || !core_buf_init(&into, step->scratch->text, sizeof step->scratch->text)) return false;
    name_all(step, line, &known);
    question->gone_count = gone_count;
    question->gone = gone;
    question->target_count = listed->count;
    memcpy(question->targets.bytes, listed->targets, sizeof listed->targets);
    if (landquestion_write(&into, question) != LANDQUESTION_FINE) return false;
    *text = core_buf_str(&into);
    return true;
}
