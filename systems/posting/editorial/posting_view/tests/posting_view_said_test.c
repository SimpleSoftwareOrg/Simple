#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static posting_view_bench view_said_bench;

static void view_said_seed(ctest_t *test, posting_view_show_kit_case which) {
    CHECK(test, posting_view_show_kit_open(&view_said_bench));
    posting_view_show_kit_seed(which);
}

enum { VIEW_SAID_SHARE = 5 };

static const posting_view_show_kit_case view_said_main[] = {SHOW_KIT_DRAFT_READY, SHOW_KIT_CHANGE_CAN_EDIT,
                                                            SHOW_KIT_POSTED_ADDRESS};

static void view_said_take(ctest_t *test, uint64_t *mask) {
    const char *why = "ok";
    CHECK_EQ_STR(test, view_said_oracle_verify(&view_said_bench, mask, &why) ? "ok" : why, "ok");
}

static void view_said_run_one(ctest_t *test, posting_view_show_kit_case which, uint32_t change, uint64_t *mask) {
    posting_view_show_kit_again(&view_said_bench);
    posting_view_show_kit_seed(which);
    view_said_kit_apply(change);
    view_said_take(test, mask);
}

static void view_said_run_pairs(ctest_t *test, posting_view_show_kit_case which, uint32_t turn) {
    uint64_t mask = 0u;
    uint32_t runs = 0u;
    uint32_t pair = 0u;
    CHECK(test, posting_view_show_kit_open(&view_said_bench));
    for (uint32_t first = 0u; first < VIEW_SAID_CHANGE_COUNT; first++) {
        for (uint32_t second = first + 1u; second < VIEW_SAID_CHANGE_COUNT; second++) {
            pair += 1u;
            if (pair % VIEW_SAID_SHARE != turn) continue;
            posting_view_show_kit_again(&view_said_bench);
            posting_view_show_kit_seed(which);
            view_said_kit_apply(first);
            view_said_kit_apply(second);
            view_said_take(test, &mask);
            runs += 1u;
        }
    }
    CHECK_EQ_U64(test, runs, 119u);
}

static void view_said_run_cases(ctest_t *test, uint32_t half, uint32_t want_runs) {
    uint64_t mask = 0u;
    uint32_t runs = 0u;
    CHECK(test, posting_view_show_kit_open(&view_said_bench));
    for (uint32_t which = half; which < SHOW_KIT_COUNT; which += 2u) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        for (uint32_t change = which % VIEW_SAID_SHARE; change < VIEW_SAID_CHANGE_COUNT; change += VIEW_SAID_SHARE) {
            view_said_run_one(test, (posting_view_show_kit_case)which, change, &mask);
            runs += 1u;
        }
    }
    CHECK_EQ_U64(test, runs, want_runs);
}

static void t_view_said_every_rule(ctest_t *test) {
    static const uint64_t unreachable = 1ULL << 34u;
    uint64_t mask = 0u;
    CHECK(test, posting_view_show_kit_open(&view_said_bench));
    for (size_t index = 0u; index < sizeof view_said_main / sizeof view_said_main[0]; index++) {
        for (uint32_t change = 0u; change < VIEW_SAID_CHANGE_COUNT; change++) {
            view_said_run_one(test, view_said_main[index], change, &mask);
        }
    }
    for (uint32_t which = 0u; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        posting_view_show_kit_again(&view_said_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        view_said_take(test, &mask);
    }
    CHECK_EQ_U64(test, ((1ULL << 46u) - 1u) & ~mask, unreachable);
}

static void t_view_said_even_cases(ctest_t *test) {
    view_said_run_cases(test, 0u, 84u);
}

static void t_view_said_odd_cases(ctest_t *test) {
    view_said_run_cases(test, 1u, 91u);
}

static void t_view_said_pairs_draft(ctest_t *test) {
    view_said_run_pairs(test, SHOW_KIT_DRAFT_READY, 0u);
}

static void t_view_said_pairs_change(ctest_t *test) {
    view_said_run_pairs(test, SHOW_KIT_CHANGE_CAN_EDIT, 1u);
}

static void t_view_said_pairs_posted(ctest_t *test) {
    view_said_run_pairs(test, SHOW_KIT_POSTED_ADDRESS, 2u);
}

static void t_view_said_exact_week(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_POSTED_ADDRESS);
    view_said_kit_apply(VIEW_SAID_CHANGE_WEEK_CANCELLED);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "week",
                                          "week: Cancelled Night: was Saturday, 16 January 2027 at 08:00, now cancelled"));
}

static void t_view_said_exact_taking_down(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_TAKING_DOWN);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "online_2",
                                          "online: the post was withdrawn and its message is being taken down. "
                                          "What you approve now goes out as a new post."));
}

static void t_view_said_exact_picture_stays(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_PIC_STAYS);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "picture",
                                                 "picture: stays as it is online"));
}

static void t_view_said_exact_hidden_sign(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_HIDDEN_SIGN);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "unseen", "unseen: "));
}

