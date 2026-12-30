#include "tools/landmove/tests/landmove_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { KIT_RULES = 1, KIT_IMAGE, KIT_PROGRAM, KIT_JUDGE, KIT_SETTLED = 9 };

static const uint32_t parents[LANDMOVE_KIT_COMMITS] = {0, LANDMOVE_KIT_OLD, LANDMOVE_KIT_ONE, LANDMOVE_KIT_TWO, 0, 0, 0};

static void make_id(gitrun_id *made, char tag, uint32_t number) {
    (void)snprintf(made->hex, sizeof made->hex, "%c%039u", tag, number);
}

void landmove_kit_begin(landmove_kit *kit) {
    memset(kit, 0, sizeof *kit);
    for (uint32_t index = 0; index < LANDMOVE_KIT_COMMITS; index++) {
        landmove_kit_commit *commit = &kit->commits[index];
        make_id(&commit->commit, 'c', index);
        make_id(&commit->tree, 'd', index);
        commit->parent = parents[index];
        commit->parent_count = 1;
    }
    (void)snprintf(kit->commits[LANDMOVE_KIT_OFFER_ONE].message, LANDMOVE_KIT_ROOM, "First title\n\nWords.\n");
    (void)snprintf(kit->commits[LANDMOVE_KIT_OFFER_TWO].message, LANDMOVE_KIT_ROOM, "Second title\n");
    kit->version = LANDMOVE_GIT_LEAST;
    kit->place = LANDMOVE_KIT_OLD;
    kit->place_after = LANDMOVE_KIT_TWO;
    kit->newest = LANDMOVE_KIT_NEWEST;
    kit->newest_after = LANDMOVE_KIT_LANDING;
    kit->list = "rules.txt\tlines_open\njudge\tjudge\n";
    kit->path = "lib/one.c";
    kit->mode_after = "100644";
    kit->before = "one\ntwo\n";
    kit->after = "one\n";
    (void)snprintf(kit->tree_names[0], sizeof kit->tree_names[0], "git:%s", kit->commits[LANDMOVE_KIT_TWO].tree.hex);
    (void)snprintf(kit->tree_names[1], sizeof kit->tree_names[1], "git:%s", kit->commits[LANDMOVE_KIT_OLD].tree.hex);
    kit->question = (landquestion){
        .use = LANDQUESTION_LATEST, .tree = core_str_from_cstr(kit->tree_names[0]), .tree_ahead = core_str_from_cstr(kit->tree_names[1]),
        .target_count = LANDMOVE_KIT_PAIRS / LANDPROOF_MODE_COUNT, .targets = {{KIT_SETTLED}}, .required_checks_ahead = 1,
        .rules_ahead = {{KIT_RULES}}, .image_ahead = {{KIT_IMAGE}}, .program_ahead = {{KIT_PROGRAM}}, .judge = {{KIT_JUDGE}},
    };
}

void landmove_kit_ask(landmove_kit *kit) {
    core_buf_t into;
    (void)core_buf_init(&into, kit->question_text, sizeof kit->question_text);
    (void)landquestion_write(&into, &kit->question);
    (void)core_buf_init(&into, kit->build_text, sizeof kit->build_text);
    kit->build.question.project = core_str_from_cstr("kite");
    kit->build.question.wall_limit_ms = 600000;
    kit->build.question.memory_limit_bytes = 8000000000;
    kit->build.question.store = BUILDASK_STORE_ANY;
    (void)landproof_order(&into, &kit->build, &kit->question);
    kit->built = (buildask_answer){
        .key = kit->build.question.key, .asker = kit->build.question.asker, .engine = kit->build.question.engine,
        .verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE, .engine_class = BUILDASK_JUDGE,
        .required = LANDMOVE_KIT_PAIRS, .covered = LANDMOVE_KIT_PAIRS, .ran = LANDMOVE_KIT_PAIRS, .touched = 1, .check_count = 1,
        .touched_names = {core_str_from_cstr("lib/one.c")},
        .checks = {{.name = core_str_from_cstr("structure"), .version = {{1}}, .said = BUILDASK_CHECK_GREEN, .why = BUILDASK_ALWAYS}},
    };
}

