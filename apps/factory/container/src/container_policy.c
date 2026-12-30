#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"

enum { POLICY_SHORTEST_PATH = 2 };

typedef struct policy_text {
    const char *bytes;
    size_t len;
} policy_text;

typedef struct policy_scan {
    const char *bytes;
    size_t len;
    size_t offset;
} policy_scan;

typedef struct policy_seen {
    uint8_t rules[CONTAINER_RULES];
    uint8_t places[CONTAINER_PLACES];
    uint64_t run_id;
    bool harvest;
    policy_text memory;
    policy_text swap;
    policy_text way_out;
    policy_text hosts;
    policy_text key;
    uint8_t place;
} policy_seen;

static const char guard_user[] = "--user=1000:1000";
static const char guard_caps[] = "--cap-drop=ALL";
static const char guard_privileges[] = "--security-opt=no-new-privileges";
static const char guard_read_only[] = "--read-only";
static const char guard_tmpfs[] = "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824";
static const char guard_network[] = "--network=bridge";
const char container_offline[] = "--network=none";
const char container_no_core[] = "--ulimit=core=0";
const char container_login_disk[] = "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777";
static const char guard_home[] = "--env=HOME=/tmp/home";
static const char flag_volume[] = "--volume=";
static const char word_run[] = "run";
static const char mark_digits[] = "0123456789";
static const char flag_memory[] = "--memory=";
static const char flag_swap[] = "--memory-swap=";
static const char mark_read_only[] = ":ro";
static const char mark_digest[] = "@sha256:";
static const char mark_socket[] = ".sock";
static const char mark_dot[] = ".";
static const char mark_dots[] = "..";
static const char mark_way_out[] = "/run/factory/out";
static const char mark_hosts[] = "/etc/hosts";
static const char mark_hosts_file[] = "/hosts";
static const char mark_key[] = "/run/factory/model.key";
static const char mark_key_file[] = "/model.key";
static const char *const mark_boxes[CONTAINER_LAST_PLACE] = {"/1/box", "/2/box", "/3/box", "/4/box"};

const char *const container_guards[CONTAINER_GUARDS] = {guard_user,      guard_caps,  guard_privileges, guard_read_only,
                                                        guard_tmpfs,     guard_network, guard_home};

