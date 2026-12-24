#include <string.h>

#include "lib/mod/acts/tests/acts_asker.h"
#include "lib/mod/acts/tests/acts_bench.h"

uint64_t acts_asker_ask(acts_asker *asker, const acts_asked *wish, int64_t time_us) {
    asker->asked = *wish;
    asker->last_reference++;
    asker->asked.reference = asker->last_reference;
    asker->waits = true;
    asker->heard = false;
    return acts_bench_ask_with(&asker->asked, "Text of the act.", "", time_us);
}

static void on_ended(acts_asker *asker, const unsigned char *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    if (!asker->waits || event.reference != asker->asked.reference || event.asking_part != asker->asked.asking_part) return;
    asker->waits = false;
    asker->closed++;
}

static void on_accepted(acts_asker *asker, const unsigned char *payload) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    if (!asker->waits || event.reference != asker->asked.reference || event.asking_part != asker->asked.asking_part) return;
    asker->last_seq++;
    asker->clock.accepted_seq = asker->last_seq;
    asker->accepted = event;
    asker->heard = true;
}

void acts_asker_hears(acts_asker *asker) {
    const evtest *bench = &acts_bench_kit()->bench;
    for (uint32_t index = 0; index < evtest_output_count(bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(bench, index, &head, &payload)) continue;
        if (head.kind == ACTS_BENCH_ENDED) on_ended(asker, payload);
        if (head.kind == ACTS_BENCH_ACCEPTED) on_accepted(asker, payload);
    }
}

acts_use acts_asker_answer(const acts_asker *asker) {
    return acts_may_use(&asker->asked, &asker->accepted, &asker->clock);
}

static bool act_once(acts_asker *asker) {
    acts_ended done = {.act = asker->accepted.act, .reference = asker->asked.reference, .how = ACTS_DONE,
                       .asking_part = asker->asked.asking_part};
    if (!asker->waits || !asker->heard || acts_asker_answer(asker) != ACTS_USE_NOW) return false;
    asker->waits = false;
    asker->done++;
    return acts_bench_end_with(&done, asker->clock.tick_time_us);
}

bool acts_asker_ticks(acts_asker *asker, int64_t time_us) {
    asker->last_seq++;
    asker->clock.tick_seq = asker->last_seq;
    asker->clock.tick_time_us = time_us;
    return act_once(asker);
}
