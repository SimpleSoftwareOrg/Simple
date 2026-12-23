#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/notice_send/notice_send.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const int64_t FUZZ_CHAT = -1001234567890;
static _Alignas(16) unsigned char fuzz_arena[NOTICE_SEND_ARENA_BYTES];
static notice_send_page fuzz_page;

static void require(bool holds) {
    if (!holds) abort();
}

static void fuzz_answer(const uint8_t *data, size_t size) {
    outcall_answered event = {.status = (uint16_t)(200u + (data[0] & 7u) * 50u), .exchanged = 1u};
    notice_send_answer answer = {.event = &event, .chat_id = FUZZ_CHAT, .body = {.ptr = (const char *)data + 1, .len = size - 1u}};
    notice_send_verdict verdict = notice_send_judge(&answer, fuzz_arena, sizeof fuzz_arena);
    require(verdict.result >= CHANNELS_NOTICE_ARRIVED && verdict.result <= CHANNELS_NOTICE_UNSURE);
    require(verdict.why <= CHANNELS_NOTICE_WHY_MAX);
    require((verdict.result == CHANNELS_NOTICE_ARRIVED) == (verdict.why == CHANNELS_NOTICE_WHY_NONE));
    require(verdict.result != CHANNELS_NOTICE_ARRIVED || event.status == 200u);
    require(verdict.result != CHANNELS_NOTICE_NOT_SENT || (event.status >= 400u && event.status < 500u));
}

static void fuzz_text(const uint8_t *data, size_t size) {
    const notice_send_letter letter = {.chat_id = FUZZ_CHAT, .text = {.ptr = (const char *)data, .len = size}};
    memset(&fuzz_page, 0, sizeof fuzz_page);
    if (!notice_send_write(&letter, &fuzz_page)) return;
    require(size > 0u && size <= EDITORIAL_NOTICE_TEXT_MAX && fuzz_page.wire_bytes <= sizeof fuzz_page.wire);
    require(cred_check((core_str_t){.ptr = fuzz_page.wire, .len = fuzz_page.wire_bytes}) == CRED_OK);
    require(cred_check((core_str_t){.ptr = fuzz_page.path, .len = fuzz_page.path_bytes}) == CRED_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1u) return 0;
    fuzz_answer(data, size);
    fuzz_text(data, size);
    return 0;
}
