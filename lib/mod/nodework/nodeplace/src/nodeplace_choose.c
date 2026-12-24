#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

enum { MICROSECONDS = 1000 };

static uint32_t free_rows(const nodebook_state *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        if (book->tries[index].phase == NODEBOOK_FREE) count++;
    }
    return count;
}

static const nodebook_job *next_job(const nodebook_state *book, uint64_t after) {
    const nodebook_job *next = NULL;
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &book->jobs[index];
        if (job->phase != NODEBOOK_JOB_OPEN || job->number <= after) continue;
        if (next == NULL || job->number < next->number) next = job;
    }
    return next;
}

static bool wants_try(const nodebook_state *book, const nodebook_job *job) {
    const nodebook_try *open = nodebook_open_try(book, job->number, NULL);
    return open == NULL || (job->work_class == NODEWORK_PURE && book->nodes[open->node].health == NODEWORK_AWAY);
}

static uint64_t waited_ms(const nodeplace_request *request, uint64_t job) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodeplace_arrival *arrival = &request->arrivals->rows[index];
        if (arrival->job != job) continue;
        if (arrival->time_us == INT64_MIN || request->now_us <= arrival->time_us) return 0;
        return ((uint64_t)request->now_us - (uint64_t)arrival->time_us) / MICROSECONDS;
    }
    return 0;
}

static bool usable(const nodeplace_request *request, const nodebook_job *job, const nodeplace_answer *answer) {
    nodework_placed placed = {.job = job->number, .epoch = NODEBOOK_EPOCH, .node = answer->node};
    if (answer->reason != NODEPLACE_CHOSEN || answer->node >= NODEBOOK_NODES) return false;
    return nodeplace_fits(&request->nodes[answer->node], &job->demand) && nodebook_takes_placed(request->book, &placed);
}

static bool place(const nodeplace_request *request, const nodebook_job *job, nodeplace_answer *answer) {
    nodeplace_question question = {.nodes = request->nodes, .node_count = NODEBOOK_NODES, .demand = job->demand};
    question.waited_ms = waited_ms(request, job->number);
    *answer = request->rule(&question);
    answer->job = job->number;
    if (!usable(request, job, answer)) return false;
    nodeplace_node_take(&request->nodes[answer->node], &job->demand);
    return true;
}

uint32_t nodeplace_choose(const nodeplace_request *request, nodeplace_answer *answers) {
    uint32_t rows = free_rows(request->book);
    uint32_t most = rows < NODEPLACE_MOST ? rows : NODEPLACE_MOST;
    const nodebook_job *job = next_job(request->book, 0);
    uint32_t count = 0;
    nodeplace_nodes_read(request->book, request->nodes);
    while (job != NULL && count < most) {
        if (wants_try(request->book, job) && place(request, job, &answers[count])) count++;
        job = next_job(request->book, job->number);
    }
    return count;
}
