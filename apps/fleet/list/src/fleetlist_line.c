#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/fleet/list/fleetlist.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/fleet/work/catalog/work_catalog.h"

enum { KEY_TEXT_BYTES = 48, DIGEST_TEXT_BYTES = 2 * NODEWORK_DIGEST_BYTES + 1 };

typedef void (*line_print_fn)(uint64_t number, const unsigned char *payload, char *line);

typedef struct line_row {
    uint16_t kind;
    line_print_fn print;
} line_row;

static void put_key(const nodework_key *key, char *text) {
    (void)snprintf(text, KEY_TEXT_BYTES, "%" PRIu32 "-%" PRIu32 "-%" PRIu64, key->cluster, key->epoch, key->seq);
}

static void put_digest(const uint8_t *digest, char *text) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < NODEWORK_DIGEST_BYTES; index++) {
        text[2 * index] = digits[digest[index] / 16];
        text[2 * index + 1] = digits[digest[index] % 16];
    }
    text[DIGEST_TEXT_BYTES - 1] = '\0';
}

static void print_job_wanted(uint64_t number, const unsigned char *payload, char *line) {
    static const char *const classes[] = {[NODEWORK_PURE] = "pure", [NODEWORK_EXCLUSIVE] = "exclusive"};
    nodework_job_wanted event;
    char digest[DIGEST_TEXT_BYTES];
    memcpy(&event, payload, sizeof event);
    put_digest(event.spec_digest, digest);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " job_wanted %s %s\n", number, classes[event.work_class], digest);
}

static void print_node_changed(uint64_t number, const unsigned char *payload, char *line) {
    static const char *const states[] = {[NODEWORK_HEALTHY] = "healthy", [NODEWORK_SUSPECT] = "suspect", [NODEWORK_AWAY] = "away"};
    nodework_node_changed event;
    memcpy(&event, payload, sizeof event);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " node %d %s\n", number, event.node, states[event.health]);
}

static void print_placed(uint64_t number, const unsigned char *payload, char *line) {
    nodework_placed event;
    memcpy(&event, payload, sizeof event);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " placed %" PRIu64 " node=%d\n", number, event.job, event.node);
}

static void print_ended(uint64_t number, const unsigned char *payload, char *line) {
    static const char *const causes[] = {
        [NODEWORK_CAUSE_EXIT] = "exit",     [NODEWORK_CAUSE_WALL] = "wall", [NODEWORK_CAUSE_STOPPED] = "stopped",
        [NODEWORK_CAUSE_MEMORY] = "memory", [NODEWORK_CAUSE_DISK] = "disk", [NODEWORK_CAUSE_REBOOT] = "reboot",
        [NODEWORK_CAUSE_LOST] = "lost",
    };
    nodework_ended event;
    char key[KEY_TEXT_BYTES];
    char digest[DIGEST_TEXT_BYTES];
    memcpy(&event, payload, sizeof event);
    put_key(&event.key, key);
    put_digest(event.result_digest, digest);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " ended %s %" PRIu64 " %s %" PRId32 " %s %s\n", number, key, event.job,
                   causes[event.cause], event.code, event.is_result != 0 ? "counts" : "extra", digest);
}

static void print_not_started(uint64_t number, const unsigned char *payload, char *line) {
    nodework_not_started event;
    char key[KEY_TEXT_BYTES];
    memcpy(&event, payload, sizeof event);
    put_key(&event.key, key);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " not_started %s %" PRIu64 "\n", number, key, event.job);
}

static void print_job_dropped(uint64_t number, const unsigned char *payload, char *line) {
    nodework_job_dropped event;
    memcpy(&event, payload, sizeof event);
    (void)snprintf(line, FLEETLIST_LINE_BYTES, "%" PRIu64 " job_dropped %" PRIu64 "\n", number, event.job);
}

static const line_row line_rows[] = {
    {WORK_JOB_WANTED, print_job_wanted}, {WORK_NODE_CHANGED, print_node_changed}, {WORK_PLACED, print_placed},
    {WORK_ENDED, print_ended},           {WORK_NOT_STARTED, print_not_started},   {WORK_JOB_DROPPED, print_job_dropped},
};

static bool is_sound(const ev_catalog *catalog, const ev_head *head, const unsigned char *payload) {
    const ev_entry *entry = evcat_entry(catalog, head->kind);
    return entry != NULL && evcat_layout(entry, payload, head->len) == EVCAT_VALID &&
           evcat_values(entry, payload, head->len) == EVCAT_VALID;
}

bool fleetlist_line(const ev_head *head, const unsigned char *payload, char line[FLEETLIST_LINE_BYTES]) {
    line[0] = '\0';
    if (is_sound(&ev_rt_catalog, head, payload)) return true;
    if (!is_sound(&fleet_work_catalog, head, payload)) return false;
    for (size_t index = 0; index < sizeof line_rows / sizeof line_rows[0]; index++) {
        if (line_rows[index].kind == head->kind) line_rows[index].print(head->seq, payload, line);
    }
    return true;
}
