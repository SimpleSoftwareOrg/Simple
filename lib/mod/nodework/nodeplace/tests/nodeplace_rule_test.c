#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"

enum { NODE = 3, OTHER_NODE = 8, SLOT_LOOK = EV_SCOPE_SLOT * EV_SCOPE_KINDS, SLOT_PLACED = SLOT_LOOK + 1, MANY = 300,
       MILLISECOND_US = 1000 };

static nodeplace_question asked;
static nodeplace_node asked_node;
static uint32_t asked_count;
static nodeplace_answer fixed_answer;

static nodeplace_answer last_fit(const nodeplace_question *question) {
    for (uint32_t number = question->node_count; number > 0; number--) {
        if (!nodeplace_fits(&question->nodes[number - 1u], &question->demand)) continue;
        return (nodeplace_answer){.node = (uint16_t)(number - 1u), .reason = NODEPLACE_CHOSEN};
    }
    return (nodeplace_answer){.reason = NODEPLACE_NO_ROOM};
}

static nodeplace_answer fixed(const nodeplace_question *question) {
    asked = *question;
    asked_node = question->nodes[NODE];
    asked_count++;
    return fixed_answer;
}

static uint32_t choose(nodeplace_rule rule, const nodebook_state *book, nodeplace_answer *answers) {
    static nodeplace_node nodes[NODEBOOK_NODES];
    nodeplace_request request = {.book = book, .arrivals = farm_arrivals(), .nodes = nodes, .rule = rule};
    asked_count = 0;
    return nodeplace_choose(&request, answers);
}

static void look_with_last_fit(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    static nodeplace_node nodes[NODEBOOK_NODES];
    static nodeplace_answer answers[NODEPLACE_MOST];
    nodeplace_request request = {.book = ev_view_state(view, 0, sizeof(nodebook_state)), .nodes = nodes, .rule = last_fit,
                                 .arrivals = ev_view_state(view, 2, sizeof(nodeplace_arrivals)), .now_us = head->time_us};
    uint32_t count = nodeplace_choose(&request, answers);
    (void)payload;
    for (uint32_t index = 0; index < count; index++) {
        nodework_placed placed = {.job = answers[index].job, .cluster = 1, .epoch = NODEBOOK_EPOCH, .node = answers[index].node};
        unsigned char *place = ev_reserve(out, SLOT_PLACED, sizeof placed);
        if (place == NULL) return;
        memcpy(place, &placed, sizeof placed);
        ev_commit(out);
    }
}

static const ev_emit other_emits[] = {{.kind = SLOT_PLACED, .most = NODEPLACE_MOST, .entry = &nodework_placed_entry}};
static const ev_handler other_handlers[] = {{.kind = SLOT_LOOK, .least = sizeof(nodework_look), .entry = &nodework_look_entry,
                                             .handle = look_with_last_fit, .emits = other_emits, .emit_count = 1}};

static bool join_both(uint32_t amount) {
    nodework_demand size = farm_demand(amount);
    return farm_join(NODE, &size) && farm_join(OTHER_NODE, &size);
}

static void t_another_rule_places_through_the_same_function(ctest_t *test) {
    static ev_module other;
    nodeplace_setup setup = {0};
    nodework_demand demand = farm_demand(1);
    farm_placed placed = {0};
    other = nodeplace_module;
    other.handlers = other_handlers;
    CHECK(test, farm_open_with(&other, &setup));
    CHECK(test, join_both(1));
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.node, OTHER_NODE);
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.node, NODE);
}

static void check_open_with(ctest_t *test, uint32_t rule, uint32_t cluster) {
    nodeplace_setup setup = {.rule = rule, .cluster = cluster};
    nodework_demand demand = farm_demand(1);
    CHECK(test, farm_open_with(&nodeplace_module, &setup));
    CHECK(test, join_both(1));
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
}

static void t_an_unknown_rule_or_cluster_0_places_nothing(ctest_t *test) {
    check_open_with(test, 0, FARM_CLUSTER);
    check_open_with(test, NODEPLACE_LEAST_LOADED + 1, FARM_CLUSTER);
    check_open_with(test, UINT32_MAX, FARM_CLUSTER);
    check_open_with(test, NODEPLACE_FIRST_FIT, 0);
}

static nodebook_state *own_book(uint32_t jobs) {
    static nodebook_state book;
    memset(&book, 0, sizeof book);
    book.nodes[NODE] = (nodebook_node){.size = farm_demand(10), .health = NODEWORK_HEALTHY};
    book.nodes[OTHER_NODE] = book.nodes[NODE];
    for (uint32_t index = 0; index < jobs; index++) {
        book.jobs[index] = (nodebook_job){.number = index + 1u, .demand = farm_demand(1), .phase = NODEBOOK_JOB_OPEN,
                                          .work_class = NODEWORK_PURE};
    }
    return &book;
}

