#define _DEFAULT_SOURCE
#include "lib/io/posix_net/src/look_up.h"

#include <netinet/in.h>
#include <resolv.h>
#include <stddef.h>

#include "lib/base/core/units.h"

static uint64_t most_ms = UINT64_MAX;

void pnet_look_up_most(uint64_t left_ms) {
    most_ms = left_ms;
}

bool pnet_look_up_is_short(void) {
    return most_ms < PNET_SHORT_MS;
}

static bool is_ready(void) {
    return (_res.options & RES_INIT) != 0 || res_init() == 0;
}

void pnet_look_up_begins(pnet_look_up_times *before) {
    const int seconds = most_ms < PNET_SHORT_S * CORE_MILLIS_PER_SECOND ? 1 : PNET_SHORT_S;
    *before = (pnet_look_up_times){.rounds = 0};
    if (!pnet_look_up_is_short() || !is_ready()) return;
    *before = (pnet_look_up_times){.options = _res.options, .seconds = _res.retrans, .rounds = _res.retry};
    if (_res.retrans > seconds) _res.retrans = seconds;
    _res.retry = 1;
    _res.options &= ~(unsigned long)(RES_DNSRCH | RES_DEFNAMES);
}

void pnet_look_up_ends(const pnet_look_up_times *before) {
    if (before->rounds == 0) return;
    _res.retrans = before->seconds;
    _res.retry = before->rounds;
    _res.options = before->options;
}