const container_rule container_rules[CONTAINER_RULES] = {
    {"--rm", CONTAINER_EXACT, CONTAINER_HARVEST},
    {"--init", CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_user, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_caps, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_privileges, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_read_only, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_tmpfs, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {guard_network, CONTAINER_EXACT, CONTAINER_ONLINE},
    {guard_home, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {"--name=", CONTAINER_PREFIX, CONTAINER_REQUIRED},
    {flag_memory, CONTAINER_PREFIX, CONTAINER_REQUIRED},
    {flag_swap, CONTAINER_PREFIX, CONTAINER_REQUIRED},
    {container_no_core, CONTAINER_EXACT, CONTAINER_REQUIRED},
    {"--cpus=", CONTAINER_PREFIX, CONTAINER_REQUIRED},
    {"--pids-limit=", CONTAINER_PREFIX, CONTAINER_REQUIRED},
    {container_offline, CONTAINER_EXACT, CONTAINER_OFFLINE},
    {"--env-file=", CONTAINER_PREFIX, CONTAINER_ALLOWED},
    {flag_volume, CONTAINER_PREFIX, CONTAINER_ALLOWED},
    {container_login_disk, CONTAINER_EXACT, CONTAINER_WITH_LOGIN},
    {"--privileged", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--pid=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--network=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--net=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--device", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--cap-add", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--cap-drop=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--security-opt=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--mount", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--volumes-from", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--ipc=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--userns=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--uts=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--cgroupns=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--group-add", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--user=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--env=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--tmpfs=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--ulimit", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"--runtime=", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"-v", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"-u", CONTAINER_PREFIX, CONTAINER_NEVER},
    {"-e", CONTAINER_PREFIX, CONTAINER_NEVER},
};

const container_place container_places[CONTAINER_PLACES] = {
    {"/work/repo", false, true, CONTAINER_SHARED},
    {"/cache", false, true, CONTAINER_SHARED},
    {"/work/repo/gate/toolchains/prefetched", true, false, CONTAINER_SHARED},
    {"/run/factory/model.key", true, false, CONTAINER_KEY},
    {"/work/brief", true, true, CONTAINER_SHARED},
    {"/run/factory/agy-login", true, false, CONTAINER_LOGIN},
    {"/run/factory/out", true, false, CONTAINER_WAY},
    {"/etc/hosts", true, false, CONTAINER_WAY},
};

const char *const container_denied[CONTAINER_DENIED] = {"/home", "/root", "/run", "/var/run", "/var/lib/docker",
                                                        "/var/lib/containerd", "/proc", "/sys", "/dev", "/etc", "/boot",
                                                        "/usr"};

static bool same(policy_text word, const char *text) {
    return word.len == strlen(text) && memcmp(word.bytes, text, word.len) == 0;
}

static bool starts(policy_text word, const char *text) {
    size_t len = strlen(text);
    return word.len >= len && memcmp(word.bytes, text, len) == 0;
}

static bool ends(policy_text word, const char *text) {
    size_t len = strlen(text);
    return word.len >= len && memcmp(word.bytes + word.len - len, text, len) == 0;
}

static bool well_formed(const char *bytes, size_t len) {
    if (bytes == NULL || len == 0u || bytes[0] == '\0' || bytes[len - 1u] != '\0') return false;
    for (size_t index = 1; index < len; index++) {
        if (bytes[index] == '\0' && bytes[index - 1u] == '\0') return false;
    }
    return true;
}

static bool next_word(policy_scan *scan, policy_text *word) {
    if (scan->offset >= scan->len) return false;
    word->bytes = scan->bytes + scan->offset;
    word->len = strlen(word->bytes);
    scan->offset += word->len + 1u;
    return true;
}

static uint32_t rule_of(policy_text word) {
    for (uint32_t index = 0; index < CONTAINER_RULES; index++) {
        const container_rule *rule = &container_rules[index];
        bool hit = rule->match == CONTAINER_EXACT ? same(word, rule->text) : starts(word, rule->text);
        if (hit) return index;
    }
    return CONTAINER_RULES;
}

static bool under(policy_text source, const char *root) {
    size_t len = strlen(root);
    return starts(source, root) && (source.len == len || source.bytes[len] == '/');
}

static bool segments_plain(policy_text source) {
    size_t start = 1;
    if (source.len < POLICY_SHORTEST_PATH || source.bytes[0] != '/') return false;
    for (size_t index = 1; index <= source.len; index++) {
        policy_text part;
        if (index < source.len && source.bytes[index] != '/') continue;
        part = (policy_text){source.bytes + start, index - start};
        if (part.len == 0u || same(part, mark_dot) || same(part, mark_dots) || ends(part, mark_socket)) return false;
        start = index + 1u;
    }
    return true;
}

static bool source_allowed(policy_text source) {
    if (!segments_plain(source)) return false;
    for (uint32_t index = 0; index < CONTAINER_DENIED; index++) {
        if (under(source, container_denied[index])) return false;
    }
    return true;
}

static bool last_is_run(policy_text source, uint64_t run_id) {
    char digits[CONTAINER_DIGITS_MAX];
    size_t count = container_decimal(run_id, digits);
    if (source.len <= count || source.bytes[source.len - count - 1u] != '/') return false;
    return memcmp(source.bytes + source.len - count, digits, count) == 0;
}

static bool place_fits(policy_text rest, const container_place *place) {
    size_t len = strlen(place->target);
    size_t tail = place->read_only ? strlen(mark_read_only) : 0u;
    if (rest.len != len + tail || memcmp(rest.bytes, place->target, len) != 0) return false;
    return tail == 0u || memcmp(rest.bytes + len, mark_read_only, tail) == 0;
}

static uint32_t place_of(policy_text rest) {
    for (uint32_t index = 0; index < CONTAINER_PLACES; index++) {
        if (place_fits(rest, &container_places[index])) return index;
    }
    return CONTAINER_PLACES;
}

static uint32_t used_for(const policy_seen *seen, uint8_t use) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CONTAINER_PLACES; index++) {
        if (container_places[index].use == use) count += seen->places[index];
    }
    return count;
}

static uint32_t secrets_of(const policy_seen *seen) {
    return used_for(seen, CONTAINER_KEY) + used_for(seen, CONTAINER_LOGIN);
}

static bool private_run(const policy_seen *seen) {
    return secrets_of(seen) + used_for(seen, CONTAINER_WAY) > 0u;
}