static void check_unused(ctest_t *test, const nodebook_state *book, nodeplace_answer answer) {
    nodeplace_answer answers[2];
    fixed_answer = answer;
    CHECK_EQ_U64(test, choose(fixed, book, answers), 0);
    CHECK_EQ_U64(test, asked_count, 1);
}

static void t_an_answer_that_names_a_node_without_room_is_not_used(ctest_t *test) {
    nodeplace_answer answers[2];
    nodebook_state *book = own_book(1);
    CHECK(test, farm_open());
    fixed_answer = (nodeplace_answer){.node = NODE};
    CHECK_EQ_U64(test, choose(fixed, book, answers), 1);
    CHECK_EQ_U64(test, answers[0].job, 1);
    check_unused(test, book, (nodeplace_answer){.node = NODE, .reason = NODEPLACE_NO_ROOM});
    check_unused(test, book, (nodeplace_answer){.node = NODEBOOK_NODES});
    check_unused(test, book, (nodeplace_answer){.node = UINT16_MAX});
    check_unused(test, book, (nodeplace_answer){.node = 0});
    book->jobs[0].demand.disk_operations = 11;
    check_unused(test, book, (nodeplace_answer){.node = NODE});
}

static uint32_t choose_soft(const nodebook_state *book, nodeplace_answer *answers) {
    static nodeplace_node nodes[NODEBOOK_NODES];
    nodeplace_request request = {.book = book, .arrivals = farm_arrivals(), .nodes = nodes, .rule = fixed,
                                 .fits = nodeplace_least_fits};
    return nodeplace_choose(&request, answers);
}

static void t_the_check_of_the_row_lets_threads_pass_but_not_memory(ctest_t *test) {
    nodeplace_answer answers[2];
    nodebook_state *book = own_book(1);
    CHECK(test, farm_open());
    fixed_answer = (nodeplace_answer){.node = NODE};
    book->jobs[0].demand.cpu_milli = 11;
    CHECK_EQ_U64(test, choose(fixed, book, answers), 0);
    CHECK_EQ_U64(test, choose_soft(book, answers), 1);
    book->jobs[0].demand.memory_bytes = 11 * FARM_KIB;
    CHECK_EQ_U64(test, choose_soft(book, answers), 0);
    book->jobs[0].demand = (nodework_demand){.disk_bytes = 11 * FARM_KIB};
    CHECK_EQ_U64(test, choose_soft(book, answers), 0);
}

static void t_the_last_free_row_of_the_book_is_given_once(ctest_t *test) {
    nodeplace_answer answers[2];
    nodebook_state *book = own_book(2);
    CHECK(test, farm_open());
    for (uint32_t index = 1; index < NODEBOOK_TRIES; index++) {
        book->tries[index] = (nodebook_try){.key = {.seq = index}, .node = NODEBOOK_NODES - 1, .phase = NODEBOOK_CLOSED};
    }
    CHECK_EQ_U64(test, choose(nodeplace_first_fit, book, answers), 1);
    CHECK_EQ_U64(test, answers[0].job, 1);
    book->tries[0] = book->tries[1];
    CHECK_EQ_U64(test, choose(nodeplace_first_fit, book, answers), 0);
}

static void t_the_question_shows_demand_wait_and_every_node(ctest_t *test) {
    nodeplace_answer answers[2];
    nodebook_state *book = own_book(2);
    nodework_demand room = farm_demand(8);
    nodework_demand size = farm_demand(10);
    CHECK(test, farm_open());
    book->tries[0] = (nodebook_try){.key = {.seq = 9}, .job = 1, .node = NODE, .phase = NODEBOOK_STARTED};
    book->jobs[0].demand = farm_demand(2);
    book->jobs[1].demand.cpu_milli = 7;
    fixed_answer = (nodeplace_answer){.reason = NODEPLACE_NO_ROOM};
    CHECK_EQ_U64(test, choose(fixed, book, answers), 0);
    CHECK_EQ_U64(test, asked_count, 1);
    CHECK_EQ_U64(test, asked.node_count, NODEBOOK_NODES);
    CHECK_EQ_MEM(test, &asked.demand, sizeof asked.demand, &book->jobs[1].demand, sizeof asked.demand);
    CHECK_EQ_MEM(test, &asked_node.size, sizeof size, &size, sizeof size);
    CHECK_EQ_MEM(test, &asked_node.room, sizeof room, &room, sizeof room);
    CHECK_EQ_U64(test, asked_node.open_tries, 1);
    CHECK_EQ_U64(test, asked_node.health, NODEWORK_HEALTHY);
    CHECK(test, asked_node.open);
}

static void t_the_second_question_shows_the_try_just_given(ctest_t *test) {
    nodeplace_answer answers[2];
    nodebook_state *book = own_book(2);
    nodework_demand room = farm_demand(9);
    CHECK(test, farm_open());
    fixed_answer = (nodeplace_answer){.node = NODE};
    CHECK_EQ_U64(test, choose(fixed, book, answers), 2);
    CHECK_EQ_U64(test, asked_count, 2);
    CHECK_EQ_U64(test, asked_node.open_tries, 1);
    CHECK_EQ_U64(test, asked_node.places, 1);
    CHECK_EQ_MEM(test, &asked_node.room, sizeof room, &room, sizeof room);
}

