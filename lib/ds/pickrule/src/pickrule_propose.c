#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/src/pickrule_internal.h"

enum { COMPARED_LEAST = 2 };

static int64_t room_of(const pickrule_account *account) {
    int64_t forecast_ppm = account->forecast_ppm < INT64_MAX ? (int64_t)account->forecast_ppm : INT64_MAX;
    return (int64_t)account->goal_ppm - forecast_ppm;
}

static bool has_more_room(const pickrule_account *left, const pickrule_account *right) {
    if (room_of(left) != room_of(right)) return room_of(left) > room_of(right);
    return left->number < right->number;
}

static bool is_known_account(const pickrule_account *account, uint64_t person, uint32_t vendor) {
    bool of_person = person != 0 && account->owner == person && account->vendor == vendor;
    return of_person && account->number != 0 && account->forecast_known;
}

static bool may_propose(pickrule_change change) {
    return change == PICKRULE_CHANGE_UNKNOWN || change == PICKRULE_CHANGE_BY_PERSON || change == PICKRULE_CHANGE_BY_ITSELF;
}

pickrule_proposal pickrule_propose(const pickrule_rows *rows, uint64_t person, uint32_t vendor) {
    const pickrule_account *best = NULL;
    uint32_t compared = 0;
    if (!may_propose(pickrule_vendor_of(rows, vendor).change)) return (pickrule_proposal){0, PICKRULE_PROPOSES_NEVER};
    for (uint32_t index = 0; index < rows->account_count; index++) {
        const pickrule_account *account = &rows->accounts[index];
        if (!is_known_account(account, person, vendor)) continue;
        compared++;
        if (best == NULL || has_more_room(account, best)) best = account;
    }
    if (compared < COMPARED_LEAST) return (pickrule_proposal){0, PICKRULE_PROPOSES_NOTHING};
    return (pickrule_proposal){best->number, PICKRULE_PROPOSES_MOST_ROOM};
}