static bool use_allowed(const policy_seen *seen, uint32_t place) {
    uint8_t use = container_places[place].use;
    if (use == CONTAINER_SHARED) return true;
    return !seen->harvest && (use == CONTAINER_WAY || secrets_of(seen) == 0u);
}

static void count_mount(policy_seen *seen, size_t place, policy_text source) {
    const char *target = container_places[place].target;
    seen->places[place]++;
    if (strcmp(target, mark_way_out) == 0) seen->way_out = source;
    if (strcmp(target, mark_hosts) == 0) seen->hosts = source;
    if (strcmp(target, mark_key) == 0) seen->key = source;
}

static container_verdict mount_of(policy_seen *seen, policy_text word) {
    policy_text body = {word.bytes + strlen(flag_volume), word.len - strlen(flag_volume)};
    const char *colon = memchr(body.bytes, ':', body.len);
    size_t head = colon == NULL ? body.len : (size_t)(colon - body.bytes);
    policy_text source = {body.bytes, head};
    policy_text rest = {body.bytes + head, 0u};
    uint32_t place;
    if (colon == NULL) return CONTAINER_POLICY_MOUNT;
    rest = (policy_text){colon + 1, body.len - head - 1u};
    place = place_of(rest);
    if (place == CONTAINER_PLACES) return CONTAINER_POLICY_MOUNT;
    if (seen->places[place] > 0u) return CONTAINER_POLICY_TWICE;
    if (!source_allowed(source) || !use_allowed(seen, place)) return CONTAINER_POLICY_MOUNT;
    if (container_places[place].per_run && !last_is_run(source, seen->run_id)) return CONTAINER_POLICY_MOUNT;
    count_mount(seen, place, source);
    return CONTAINER_POLICY_OK;
}

static void note_limit(policy_seen *seen, const char *flag, policy_text word) {
    size_t len = strlen(flag);
    policy_text value = {word.bytes + len, word.len - len};
    if (flag == flag_memory) seen->memory = value;
    if (flag == flag_swap) seen->swap = value;
}

static bool whole_above_zero(policy_text value) {
    if (value.len == 0u || value.bytes[0] == '0') return false;
    for (size_t index = 0; index < value.len; index++) {
        if (memchr(mark_digits, value.bytes[index], sizeof mark_digits - 1u) == NULL) return false;
    }
    return true;
}

static bool without_swap(const policy_seen *seen) {
    if (!whole_above_zero(seen->memory) || seen->swap.len != seen->memory.len) return false;
    return memcmp(seen->swap.bytes, seen->memory.bytes, seen->memory.len) == 0;
}

static container_verdict option_of(policy_seen *seen, policy_text word) {
    uint32_t rule = rule_of(word);
    if (rule == CONTAINER_RULES) return CONTAINER_POLICY_UNKNOWN;
    if (container_rules[rule].need == CONTAINER_NEVER) return CONTAINER_POLICY_FORBIDDEN;
    if (container_rules[rule].need == CONTAINER_HARVEST && !seen->harvest) return CONTAINER_POLICY_FORBIDDEN;
    if (container_rules[rule].text == flag_volume) return mount_of(seen, word);
    if (seen->rules[rule] > 0u) return CONTAINER_POLICY_TWICE;
    seen->rules[rule]++;
    note_limit(seen, container_rules[rule].text, word);
    return CONTAINER_POLICY_OK;
}

static container_verdict options(policy_scan *scan, policy_seen *seen, policy_text *word) {
    while (next_word(scan, word)) {
        container_verdict verdict;
        if (word->bytes[0] != '-') return CONTAINER_POLICY_OK;
        verdict = option_of(seen, *word);
        if (verdict != CONTAINER_POLICY_OK) return verdict;
    }
    return CONTAINER_POLICY_NO_IMAGE;
}

static bool image_word(policy_text word) {
    size_t len = strlen(mark_digest);
    for (size_t index = 1; index + len <= word.len; index++) {
        if (memcmp(word.bytes + index, mark_digest, len) == 0) return true;
    }
    return false;
}

static bool sealed(const policy_seen *seen) {
    return seen->harvest || private_run(seen);
}

