#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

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

static bool usable(const nodeplace_request *request, const nodebook_job *job, const nodeplace_answer *answer) {
    nodework_placed placed = {.job = job->number, .epoch = NODEBOOK_EPOCH, .node = answer->node};
    const nodeplace_node *node;
    bool fits;
    if (answer->reason != NODEPLACE_CHOSEN || answer->node >= NODEBOOK_NODES) return false;
    node = &request->nodes[answer->node];
    fits = request->least_fits ? nodeplace_least_fits(node, &job->demand) : nodeplace_fits(node, &job->demand);
    return fits && nodebook_takes_placed(request->book, &placed);
}

static bool place(const nodeplace_request *request, const nodebook_job *job, nodeplace_answer *answer) {
    nodeplace_question question = {.nodes = request->nodes, .node_count = NODEBOOK_NODES, .demand = job->demand};
    question.waited_ms = nodeplace_waited_ms(request, job->number);
    *answer = request->rule(&question);
    answer->job = job->number;
    if (!usable(request, job, answer)) return false;
    nodeplace_node_take(&request->nodes[answer->node], &job->demand);
    return true;
}

static const nodebook_job *job_after(const nodeplace_request *request, uint32_t *queued, uint64_t after) {
    return request->before == NULL ? next_job(request->book, after) : nodeplace_queue_take(request, queued);
}

uint32_t nodeplace_choose(const nodeplace_request *request, nodeplace_answer *answers) {
    uint32_t rows = free_rows(request->book);
    uint32_t most = rows < NODEPLACE_MOST ? rows : NODEPLACE_MOST;
    uint32_t queued = request->before == NULL ? 0 : nodeplace_queue_fill(request);
    const nodebook_job *job = job_after(request, &queued, 0);
    uint32_t count = 0;
    nodeplace_nodes_read(request->book, request->nodes);
    while (job != NULL && count < most) {
        if (wants_try(request->book, job) && place(request, job, &answers[count])) count++;
        job = job_after(request, &queued, job->number);
    }
    return count;
}