static uint64_t wait_at(int64_t now_us) {
    static nodeplace_node nodes[NODEBOOK_NODES];
    nodeplace_answer answers[2];
    nodeplace_request request = {.book = farm_book(), .arrivals = farm_arrivals(), .nodes = nodes, .rule = fixed,
                                 .now_us = now_us};
    fixed_answer = (nodeplace_answer){.reason = NODEPLACE_NO_ROOM};
    return nodeplace_choose(&request, answers) == 0 ? asked.waited_ms : UINT64_MAX;
}

static void t_the_wait_is_counted_from_the_arrival(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    CHECK(test, farm_open());
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, wait_at(FARM_START_US + 7 * MILLISECOND_US + 999), 7);
    CHECK_EQ_U64(test, wait_at(FARM_START_US), 0);
    CHECK_EQ_U64(test, wait_at(FARM_START_US - 5 * MILLISECOND_US), 0);
    CHECK_EQ_U64(test, wait_at(INT64_MIN), 0);
    CHECK(test, farm_open());
    farm_set_time(INT64_MIN);
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, wait_at(FARM_START_US), 0);
}

static void finish_all(ctest_t *test) {
    farm_end end = {.node = NODE, .phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_EXIT};
    CHECK_EQ_I64(test, farm_report_all(&end), EVTEST_OK);
    farm_list_clear();
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
}

static void t_arrivals_of_finished_and_dropped_jobs_make_room(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(1);
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODE, &size));
    for (uint32_t index = 0; index < MANY; index++) {
        CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
        finish_all(test);
    }
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_AWAY), EVTEST_OK);
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK(test, farm_arrivals()->rows[NODEBOOK_JOBS - 1].job != 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    finish_all(test);
    farm_set_time(FARM_START_US + MILLISECOND_US);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_SUSPECT), EVTEST_OK);
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_I64(test, farm_arrivals()->rows[0].time_us, FARM_START_US + MILLISECOND_US);
}

static void t_a_job_given_up_leaves_the_arrivals(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    farm_placed placed = {0};
    CHECK(test, farm_open());
    CHECK(test, join_both(1));
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    for (uint32_t tries = 0; tries < NODEBOOK_FAILURES_MOST; tries++) {
        CHECK(test, farm_arrivals()->rows[0].job != 0);
        CHECK(test, farm_placed_at(0, &placed));
        CHECK_EQ_I64(test, farm_refuse(placed.seq, placed.event.node, NODEWORK_CLOSED), EVTEST_OK);
    }
    CHECK_EQ_U64(test, farm_arrivals()->rows[0].job, 0);
}

static void t_first_fit_says_why_it_names_no_node(ctest_t *test) {
    nodeplace_node nodes[2] = {{.room = farm_demand(1)}, {.room = farm_demand(5)}};
    nodeplace_question question = {.nodes = nodes, .node_count = 2, .demand = farm_demand(2)};
    CHECK_EQ_U64(test, nodeplace_first_fit(&question).reason, NODEPLACE_NO_OPEN_NODE);
    nodes[0].open = true;
    CHECK_EQ_U64(test, nodeplace_first_fit(&question).reason, NODEPLACE_NO_ROOM);
    nodes[1].open = true;
    CHECK_EQ_U64(test, nodeplace_first_fit(&question).reason, NODEPLACE_CHOSEN);
    CHECK_EQ_U64(test, nodeplace_first_fit(&question).node, 1);
}

CTEST_SUITE("nodeplace_rule",
            {"another_rule_places_through_the_same_function", t_another_rule_places_through_the_same_function},
            {"an_unknown_rule_or_cluster_0_places_nothing", t_an_unknown_rule_or_cluster_0_places_nothing},
            {"an_answer_that_names_a_node_without_room_is_not_used",
             t_an_answer_that_names_a_node_without_room_is_not_used},
            {"the_check_of_the_row_lets_threads_pass_but_not_memory",
             t_the_check_of_the_row_lets_threads_pass_but_not_memory},
            {"the_last_free_row_of_the_book_is_given_once", t_the_last_free_row_of_the_book_is_given_once},
            {"the_question_shows_demand_wait_and_every_node", t_the_question_shows_demand_wait_and_every_node},
            {"the_second_question_shows_the_try_just_given", t_the_second_question_shows_the_try_just_given},
            {"the_wait_is_counted_from_the_arrival", t_the_wait_is_counted_from_the_arrival},
            {"arrivals_of_finished_and_dropped_jobs_make_room", t_arrivals_of_finished_and_dropped_jobs_make_room},
            {"a_job_given_up_leaves_the_arrivals", t_a_job_given_up_leaves_the_arrivals},
            {"first_fit_says_why_it_names_no_node", t_first_fit_says_why_it_names_no_node})