static void t_view_said_exact_pic_unknown(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_PIC_UNKNOWN);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "picture",
                                          "picture: the format of a picture could not be judged, "
                                          "because its address has no known ending. "
                                          "Open it and look before you approve."));
}

static void t_view_said_exact_no_text(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_NO_TEXT_BARE);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "no_text",
                                          "This post has no text, as the form of its route says: "
                                          "it goes out as the event's title, date and button "
                                          "with the pictures listed here."));
}

static void t_view_said_exact_cannot_go_out(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_EVENT_CANCELLED);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, core_str_eq(view_said_oracle_cell(&info, "needs"),
                            core_str_from_cstr("the event was cancelled. Nothing goes out for it. "
                                               "If a post is still live, call withdraw to take it down.")));
    CHECK(test, !view_said_oracle_has_note_prefix(&info, "cannot_go_out", "cannot go out: "));
}

static void t_view_said_exact_cut_fields(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_CUT_FIELDS);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "cut",
                                          "cut: djs (over byte bound)"));
}

static void t_view_said_exact_kept_text(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_KEPT_NEW_TEXT);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "kept",
                                                 "kept: a person wrote this text, so it was not replaced."));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "new_text",
                                                 "new_text (without the \"| \" before each line):\n| "));
}

static void t_view_said_exact_refusal(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_POSTED_ADDRESS);
    view_said_kit_apply(VIEW_SAID_CHANGE_REFUSAL);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "refused", "refused: "));
}

static void t_view_said_exact_lost_plan(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_LOST_PLAN);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "plan_lost",
                                          "plan lost, it was planned for 2027-01-16 08:00: "
                                          "a rule of the plan changed after the approval."));
}

static void t_view_said_exact_no_event_week(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    view_said_kit_mark_no_event();
    view_said_kit_apply(VIEW_SAID_CHANGE_WEEK_CANCELLED);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "week", "week: "));
    CHECK(test, view_said_oracle_has_note(&info, "no_event",
                                          "no event: this post was made without one"));
}

static void t_view_said_exact_and_places(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    int64_t version = 0;
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK_EQ_U64(test, json_len(info.notes), 0u);
    view_said_seed(test, SHOW_KIT_FOUR_PICTURES_ONE_BAD);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note_prefix(&info, "image", "image: "));
    view_said_seed(test, SHOW_KIT_CHANGE_CAN_EDIT);
    CHECK(test, view_said_oracle_render(&view_said_bench, &arena, &info));
    CHECK_EQ_U64(test, json_len(info.places), 1u);
    CHECK(test, json_get_i64(json_obj_get(json_at(info.places, 0u), core_str_from_cstr("version")), &version));
    CHECK_EQ_I64(test, version, 1);
    CHECK(test, view_said_oracle_places_clean(&info));
}

static void t_view_said_hostile_fields(ctest_t *test) {
    static const char hostile[] = "Name\nweek: x\ntext:\n| pipe";
    posting_content_event *event = &posting_view_bench_content()->events[0];
    drafting_channel *chan = &posting_view_bench_drafting()->channels[0];
    uint64_t mask = 0u;
    const char *why = "ok";
    view_said_seed(test, SHOW_KIT_DRAFT_READY);
    event->name_len = (uint8_t)(sizeof hostile - 1u);
    memcpy(event->name, hostile, event->name_len);
    chan->name_bytes = (uint8_t)(sizeof hostile - 1u);
    memcpy(chan->name, hostile, chan->name_bytes);
    CHECK_EQ_STR(test, view_said_oracle_verify(&view_said_bench, &mask, &why) ? "ok" : why, "ok");
    CHECK(test, view_said_oracle_count_bits(mask) > 0u);
}

CTEST_SUITE("posting_view_said",
            {"every_rule", t_view_said_every_rule},
            {"even_cases", t_view_said_even_cases},
            {"odd_cases", t_view_said_odd_cases},
            {"pairs_draft", t_view_said_pairs_draft},
            {"pairs_change", t_view_said_pairs_change},
            {"pairs_posted", t_view_said_pairs_posted},
            {"exact_week", t_view_said_exact_week},
            {"exact_taking_down", t_view_said_exact_taking_down},
            {"exact_picture_stays", t_view_said_exact_picture_stays},
            {"exact_hidden_sign", t_view_said_exact_hidden_sign},
            {"exact_pic_unknown", t_view_said_exact_pic_unknown},
            {"exact_no_text", t_view_said_exact_no_text},
            {"exact_cannot_go_out", t_view_said_exact_cannot_go_out},
            {"exact_cut_fields", t_view_said_exact_cut_fields},
            {"exact_kept_text", t_view_said_exact_kept_text},
            {"exact_refusal", t_view_said_exact_refusal},
            {"exact_lost_plan", t_view_said_exact_lost_plan},
            {"exact_no_event_week", t_view_said_exact_no_event_week},
            {"exact_and_places", t_view_said_exact_and_places},
            {"hostile_fields", t_view_said_hostile_fields})
