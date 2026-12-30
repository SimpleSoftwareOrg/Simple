#define _DEFAULT_SOURCE
#include "lib/io/posix_net/src/look_up.h"

#include <netinet/in.h>
#include <resolv.h>
#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/units.h"

static uint64_t most_ms = UINT64_MAX;

void pnet_look_up_most(uint64_t left_ms) {
    most_ms = left_ms;
}

static bool is_ready(void) {
    return (_res.options & RES_INIT) != 0 || res_init() == 0;
}

void pnet_look_up_begins(pnet_look_up_times *before) {
    const uint64_t seconds = most_ms / CORE_MILLIS_PER_SECOND;
    *before = (pnet_look_up_times){.rounds = 0};
    if (!is_ready() || (uint64_t)_res.retrans * (uint64_t)_res.retry <= seconds) return;
    *before = (pnet_look_up_times){.options = _res.options, .seconds = _res.retrans, .rounds = _res.retry};
    if ((uint64_t)_res.retrans > seconds) _res.retrans = seconds > 1u ? (int)seconds : 1;
    _res.retry = 1;
    _res.options &= ~(unsigned long)(RES_DNSRCH | RES_DEFNAMES);
}

void pnet_look_up_ends(const pnet_look_up_times *before) {
    if (before->rounds == 0) return;
    _res.retrans = before->seconds;
    _res.retry = before->rounds;
    _res.options = before->options;
}
