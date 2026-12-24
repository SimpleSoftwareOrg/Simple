#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/netsim/netsim.h"

typedef enum { DRAW_LOST, DRAW_DOUBLED, DRAW_DELAY, DRAW_COPY_DELAY, DRAWS } netsim_draw;

typedef struct netsim_try {
    uint64_t now_ms;
    uint64_t draws[DRAWS];
} netsim_try;

static bool is_way(const netsim *net, netsim_path path) {
    return path.from < net->hosts && path.into < net->hosts && path.from != path.into;
}

static netsim_way *way_of(netsim *net, netsim_path path) {
    return &net->ways[path.from][path.into];
}

static bool is_link(const netsim_link *link) {
    return link->least_ms <= link->most_ms && link->lost_ppm <= NETSIM_MILLION &&
           link->doubled_ppm <= NETSIM_MILLION;
}

static const netsim_link *link_of(const netsim *net, const netsim_place *place) {
    return &net->ways[place->path.from][place->path.into].link;
}

static bool is_held(const netsim *net, const netsim_place *place) {
    const netsim_link *link = link_of(net, place);
    return link->stalled && !link->cut && !place->arrived;
}

static bool is_before(const netsim_place *left, const netsim_place *right) {
    return left->due_ms != right->due_ms ? left->due_ms < right->due_ms : left->number < right->number;
}

static uint32_t next_place(const netsim *net) {
    uint32_t next = NETSIM_FRAMES;
    for (uint32_t index = 0; index < NETSIM_FRAMES; index++) {
        const netsim_place *place = &net->places[index];
        if (!place->used || is_held(net, place)) {
            continue;
        }
        if (next == NETSIM_FRAMES || is_before(place, &net->places[next])) {
            next = index;
        }
    }
    return next;
}

static uint32_t free_place(const netsim *net) {
    uint32_t index = 0;
    while (index < NETSIM_FRAMES && net->places[index].used) {
        index++;
    }
    return index;
}

static bool happens(uint64_t draw, uint32_t ppm) {
    return draw % NETSIM_MILLION < ppm;
}

static uint64_t due_at(netsim_way *way, uint64_t draw, uint64_t now_ms) {
    const uint64_t span = (uint64_t)way->link.most_ms - way->link.least_ms + 1u;
    const uint64_t due_ms = now_ms + way->link.least_ms + draw % span;
    if (due_ms > way->last_due_ms) {
        way->last_due_ms = due_ms;
    }
    return way->link.ordered ? way->last_due_ms : due_ms;
}

static void put(netsim *net, const netsim_frame *frame, uint64_t due_ms) {
    const uint32_t index = free_place(net);
    if (index == NETSIM_FRAMES) {
        net->counts.no_room++;
        return;
    }
    net->places[index] = (netsim_place){due_ms, net->placed, frame->len, frame->path, true, false};
    net->placed++;
    memcpy(net->bytes[index], frame->bytes, frame->len);
}

static void settle(netsim *net, netsim_place *place) {
    const netsim_link *link = link_of(net, place);
    if (link->cut) {
        place->used = false;
        net->counts.cut++;
    } else if (!link->stalled) {
        place->arrived = true;
    }
}

static void settle_way(netsim *net, netsim_path path, uint64_t now_ms) {
    for (uint32_t index = 0; index < NETSIM_FRAMES; index++) {
        netsim_place *place = &net->places[index];
        const bool here = place->path.from == path.from && place->path.into == path.into;
        if (here && place->used && !place->arrived && place->due_ms < now_ms) {
            settle(net, place);
        }
    }
}

bool netsim_init(netsim *net, uint32_t hosts, const simrng_t *random) {
    if (hosts == 0 || hosts > NETSIM_HOSTS) {
        return false;
    }
    memset(net, 0, sizeof *net);
    net->hosts = hosts;
    for (uint32_t from = 0; from < NETSIM_HOSTS; from++) {
        for (uint32_t into = 0; into < NETSIM_HOSTS; into++) {
            simrng_split(random, from * NETSIM_HOSTS + into, &net->ways[from][into].random);
        }
    }
    return true;
}

bool netsim_link_set(netsim *net, netsim_path path, const netsim_link *link, uint64_t now_ms) {
    if (!is_way(net, path) || !is_link(link)) {
        return false;
    }
    settle_way(net, path, now_ms);
    way_of(net, path)->link = *link;
    return true;
}

static void carry(netsim *net, const netsim_frame *frame, const netsim_try *sending) {
    netsim_way *way = way_of(net, frame->path);
    if (way->link.cut) {
        net->counts.cut++;
        return;
    }
    if (happens(sending->draws[DRAW_LOST], way->link.lost_ppm)) {
        net->counts.lost++;
        return;
    }
    put(net, frame, due_at(way, sending->draws[DRAW_DELAY], sending->now_ms));
    if (happens(sending->draws[DRAW_DOUBLED], way->link.doubled_ppm)) {
        net->counts.doubled++;
        put(net, frame, due_at(way, sending->draws[DRAW_COPY_DELAY], sending->now_ms));
    }
}

netsim_rc netsim_send(netsim *net, const netsim_frame *frame, uint64_t now_ms) {
    netsim_try sending = {.now_ms = now_ms};
    if (!is_way(net, frame->path)) {
        return NETSIM_E_HOST;
    }
    if (frame->len > NETSIM_FRAME_BYTES) {
        return NETSIM_E_SIZE;
    }
    for (uint32_t index = 0; index < DRAWS; index++) {
        sending.draws[index] = simrng_u64(&way_of(net, frame->path)->random);
    }
    net->counts.sent++;
    carry(net, frame, &sending);
    return NETSIM_OK;
}

uint64_t netsim_next_ms(const netsim *net) {
    const uint32_t index = next_place(net);
    return index == NETSIM_FRAMES ? NETSIM_NEVER : net->places[index].due_ms;
}

static void hand_out(netsim *net, uint32_t index, netsim_frame *frame) {
    const netsim_place *place = &net->places[index];
    frame->path = place->path;
    frame->len = place->len;
    memcpy(frame->bytes, net->bytes[index], place->len);
    net->counts.delivered++;
}

bool netsim_take(netsim *net, uint64_t now_ms, netsim_frame *frame) {
    uint32_t index = next_place(net);
    while (index < NETSIM_FRAMES && net->places[index].due_ms <= now_ms) {
        netsim_place *place = &net->places[index];
        place->used = false;
        if (place->arrived || !link_of(net, place)->cut) {
            hand_out(net, index, frame);
            return true;
        }
        net->counts.cut++;
        index = next_place(net);
    }
    return false;
}
