#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

uint64_t rootswap_now(const rootswap *swap) {
    const ports_clock_t *clock = &swap->running.world->mono;
    return clock->ops->now_ms(clock->ctx);
}

rootswap_sight rootswap_seen(const rootswap *swap) {
    const root_memory *memory = swap->running.memory;
    return (rootswap_sight){.now_ms = rootswap_now(swap), .skipped = memory->report.skipped, .data = &memory->data};
}

static bool listens_elsewhere(const root_memory *memory) {
    return memory->media.listening || memory->hooks.listening || memory->keys.listening || memory->pages.listening;
}

static void take_places(root_memory *into, const root_memory *from) {
    into->data = from->data;
    into->blob_files = from->blob_files;
    into->locked = from->locked;
    memcpy(into->lock_key, from->lock_key, sizeof into->lock_key);
}

bool rootswap_is_outside(const root_memory *memory) {
    return memory->outside_failed || memory->disk_failed;
}

bool rootswap_is_disk_rc(evhost_rc result) {
    return result == EVHOST_IO || result == EVHOST_NO_SPACE;
}

int32_t rootswap_disk_wait(rootswap *swap, evhost_rc result) {
    rootswap_say_why(swap, "the new application cannot read the event file for now: ", result);
    swap->retry_ms = rootswap_now(swap) + ROOTSWAP_AGAIN_MS;
    return ROOT_GOING;
}

int32_t rootswap_poisoned(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    return root_poisoned(&crew);
}

bool rootswap_folds(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->other);
    evhost_rc result;
    swap->other.memory->guard = swap->running.memory->guard;
    result = evhost_beside_open(&swap->beside, &swap->running.memory->host, &swap->other.memory->hosting);
    if (result == EVHOST_OK) return true;
    if (result == EVHOST_POISONED || rootswap_is_disk_rc(result)) return false;
    return root_fail_on(&crew, "the new application cannot read the event file: ", core_str_from_cstr(root_host_rc_name(result))) == ROOT_GOING;
}

bool rootswap_seat(rootswap *swap, const root_config *config) {
    root_job *next = &swap->other;
    root_crew crew;
    next->config = config;
    if (root_begin(next, &swap->words) != ROOT_GOING) return false;
    crew = root_crew_of(next);
    take_places(next->memory, swap->running.memory);
    if (root_wire(next) != ROOT_GOING || root_outlets_bound(next) != ROOT_GOING) return false;
    root_hosting_prepare(&crew, config->host);
    return true;
}

bool rootswap_takes(rootswap *swap, const root_config *config) {
    swap->other.config = config;
    if (!listens_elsewhere(swap->running.memory)) return true;
    rootswap_say(swap, "an application with more than one listener cannot be exchanged yet");
    return false;
}

void rootswap_drop_other(rootswap *swap) {
    if (swap->other.config != NULL) {
        const root_crew crew = root_crew_of(&swap->other);
        root_forget(&crew);
    }
    memset(swap->other.memory, 0, sizeof *swap->other.memory);
    swap->other.config = NULL;
}

void rootswap_forget(rootswap *swap, rootswap_ended ended) {
    const rootswap_port *port = &swap->port;
    rootswap_drop_other(swap);
    evhost_beside_close(&swap->beside);
    memset(&swap->beside, 0, sizeof swap->beside);
    memset(&swap->parked, 0, sizeof swap->parked);
    swap->retry_ms = 0;
    swap->step = ROOTSWAP_LOOKING;
    port->ended(port->context, &ended);
    memset(&swap->heard, 0, sizeof swap->heard);
}

void rootswap_shut(rootswap *swap, bool shut) {
    root_memory *memory = swap->running.memory;
    drvloop_shut(&memory->loop, shut);
    evhost_hurry(&memory->host, shut);
    if (!shut) evhost_unseal(&memory->host);
}

static void give_way(rootswap *swap, rootswap_ended how) {
    drvloop_hurry(&swap->running.memory->loop, false);
    rootswap_shut(swap, false);
    rootswap_forget(swap, how);
}

void rootswap_refuse(rootswap *swap, bool wanted) {
    give_way(swap, (rootswap_ended){.end = ROOTSWAP_REFUSED, .wanted = wanted, .sentence = swap->heard.text});
}

void rootswap_leave_to_a_start(rootswap *swap, const char *sentence) {
    rootswap_say(swap, sentence);
    give_way(swap, (rootswap_ended){.end = ROOTSWAP_AT_START, .sentence = swap->heard.text});
}

int32_t rootswap_refuse_for(rootswap *swap, const char *sentence, evhost_rc result) {
    rootswap_say_why(swap, sentence, result);
    rootswap_refuse(swap, false);
    return ROOT_GOING;
}
