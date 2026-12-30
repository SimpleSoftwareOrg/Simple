#include "systems/venue/staff/contracts/src/contracts_glue.h"

bool contracts_peek(contracts_peek_run *run) {
    shifts_person_shift seen[CONTRACTS_PEEK];
    shifts_query query = {.person = run->pick->person, .from_utc = run->low, .to_utc = run->pick->to_utc,
                          .after = run->paged ? &run->last : NULL};
    return contracts_peek_choose(run, seen, shifts_of_person(run->pick->world->reader, &query, seen, CONTRACTS_PEEK));
}
