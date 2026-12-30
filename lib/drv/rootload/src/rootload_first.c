#include <stddef.h>
#include <string.h>

#include "lib/drv/rootload/src/rootload_internal.h"

static const char *const refused_words[ROOTPLAN_SOURCES] = {
    [ROOTPLAN_SERVED] = "the application that served last is refused: ",
    [ROOTPLAN_RUNNING] = "the application that ran before is refused: ",
    [ROOTPLAN_ORDERED] = "the ordered one is refused: ",
};

static bool seat_all(rootload_next *next, uint8_t which) {
    rootapp_state state = rootload_seat(next, which);
    while (state == ROOTAPP_GOING) state = rootload_seat_turn(next, which);
    return state == ROOTAPP_READY;
}

static bool is_loaded(const rootload_next *next, uint8_t which) {
    return next->files[which].exported != NULL;
}

static const char *load_one(rootload_next *next, uint8_t which, rootplan_source source) {
    rootload *file = &next->files[which];
    rootload_place place = next->place;
    if (is_loaded(next, which)) return "an application file before is still in use";
    place.after = 0;
    if (source == ROOTPLAN_SERVED) place.digest = next->plan.answer.served;
    if (source == ROOTPLAN_RUNNING) place.digest = next->plan.answer.running;
    next->may_pass = !rootload_ordered(file, &place) && file->may_pass;
    if (!is_loaded(next, which)) return file->sentence;
    return seat_all(next, which) ? NULL : next->seats[which].sentence;
}

static void take_the_other_room(rootload_next *next) {
    if (next->left != ROOTLOAD_ALONE && !rootload_leave_now(next)) return;
    next->left = ROOTLOAD_LEAVING;
    next->running = rootload_other(next);
}

static rootplan_order order_in(const rootload *file) {
    return (rootplan_order){.number = file->order.number, .digest = file->order.name};
}

static const rootplan_order *order_seen(rootload_next *next, rootplan_order *order) {
    rootload_place place = next->place;
    place.after = 0;
    if (!rootload_peek(&next->seen, &place)) return NULL;
    *order = order_in(&next->seen);
    return order;
}

static void tell(const rootload_next *next, rootplan_source source, const char *sentence) {
    rootload_tell_refusal(next->host->program, core_str_from_cstr(refused_words[source]), sentence);
}

static bool is_waited_for(const rootload_next *next, rootplan_source source) {
    return next->may_pass && !next->files[next->running].is_gone && source != ROOTPLAN_ORDERED;
}

static const char *take_first(rootload_next *next, rootplan_source source) {
    const uint8_t which = next->running;
    const char *sentence = load_one(next, which, source);
    const rootplan_order order = order_in(&next->files[which]);
    if (sentence == NULL) {
        rootplan_takes(&next->plan, source, &order);
        return NULL;
    }
    if (is_loaded(next, which)) take_the_other_room(next);
    rootplan_fails(&next->plan, source);
    return sentence;
}

const char *rootload_first(rootload_next *next) {
    rootplan_order seen;
    const rootplan_order *order = order_seen(next, &seen);
    rootplan_source source = rootplan_first(&next->plan, order);
    const char *sentence = next->seen.sentence;
    next->may_pass = order == NULL && next->seen.may_pass;
    while (source != ROOTPLAN_NOBODY) {
        const rootplan_source tried = source;
        sentence = take_first(next, source);
        if (sentence == NULL || is_waited_for(next, source)) return sentence;
        source = rootplan_first(&next->plan, order);
        if (source != ROOTPLAN_NOBODY) tell(next, tried, sentence);
    }
    return sentence;
}

static const char *take_instead(rootload_next *next, rootplan_source source, const rootplan_order *order) {
    const uint8_t which = rootload_other(next);
    const char *sentence = "an application file before is still in use";
    if (rootload_leave_now(next)) sentence = load_one(next, which, source);
    if (is_loaded(next, which)) next->left = ROOTLOAD_LEAVING;
    if (sentence != NULL) {
        rootplan_fails(&next->plan, source);
        tell(next, source, sentence);
        return sentence;
    }
    next->running = which;
    rootplan_takes_instead(&next->plan, source, order);
    return NULL;
}

bool rootload_instead(rootload_next *next) {
    rootplan_order seen;
    const rootplan_order *order = order_seen(next, &seen);
    rootplan_source source = rootplan_instead(&next->plan, order);
    while (source != ROOTPLAN_NOBODY && take_instead(next, source, order) != NULL) source = rootplan_instead(&next->plan, order);
    return source != ROOTPLAN_NOBODY;
}
