#include <string.h>

#include "lib/drv/linelink/tests/kit.h"
#include "lib/sim/testfit/testfit.h"

static unsigned char out_bytes[LINEWIRE_MOST];
static unsigned char out_text[LINE_TEXT_MOST];

uint32_t linelink_raw(const void *bytes, uint32_t len) {
    return hostsim_unix_client_at(&linelink_kit.net, linelink_kit.clock.mono_ms, bytes, len);
}

static void connect_again(kit_helper *helper) {
    const linewire_message greeting = {.verb = LINEWIRE_GREETING, .connection = helper->connection, .number = helper->got};
    helper->client = linelink_raw(out_bytes, linewire_write(out_bytes, &greeting));
    helper->greeted = false;
    helper->have = 0;
    helper->sent = 0;
    helper->told = helper->got;
    if (helper->client == 0) helper->faults++;
}

void linelink_helper_cut(kit_helper *helper) {
    if (helper->client != 0) {
        testfit_sure(hostsim_unix_client_end(&linelink_kit.net, helper->client, linelink_kit.clock.mono_ms));
    }
    helper->client = 0;
    helper->have = 0;
}

static void hear_line(kit_helper *helper, const linewire_message *message) {
    if (message->number != helper->got + 1u) helper->faults++;
    for (uint32_t index = 0; index < message->length; index++) {
        if (message->text[index] != linelink_kit_byte(KIT_FROM_MAIN, message->number, index)) helper->faults++;
    }
    helper->got = message->number;
}

static void hear_message(kit_helper *helper, const linewire_message *message) {
    if ((message->verb == LINEWIRE_GREETING) == helper->greeted) helper->faults++;
    if (message->verb == LINEWIRE_SAY) {
        hear_line(helper, message);
        return;
    }
    if (message->number < helper->dropped || message->number > helper->made) helper->faults++;
    helper->greeted = true;
    helper->dropped = message->number;
    if (helper->sent < helper->dropped) helper->sent = helper->dropped;
}

static void hear_all(kit_helper *helper) {
    linewire_message message;
    uint32_t used = 0;
    linewire_rc said = linewire_read(helper->inbox, helper->have, &message, &used);
    while (said == LINEWIRE_OK) {
        hear_message(helper, &message);
        helper->have -= used;
        memmove(helper->inbox, helper->inbox + used, helper->have);
        said = linewire_read(helper->inbox, helper->have, &message, &used);
    }
    if (said != LINEWIRE_MORE) helper->faults++;
}

static void take_answers(kit_helper *helper) {
    const hostsim_unix_client *client = hostsim_unix_client_of(&linelink_kit.net, helper->client);
    if (client == NULL || helper->deaf) return;
    memcpy(helper->inbox + helper->have, client->answer, client->answer_len);
    helper->have += hostsim_unix_client_drain(&linelink_kit.net, helper->client, client->answer_len);
    hear_all(helper);
}

static bool next_message(kit_helper *helper, linewire_message *message) {
    if (!helper->greeted) return false;
    if (helper->got > helper->told && !helper->silent) {
        helper->told = helper->got;
        *message = (linewire_message){.verb = LINEWIRE_TAKEN, .number = helper->got};
        return true;
    }
    if (helper->sent >= helper->made) return false;
    helper->sent++;
    for (uint32_t index = 0; index < helper->length; index++) {
        out_text[index] = linelink_kit_byte(KIT_FROM_HELPER, helper->sent, index);
    }
    *message = (linewire_message){.verb = LINEWIRE_SAY, .number = helper->sent, .length = helper->length, .text = out_text};
    return true;
}

void linelink_helper_step(kit_helper *helper) {
    linewire_message message;
    hostsim_unix_span span = {.ptr = out_bytes, .len = 0};
    if (helper->client != 0) take_answers(helper);
    if (helper->client == 0 || hostsim_unix_settled(&linelink_kit.net, helper->client)) {
        connect_again(helper);
        return;
    }
    if (!next_message(helper, &message)) return;
    span.len = linewire_write(out_bytes, &message);
    if (!hostsim_unix_client_more(&linelink_kit.net, helper->client, linelink_kit.clock.mono_ms, span)) {
        linelink_helper_cut(helper);
    }
}
