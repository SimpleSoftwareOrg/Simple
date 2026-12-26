#include "lib/ds/noticesend/tests/noticesend_kit.h"

#include <stdint.h>

#include "lib/ds/noticesend/noticesend.h"

enum { MINUTE_S = 60 };

noticesend_kit_phone noticesend_kit_at(noticesend_habits habits, uint32_t minute) {
    return (noticesend_kit_phone){.habits = habits, .clock = {.now_s = NOTICESEND_KIT_NOW, .local_min = NOTICESEND_KIT_DAY + minute}};
}

void noticesend_kit_comes(noticesend_kit_phone *phone, noticesend_kit_news news) {
    if (phone->open.calm == 0) phone->open.calm_local_min = phone->clock.local_min;
    phone->open.loud += news.loud;
    phone->open.quick += news.quick;
    phone->open.calm += news.calm;
}

noticesend_answer noticesend_kit_ask(const noticesend_kit_phone *phone) {
    return noticesend_next(&phone->habits, &phone->open, &phone->before, &phone->clock);
}

static void sound_went_out(noticesend_kit_phone *phone) {
    phone->open.told += phone->open.again;
    phone->open.again = 0;
    phone->before.sound_before_s = phone->before.sound_s;
    phone->before.sound_s = phone->clock.now_s;
}

static void message_went_out(noticesend_kit_phone *phone) {
    noticesend_open *open = &phone->open;
    if (open->again == 0) open->again_s = phone->clock.now_s;
    open->told += open->quick + open->calm;
    open->again += open->loud;
    open->quick = 0;
    open->calm = 0;
    open->loud = 0;
    phone->before.message_s = phone->clock.now_s;
}

noticesend_answer noticesend_kit_step(noticesend_kit_phone *phone) {
    noticesend_answer answer = noticesend_kit_ask(phone);
    if (answer.sound) sound_went_out(phone);
    if (answer.move == NOTICESEND_SEND) message_went_out(phone);
    return answer;
}

void noticesend_kit_pass(noticesend_kit_phone *phone) {
    phone->clock.now_s += MINUTE_S;
    phone->clock.local_min++;
}

static uint64_t shorter(uint64_t pause, uint64_t until, uint64_t now) {
    return until > now && until - now < pause ? until - now : pause;
}

uint64_t noticesend_kit_pause(const noticesend_kit_phone *phone, const noticesend_answer *answer) {
    uint64_t now_min = phone->clock.now_s / MINUTE_S;
    uint64_t pause = answer->move == NOTICESEND_SEND ? 1 : NOTICESEND_DAY_MIN;
    pause = shorter(pause, answer->until_s / MINUTE_S, now_min);
    return shorter(pause, answer->until_local_min, phone->clock.local_min);
}
