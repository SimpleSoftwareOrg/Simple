#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, OP_KINDS = 8, NODES = 3, REFOLD_EVERY = 16, SIZE_MOST = 24, SIZE_FIRST = 8, DEMAND_MOST = 6,
       REASONS = 4, TIME_STEP_US = 100000, WORKS = 4, WORK_MS = 60000 };

typedef evtest_rc (*fuzz_op)(const uint8_t *code);

static nodework_demand limits[NODES];
static uint32_t rule;

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t node_of(uint8_t code) {
    return (uint16_t)(code % NODES);
}

static nodework_demand amounts(uint8_t base, uint8_t shape, uint32_t most) {
    nodework_demand demand = farm_demand(base % most);
    farm_set_figure(&demand, shape % FARM_FIGURES, shape / FARM_FIGURES % most);
    return demand;
}

static evtest_rc op_want(const uint8_t *code) {
    nodework_demand demand = amounts(code[1], code[2], DEMAND_MOST);
    uint32_t work = code[3] / 2u % WORKS;
    uint8_t work_class = (uint8_t)(NODEWORK_PURE + code[3] % 2u);
    return farm_want_work(&demand, work_class, work == 0 ? UINT32_MAX : work * WORK_MS) != 0 ? EVTEST_OK : EVTEST_ARG;
}

static const nodebook_try *row_of(uint8_t code) {
    const nodebook_state *book = farm_book();
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &book->tries[(index + code) % NODEBOOK_TRIES];
        if (row->phase != NODEBOOK_FREE) return row;
    }
    return NULL;
}

static void list_rows(uint16_t node, uint8_t detail) {
    uint32_t mixed = detail;
    farm_list_clear();
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &farm_book()->tries[index];
        nodework_seen *seen;
        if (row->phase == NODEBOOK_FREE || row->node != node) continue;
        mixed = mixed * 5u + 3u;
        if ((mixed & 3u) == 0) continue;
        seen = farm_list(row->key.seq, (uint8_t)(mixed & 3u));
        seen->cause = seen->phase == NODEWORK_ENDED ? (mixed >> 5u) & 7u : 0;
    }
}

static evtest_rc op_report(const uint8_t *code) {
    uint16_t node = node_of(code[1]);
    limits[node] = amounts(code[2], (uint8_t)(code[1] / NODES), SIZE_MOST);
    farm_set_size(node, &limits[node]);
    farm_set_closed(node, code[1] >= UINT8_MAX - 2 * NODES);
    list_rows(node, code[3]);
    return farm_report(node);
}

static evtest_rc op_refuse(const uint8_t *code) {
    const nodebook_try *row = row_of(code[1]);
    if (row == NULL) return farm_refuse(1, 0, NODEWORK_CLOSED);
    return farm_refuse(row->key.seq, row->node, (uint8_t)(code[2] % REASONS + NODEWORK_NO_ROOM));
}

static evtest_rc op_change(const uint8_t *code) {
    return farm_health(node_of(code[1]), (uint8_t)(code[2] % 3u + NODEWORK_HEALTHY));
}

static evtest_rc op_heal(const uint8_t *code) {
    return farm_health(node_of(code[1]), NODEWORK_HEALTHY);
}

static evtest_rc op_start(const uint8_t *code) {
    (void)code;
    return farm_start();
}

static const fuzz_op ops[OP_KINDS] = {op_want, op_want, op_want, op_report, op_heal, op_refuse, op_change, op_start};

static void check_jobs(const nodebook_state *book) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &book->jobs[index];
        if (job->phase == NODEBOOK_JOB_FREE) continue;
        require(farm_open_tries(job->number) <= (job->work_class == NODEWORK_EXCLUSIVE ? 1u : NODEBOOK_OPEN_MOST));
    }
}

static bool holds(uint64_t demand, uint64_t used, uint64_t limit) {
    return demand == 0 || used <= limit;
}