static bool needed(const policy_seen *seen, uint32_t rule) {
    uint8_t need = container_rules[rule].need;
    if (need == CONTAINER_HARVEST) return seen->harvest;
    if (need == CONTAINER_ONLINE) return !sealed(seen);
    if (need == CONTAINER_OFFLINE) return sealed(seen);
    if (need == CONTAINER_WITH_LOGIN) return private_run(seen);
    return need == CONTAINER_REQUIRED;
}

static bool out_of_place(const policy_seen *seen) {
    for (uint32_t index = 0; index < CONTAINER_RULES; index++) {
        uint8_t need = container_rules[index].need;
        bool of_a_kind = need == CONTAINER_ONLINE || need == CONTAINER_OFFLINE || need == CONTAINER_WITH_LOGIN;
        if (of_a_kind && seen->rules[index] > 0u && !needed(seen, index)) return true;
    }
    return false;
}

static bool half_a_login(const policy_seen *seen) {
    uint32_t all = 0;
    for (uint32_t index = 0; index < CONTAINER_PLACES; index++) all += container_places[index].use == CONTAINER_WAY ? 1u : 0u;
    return private_run(seen) && (used_for(seen, CONTAINER_WAY) < all || secrets_of(seen) == 0u);
}

static container_verdict missing(const policy_seen *seen) {
    if (out_of_place(seen)) return CONTAINER_POLICY_FORBIDDEN;
    if (half_a_login(seen)) return CONTAINER_POLICY_MISSING;
    for (uint32_t index = 0; index < CONTAINER_RULES; index++) {
        if (needed(seen, index) && seen->rules[index] == 0u) return CONTAINER_POLICY_MISSING;
    }
    return CONTAINER_POLICY_OK;
}

static bool inside(policy_text file, policy_text folder, const char *name) {
    if (file.len != folder.len + strlen(name)) return false;
    return memcmp(file.bytes, folder.bytes, folder.len) == 0 && ends(file, name);
}

static bool in_its_place(const policy_seen *seen) {
    if (!private_run(seen)) return true;
    if (used_for(seen, CONTAINER_KEY) > 0u && !inside(seen->key, seen->way_out, mark_key_file)) return false;
    return ends(seen->way_out, mark_boxes[seen->place - CONTAINER_FIRST_PLACE]) && inside(seen->hosts, seen->way_out, mark_hosts_file);
}

static container_verdict closing(const policy_seen *seen) {
    if (!without_swap(seen)) return CONTAINER_POLICY_SWAP;
    return in_its_place(seen) ? CONTAINER_POLICY_OK : CONTAINER_POLICY_PLACE;
}

static container_verdict judged(policy_scan scan, policy_seen seen) {
    policy_text word = {NULL, 0u};
    container_verdict verdict;
    if (!well_formed(scan.bytes, scan.len)) return CONTAINER_POLICY_MALFORMED;
    if (!next_word(&scan, &word) || word.bytes[0] != '/') return CONTAINER_POLICY_NOT_RUN;
    if (!next_word(&scan, &word) || !same(word, word_run)) return CONTAINER_POLICY_NOT_RUN;
    verdict = options(&scan, &seen, &word);
    if (verdict != CONTAINER_POLICY_OK) return verdict;
    if (!image_word(word)) return CONTAINER_POLICY_NO_IMAGE;
    verdict = missing(&seen);
    if (verdict != CONTAINER_POLICY_OK) return verdict;
    return closing(&seen);
}

static uint8_t use_of(const char *target) {
    for (uint32_t index = 0; target != NULL && index < CONTAINER_PLACES; index++) {
        if (strcmp(container_places[index].target, target) == 0) return container_places[index].use;
    }
    return CONTAINER_SHARED;
}

bool container_place_private(const char *target) {
    return use_of(target) != CONTAINER_SHARED;
}

bool container_source_allowed(const char *source) {
    return source != NULL && source_allowed((policy_text){source, strlen(source)});
}

container_verdict container_policy_check(const char *bytes, size_t len, uint64_t run_id, uint8_t place) {
    if (place < CONTAINER_FIRST_PLACE || place > CONTAINER_LAST_PLACE) return CONTAINER_POLICY_PLACE;
    return judged((policy_scan){bytes, len, 0u}, (policy_seen){.run_id = run_id, .place = place});
}

container_verdict container_policy_check_harvest(const char *bytes, size_t len, uint64_t run_id) {
    return judged((policy_scan){bytes, len, 0u}, (policy_seen){.run_id = run_id, .harvest = true, .place = CONTAINER_FIRST_PLACE});
}
