#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/access/work/access_ask/src/access_ask_glue.h"

static uint8_t asker_class_of(const access_ask_run *run) {
    return run->asker.kind == ACTS_ASKER_PERSON ? ACTS_ASKER_PERSON : ACTS_ASKER_AGENT;
}

static const keyring_opener *find_opener(const keyring_openers *openers, uint32_t opener) {
    uint32_t limit = openers->count < KEYRING_OPENERS_MOST ? openers->count : KEYRING_OPENERS_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        if (openers->rows[index].opener == opener) return &openers->rows[index];
    }
    return NULL;
}

static bool has_machine(const keyring_openers *openers, uint32_t machine) {
    uint32_t limit = openers->count < KEYRING_OPENERS_MOST ? openers->count : KEYRING_OPENERS_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        if (openers->rows[index].kind == KEYRING_MACHINE && openers->rows[index].machine == machine) return true;
    }
    return false;
}

static void emit_opener_asked(const access_ask_run *run, const keyring_opener_asked *asked, core_str_t name) {
    core_str_t public_part = run->wish.public_part;
    uint32_t tail_bytes = core_at_most_u32(public_part.len, KEYRING_PUBLIC_MOST) + core_at_most_u32(name.len, ACCESS_ASK_TEXT_BYTES);
    unsigned char *tail = NULL;
    access_ask_answer(run, ACCESS_WAITS, ACCESS_NOT_REFUSED, run->wish.number);
    tail = access_ask_emit_keyring_opener_asked(run->out, asked, tail_bytes);
    if (tail == NULL) return;
    memcpy(tail, public_part.ptr, public_part.len);
    memcpy(tail + public_part.len, name.ptr, name.len);
    ev_commit(run->out);
}

static acts_asked room_probe(const access_ask_run *run, uint16_t kind) {
    acts_asked probe = {
        .until_us = INT64_MAX,
        .reference = run->head->seq,
        .asker = run->asker.person,
        .kind = kind,
        .asker_class = asker_class_of(run),
        .asking_part = ACTS_PART_KEYS,
    };
    return probe;
}

static void send_opener(const access_ask_run *run, uint8_t kind, core_str_t name) {
    keyring_opener_asked asked = {
        .person = run->asker.person,
        .machine = kind == KEYRING_MACHINE ? core_at_most_u16(run->wish.first, UINT16_MAX) : 0u,
        .replaces = kind == KEYRING_PAPER ? core_at_most_u16(run->wish.first, KEYRING_OPENERS_MOST) : 0u,
        .public_bytes = core_at_most_u16(run->wish.public_part.len, KEYRING_PUBLIC_MOST),
        .name_bytes = core_at_most_u16(name.len, ACCESS_ASK_TEXT_BYTES),
        .kind = kind,
        .asker_class = asker_class_of(run),
        .name_held = KEYRING_PLAIN,
    };
    emit_opener_asked(run, &asked, name);
}

static core_str_t build_machine_name(const access_ask_run *run) {
    core_buf_truncate(run->reader->text, 0);
    core_buf_put_str(run->reader->text, core_str_from_cstr("machine "));
    core_buf_put_u64(run->reader->text, run->wish.first);
    return core_buf_str(run->reader->text);
}

uint8_t access_ask_do_opener_machine_in(const access_ask_run *run) {
    acts_asked probe = room_probe(run, ACTS_MACHINE_IN);
    uint8_t refusal = 0;
    if (run->facts.openers->count >= KEYRING_OPENERS_MOST) return ACCESS_OPENERS_FULL;
    if (has_machine(run->facts.openers, run->wish.first)) return ACCESS_MACHINE_ALREADY;
    if (run->facts.asked->count >= KEYRING_WAITING_MOST) return ACCESS_TOO_MANY;
    refusal = access_ask_room(run, &probe);
    if (refusal != ACCESS_NOT_REFUSED) return refusal;
    send_opener(run, KEYRING_MACHINE, build_machine_name(run));
    return ACCESS_NOT_REFUSED;
}

enum { OUT_WHY_AT = sizeof(uint16_t), OUT_ADDED_AT = 8, OUT_BYTES = OUT_ADDED_AT + sizeof(uint64_t) };

static bool opener_out_digest(const keyring_opener *opener, uint8_t why, uint8_t digest[ACTS_DIGEST_BYTES]) {
    unsigned char raw[OUT_BYTES];
    memset(raw, 0, sizeof raw);
    core_store_le16(raw, opener->opener);
    raw[OUT_WHY_AT] = why;
    core_store_le64(raw + OUT_ADDED_AT, (uint64_t)opener->added_us);
    return sha256_of(raw, sizeof raw, digest);
}

uint8_t access_ask_do_opener_take_out(const access_ask_run *run) {
    const keyring_opener *opener = find_opener(run->facts.openers, run->wish.first);
    const char *reason = run->wish.why == KEYRING_GONE ? " because it is gone." : " because it was stolen.";
    acts_asked asked = {.reference = run->head->seq, .kind = ACTS_MACHINE_OUT, .asking_part = ACTS_PART_KEYS};
    if (opener == NULL) return ACCESS_NOT_THERE;
    if (opener->kind == KEYRING_PAPER) return ACCESS_PAPER_STAYS;
    if (!opener_out_digest(opener, run->wish.why, asked.subject_digest)) {
        access_ask_answer(run, ACCESS_BROKEN, ACCESS_NOT_REFUSED, 0);
        return ACCESS_NOT_REFUSED;
    }
    core_buf_truncate(run->reader->text, 0);
    core_buf_put_str(run->reader->text, core_str_from_cstr("Opener "));
    core_buf_put_u64(run->reader->text, opener->opener);
    core_buf_put_str(run->reader->text, core_str_from_cstr(", machine "));
    core_buf_put_u64(run->reader->text, opener->machine);
    core_buf_put_str(run->reader->text, core_str_from_cstr(", is taken out"));
    core_buf_put_str(run->reader->text, core_str_from_cstr(reason));
    core_buf_put_str(run->reader->text, core_str_from_cstr(" Every key it could open must be replaced at its source."));
    return access_ask_wait(run, &asked);
}

uint8_t access_ask_do_opener_replace_paper(const access_ask_run *run) {
    const keyring_opener *opener = find_opener(run->facts.openers, run->wish.first);
    acts_asked probe = room_probe(run, ACTS_PAPER_OPENER);
    uint8_t refusal = 0;
    if (opener == NULL) return ACCESS_NOT_THERE;
    if (opener->kind != KEYRING_PAPER) return ACCESS_NOT_PAPER;
    if (run->facts.asked->count >= KEYRING_WAITING_MOST) return ACCESS_TOO_MANY;
    refusal = access_ask_room(run, &probe);
    if (refusal != ACCESS_NOT_REFUSED) return refusal;
    send_opener(run, KEYRING_PAPER, core_str_from_cstr("paper"));
    return ACCESS_NOT_REFUSED;
}
