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

bool rootswap_retry_waits(const rootswap_retry *retry, uint64_t order, uint64_t now_ms) {
    return retry->order == order && (retry->waiting || now_ms < retry->next_ms);
}

void rootswap_retry_begin(rootswap_retry *retry, uint64_t order, uint64_t now_ms) {
    if (retry->order == order) return;
    *retry = (rootswap_retry){.order = order, .give_up_ms = now_ms + ROOTSWAP_GIVE_UP_MS};
}

bool rootswap_retry_fail(rootswap_retry *retry, uint64_t now_ms, bool *began) {
    const uint64_t pause = retry->failures == 0 ? ROOTSWAP_RETRY_FIRST_MS : ROOTSWAP_RETRY_SECOND_MS;
    if (retry->failures < ROOTSWAP_RETRIES) retry->failures++;
    *began = !retry->failing;
    if (retry->failures >= ROOTSWAP_RETRIES || (retry->give_up_ms > 0 && now_ms >= retry->give_up_ms)) {
        retry->waiting = true;
        retry->failing = false;
        retry->next_ms = 0;
        return true;
    }
    retry->failing = true;
    retry->next_ms = now_ms + pause;
    return false;
}

bool rootswap_retry_ok(rootswap_retry *retry) {
    const bool was = retry->failing;
    retry->failing = false;
    retry->next_ms = 0;
    return was;
}

rootswap_retry *rootswap_retry_of(rootswap *swap) {
    return swap->port.retry != NULL ? swap->port.retry : &swap->retry;
}

void rootswap_retry_recovered(rootswap *swap) {
    if (rootswap_retry_ok(rootswap_retry_of(swap))) rootswap_note(swap, "the error that held the exchange is over");
}

bool rootswap_is_outside(const root_memory *memory) {
    return memory->outside_failed || memory->disk_failed;
}

bool rootswap_is_disk_rc(evhost_rc result) {
    return result == EVHOST_IO || result == EVHOST_NO_SPACE;
}

static const char *heard_body(const char *text, char *kept) {
    static const char SEP[] = ": ";
    const char *body;
    rootswap_copy_text(kept, ROOT_HEARD_BYTES, text);
    body = strstr(kept, SEP);
    return body == NULL ? kept : body + sizeof SEP - 1u;
}

static const char *join_why(char *into, size_t cap, const char *sentence, evhost_rc result) {
    core_buf_t out;
    if (!core_buf_init(&out, into, cap)) return sentence;
    core_buf_put_str(&out, core_str_from_cstr(sentence));
    if (result != EVHOST_OK) core_buf_put_str(&out, core_str_from_cstr(root_host_rc_name(result)));
    return core_buf_cstr(&out);
}

static void settle_quietly(rootswap *swap, const rootswap_ended *how) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    if (!port->settled(port->context, &sight, how)) rootswap_say(swap, "the answer to the order cannot be written");
}

int32_t rootswap_disk_wait(rootswap *swap, const char *sentence, evhost_rc result) {
    static char kept[ROOT_HEARD_BYTES];
    static char full[ROOT_HEARD_BYTES];
    bool began = false;
    const bool waits = rootswap_retry_fail(rootswap_retry_of(swap), rootswap_now(swap), &began);
    const char *why = sentence != NULL ? sentence : heard_body(swap->heard.text, kept);
    const char *named = join_why(full, sizeof full, why, result);
    const rootswap_ended how = {.end = waits ? ROOTSWAP_AT_START : ROOTSWAP_REFUSED, .unblamed = !waits, .sentence = named};
    if (waits) {
        rootswap_say_waits(swap, named, EVHOST_OK);
        drvloop_hurry(&swap->running.memory->loop, false);
        settle_quietly(swap, &how);
        rootswap_forget(swap, how);
        return ROOT_GOING;
    }
    if (began && sentence != NULL) rootswap_say_why(swap, sentence, result);
    settle_quietly(swap, &how);
    return ROOT_GOING;
}

int32_t rootswap_fold_failed(rootswap *swap, evhost_rc result) {
    if (result == EVHOST_POISONED) return rootswap_poisoned(swap);
    if (!rootswap_is_disk_rc(result)) return rootswap_refuse_for(swap, "the new application cannot read the event file: ", result);
    swap->step = swap->beside.open ? ROOTSWAP_FOLDING : ROOTSWAP_BEGINNING;
    return rootswap_disk_wait(swap, "the new application cannot read the event file for now: ", result);
}

int32_t rootswap_poisoned(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    return root_poisoned(&crew);
}

evhost_rc rootswap_folds(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->other);
    evhost_rc result;
    swap->other.memory->guard = swap->running.memory->guard;
    result = evhost_beside_open(&swap->beside, &swap->running.memory->host, &swap->other.memory->hosting);
    if (result == EVHOST_OK || result == EVHOST_POISONED || rootswap_is_disk_rc(result)) return result;
    if (root_fail_on(&crew, "the new application cannot read the event file: ", core_str_from_cstr(root_host_rc_name(result))) == ROOT_GOING) {
        return EVHOST_OK;
    }
    return result;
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
    if (!ended.unblamed) *rootswap_retry_of(swap) = (rootswap_retry){.order = 0};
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
    const rootswap_ended how = {.end = ROOTSWAP_AT_START, .sentence = swap->heard.text};
    rootswap_say(swap, sentence);
    settle_quietly(swap, &how);
    give_way(swap, how);
}

int32_t rootswap_refuse_for(rootswap *swap, const char *sentence, evhost_rc result) {
    rootswap_say_why(swap, sentence, result);
    rootswap_refuse(swap, false);
    return ROOT_GOING;
}