static bool soft_holds(uint64_t demand, uint64_t used, uint64_t limit) {
    if (rule == NODEPLACE_FIRST_FIT || demand <= limit) return holds(demand, used, limit);
    return limit == 0 || used == demand;
}

static bool within(const nodework_demand *demand, const nodework_demand *used, const nodework_demand *limit) {
    return holds(demand->memory_bytes, used->memory_bytes, limit->memory_bytes) &&
           holds(demand->disk_bytes, used->disk_bytes, limit->disk_bytes) &&
           soft_holds(demand->network_bytes, used->network_bytes, limit->network_bytes) &&
           soft_holds(demand->cpu_milli, used->cpu_milli, limit->cpu_milli) &&
           soft_holds(demand->disk_operations, used->disk_operations, limit->disk_operations);
}

static void check_room(const nodebook_state *book, const nodework_placed *placed) {
    const nodebook_job *job = nodebook_find_job(book, placed->job);
    nodework_demand used = nodebook_room_used(book, placed->node);
    require(job != NULL && within(&job->demand, &used, &limits[placed->node]));
}

static bool could_go(const nodebook_state *book, const nodebook_job *job, uint16_t number) {
    const nodebook_node *node = &book->nodes[number];
    nodework_demand used = nodebook_room_used(book, number);
    if (node->health != NODEWORK_HEALTHY || node->no_new_work != 0 || node->no_room != 0) return false;
    if (limits[number].memory_bytes == 0 || limits[number].cpu_milli == 0) return false;
    used.memory_bytes += job->demand.memory_bytes;
    used.disk_bytes += job->demand.disk_bytes;
    used.network_bytes += job->demand.network_bytes;
    used.cpu_milli += job->demand.cpu_milli;
    used.disk_operations += job->demand.disk_operations;
    return nodebook_places_used(book, number) < NODEWORK_TRIES_MOST && within(&job->demand, &used, &limits[number]);
}

static void check_placed(const nodebook_state *book) {
    farm_placed placed;
    for (uint32_t which = 0; farm_placed_at(which, &placed); which++) {
        nodework_key key = {.seq = placed.seq, .cluster = FARM_CLUSTER, .epoch = NODEBOOK_EPOCH};
        const nodebook_try *row = nodebook_find_try(book, &key);
        require(placed.event.node < NODES && row != NULL && row->phase == NODEBOOK_ORDERED);
        require(book->nodes[placed.event.node].health == NODEWORK_HEALTHY);
        check_room(book, &placed.event);
    }
}

static void check_nothing_left(const nodebook_state *book) {
    if (farm_placed_count() == NODEPLACE_MOST) return;
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &book->jobs[index];
        if (!nodebook_job_waits(book, job)) continue;
        for (uint16_t node = 0; node < NODES; node++) require(!could_go(book, job, node));
    }
}

static void check_refold(void) {
    static nodeplace_arrivals before;
    before = *farm_arrivals();
    require(evtest_kit_refold(farm_kit()) == EVTEST_OK);
    require(memcmp(&before, farm_arrivals(), sizeof before) == 0);
}

static void open_fleet(void) {
    farm_use_rule(rule);
    require(farm_open());
    for (uint16_t node = 0; node < NODES; node++) {
        limits[node] = farm_demand(SIZE_FIRST);
        require(farm_join(node, &limits[node]));
    }
}

static void run(const uint8_t *data, size_t size) {
    uint32_t count = 0;
    open_fleet();
    for (size_t offset = 0; offset + OP_BYTES <= size && count < OPS_MOST; offset += OP_BYTES) {
        farm_set_time((int64_t)count * TIME_STEP_US);
        require(ops[data[offset] % OP_KINDS](data + offset) == EVTEST_OK);
        check_jobs(farm_book());
        check_placed(farm_book());
        check_nothing_left(farm_book());
        count++;
    }
    if (count % REFOLD_EVERY == 1u) check_refold();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    for (rule = NODEPLACE_FIRST_FIT; rule <= NODEPLACE_LEAST_LOADED; rule++) run(data, size);
    return 0;
}
