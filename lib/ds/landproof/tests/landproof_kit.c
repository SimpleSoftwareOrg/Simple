#include "lib/ds/landproof/tests/landproof_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { KIT_RULES = 1, KIT_IMAGE, KIT_PROGRAM, KIT_JUDGE, KIT_GONE, KIT_NAMES = 24 };

#define KIT_TREE "git:0123456789abcdef0123456789abcdef01234567"
#define KIT_AHEAD "git:89abcdef0123456789abcdef0123456789abcdef"

static const buildask_engine kit_engines[] = {{{{KIT_PROGRAM}}, BUILDASK_JUDGE}};

static const char *const kit_names[KIT_NAMES] = {
    "simple://lib/a:a_test",   "simple://lib/b:b_test",   "simple://lib/c:c_test",   "simple://lib/d:d_test",   "simple://lib/e:e_test",
    "simple://lib/f:f_test",   "simple://lib/g:g_test",   "simple://lib/h:h_test",   "simple://lib/i:i_test",   "simple://lib/j:j_test",
    "simple://lib/k:k_test",   "simple://lib/l:l_test",   "simple://lib/m:m_test",   "simple://lib/n:n_test",   "simple://lib/o:o_test",
    "simple://lib/p:p_test",   "simple://lib/q:q_test",   "simple://lib/r:r_test",   "simple://lib/s:s_test",   "simple://lib/t:t_test",
    "simple://lib/u:u_test",   "simple://lib/v:v_test",   "simple://lib/w:w_test",   "simple://lib/x:x_test",
};

core_str_t landproof_kit_name(uint64_t red) {
    return core_str_from_cstr(kit_names[red % KIT_NAMES]);
}

void landproof_kit_question(landproof_kit *kit, uint64_t variant) {
    core_buf_t into;
    kit->question = (landquestion){
        .use = LANDQUESTION_LATEST,
        .tree = core_str_from_cstr(KIT_TREE),
        .tree_ahead = core_str_from_cstr(KIT_AHEAD),
        .target_count = LANDPROOF_KIT_PAIRS / LANDPROOF_MODE_COUNT,
        .required_checks_ahead = LANDPROOF_KIT_PAIRS,
        .gone_count = variant + 1u,
        .gone = {{KIT_GONE}},
        .rules_ahead = {{KIT_RULES}},
        .image_ahead = {{KIT_IMAGE}},
        .program_ahead = {{KIT_PROGRAM}},
        .judge = {{KIT_JUDGE}},
    };
    kit->ready = sha256_of(LANDPROOF_KIT_TARGETS, sizeof LANDPROOF_KIT_TARGETS - 1u, kit->question.targets.bytes)
              && core_buf_init(&into, kit->text, sizeof kit->text) && landquestion_write(&into, &kit->question) == LANDQUESTION_FINE;
    kit->ask.question = &kit->question;
}

void landproof_kit_order(landproof_kit *kit) {
    core_buf_t into;
    memset(&kit->order, 0, sizeof kit->order);
    kit->order.question.project = core_str_from_cstr("simple");
    kit->order.question.wall_limit_ms = 600000;
    kit->order.question.memory_limit_bytes = 8000000000;
    kit->order.question.store = BUILDASK_STORE_ANY;
    kit->ready = kit->ready && core_buf_init(&into, kit->text, sizeof kit->text) && landproof_order(&into, &kit->order, &kit->question);
    kit->ask.order = &kit->order;
}

void landproof_kit_answer(landproof_kit *kit, uint64_t number) {
    memset(&kit->answer, 0, sizeof kit->answer);
    kit->answer.key = kit->order.question.key;
    kit->answer.asker = kit->order.question.asker;
    kit->answer.engine = kit->order.question.engine;
    kit->answer.verdict = BUILDASK_GREEN;
    kit->answer.level = BUILDASK_SHARED_MACHINE;
    kit->answer.engine_class = BUILDASK_JUDGE;
    kit->answer.required = LANDPROOF_KIT_PAIRS;
    kit->answer.covered = LANDPROOF_KIT_PAIRS;
    kit->answer.ran = LANDPROOF_KIT_PAIRS;
    kit->answer.touched = 1;
    kit->answer.check_count = 1;
    kit->answer.checks[0] = (buildask_check_row){.name = core_str_from_cstr("structure"), .said = BUILDASK_CHECK_GREEN, .why = BUILDASK_ALWAYS};
    kit->ask.answer = &kit->answer;
    kit->ask.number = number;
    kit->ask.lines = kit->lines;
    kit->ask.line_count = 0;
    kit->ask.level = BUILDASK_SHARED_MACHINE;
}

void landproof_kit_begin(landproof_kit *kit) {
    memset(kit, 0, sizeof *kit);
    kit->rules = (buildask_rules){.image = {{KIT_IMAGE}}, .engines = kit_engines, .engine_count = 1};
    kit->ask.rules = &kit->rules;
    landproof_kit_question(kit, 0);
    landproof_kit_order(kit);
    landproof_kit_answer(kit, LANDPROOF_KIT_NUMBER);
}

void landproof_kit_red(landproof_kit *kit, uint64_t reds) {
    kit->answer.verdict = BUILDASK_RED;
    kit->answer.red = reds;
    for (uint64_t red = 0; red < reds && red < BUILDASK_REDS; red++) kit->answer.reds[red].name = landproof_kit_name(red);
}

void landproof_kit_line(landproof_kit *kit, uint64_t red, landproof_why why) {
    landproof_line *line = &kit->lines[kit->ask.line_count];
    *line = (landproof_line){.check = landproof_kit_name(red), .number = LANDPROOF_KIT_RUN + red, .why = why};
    if (why == LANDPROOF_UNSTEADY) line->tree = kit->order.question.tree;
    kit->ask.line_count++;
}

landproof_result landproof_kit_judge(landproof_kit *kit) {
    landproof_judge(&kit->proof, &kit->ask, &kit->room, &kit->view);
    return kit->view.result;
}

bool landproof_kit_lands(const landproof_kit *kit) {
    return kit->ready && landproof_may_land(&kit->question, &kit->view);
}