static void write_landed(landmove_kit *kit, uint32_t place, landorder_number change) {
    static char author[LANDMOVE_KIT_ROOM];
    static landmark_mark mark;
    char hex[LANDMOVE_DIGEST_HEX + 1];
    core_buf_t left;
    core_buf_t into;
    landmove_kit_commit *landed = &kit->commits[LANDMOVE_KIT_OLD + place];
    const char *offered = kit->commits[LANDMOVE_KIT_OFFER_ONE + place - 1].message;
    for (size_t index = 0; index < LANDQUESTION_DIGEST_BYTES; index++) (void)snprintf(hex + index * 2, 3, "%02x", kit->question.digest.bytes[index]);
    (void)core_buf_init(&left, author, sizeof author);
    (void)landmark_read_offer(core_str_from_cstr(offered), &mark, &left);
    mark.landing = LANDMOVE_KIT_LANDING;
    mark.place = place;
    mark.total = 2;
    mark.change_count = 1;
    mark.changes[0] = (landmark_change){change.change, change.version};
    mark.question = core_str_from_cstr(hex);
    (void)core_buf_init(&into, landed->message, sizeof landed->message);
    (void)landmark_write(core_buf_str(&left), &mark, &into);
}

void landmove_kit_agree(landmove_kit *kit, uint32_t offer, landorder_kind_word kind, uint32_t who) {
    landorder_move *move = &kit->order.content.move;
    bool first = offer == LANDMOVE_KIT_OFFER_ONE;
    move->agreement[move->agreements] = (landorder_agreement){
        .agreement = first ? (landorder_number){57, 2} : (landorder_number){58, 1}, .commit = core_str_from_cstr(kit->commits[offer].commit.hex),
        .who = who, .kind = kind, .class = LANDORDER_CLASS_NONE, .settled = kind == LANDORDER_KIND_PROTECTED_FILE ? KIT_SETTLED : 0,
    };
    move->agreements++;
}

void landmove_kit_seal(landmove_kit *kit) {
    core_buf_t build;
    core_buf_t built;
    landorder_move *move = &kit->order.content.move;
    (void)core_buf_init(&build, kit->build_text, sizeof kit->build_text);
    (void)core_buf_init(&built, kit->built_text, sizeof kit->built_text);
    (void)buildask_order_write(&build, &kit->build);
    (void)buildask_answer_write(&built, &kit->built);
    write_landed(kit, 1, (landorder_number){57, 2});
    write_landed(kit, 2, (landorder_number){58, 1});
    kit->order.form = LANDORDER_FORM_MOVE;
    *move = (landorder_move){
        .repository = core_str_from_cstr("/home.git"), .moves = LANDORDER_MOVES_LATEST, .old = core_str_from_cstr(kit->commits[LANDMOVE_KIT_OLD].commit.hex),
        .new = core_str_from_cstr(kit->commits[LANDMOVE_KIT_TWO].commit.hex), .writer = 1, .question = core_str_from_cstr(kit->question_text),
        .order = core_buf_str(&build), .answer = core_buf_str(&built),
    };
    landmove_kit_agree(kit, LANDMOVE_KIT_OFFER_ONE, LANDORDER_KIND_READER, 4);
    landmove_kit_agree(kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_READER, 4);
}

void landmove_kit_good(landmove_kit *kit) {
    landmove_kit_begin(kit);
    landmove_kit_ask(kit);
    landmove_kit_seal(kit);
}

bool landmove_kit_run(landmove_kit *kit) {
    core_buf_t into;
    kit->moves = 0;
    kit->room.list_path = "list.tsv";
    (void)core_buf_init(&into, kit->text, sizeof kit->text);
    if (landorder_write(&into, &kit->order) != LANDORDER_FINE) return false;
    return landmove_read(&kit->room, core_buf_str(&into)) && landmove_run(&kit->room, landmove_kit_ops(), kit);
}

bool landmove_kit_says(const landmove_kit *kit, landorder_moved_word result, const char *why) {
    const landorder_moved *moved = &kit->room.answer.content.moved;
    bool same = moved->result == result && core_str_eq(moved->why, core_str_from_cstr(why));
    if (!same) (void)fprintf(stderr, "result %u, why: %s\n", moved->result, kit->room.why);
    return same;
}

bool landmove_kit_refuses(landmove_kit *kit, const char *why) {
    return landmove_kit_run(kit) && landmove_kit_says(kit, LANDORDER_MOVED_REFUSED, why) && kit->moves == 0 && kit->place == LANDMOVE_KIT_OLD;
}
