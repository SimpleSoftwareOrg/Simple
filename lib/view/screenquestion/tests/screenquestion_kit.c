#include "lib/view/screenquestion/tests/screenquestion_kit.h"

#include <string.h>

#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { KIT_ARENA = 1048576 };

const char ask_number[] = "0123456789abcdef0123456789abcdef";
const char ask_hash[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
const char ask_picture[] = "/screens/pictures/0123456789abcdef0123456789abcdef/posters/night.webp";
char ask_lines[SCREENFRAME_LINES_MAX];

const char *const ask_facts[SCREENQUESTION_FACTS_MAX] = {"Telegram, weekly", "today, 18:00",     "Lantern Night", "Friday 8 January",
                                                               "22:00",            "Before midnight 20", "Tickets",       "Telegram, weekly"};

core_str_t ask_str(const char *words) {
    return core_str_from_cstr(words);
}

screenquestion_fact ask_there(const char *words) {
    return (screenquestion_fact){.words = ask_str(words), .state = SCREENQUESTION_THERE};
}

ask_kit *ask_begin(void) {
    static ask_kit kit;
    kit = (ask_kit){0};
    kit.pictures[0] = ask_str(ask_picture);
    kit.asks = (screenquestion){.person = ask_str("Ash"), .approvers = ask_str("Ash or Linden")};
    kit.asks.number = ask_str(ask_number);
    kit.asks.hash = ask_str(ask_hash);
    kit.asks.text = ask_str("Come early.\nThe lanterns are lit at ten.");
    for (uint32_t item = 0; item < SCREENQUESTION_CHANNEL; item++) kit.asks.facts[item] = ask_there(ask_facts[item]);
    kit.asks.warnings = kit.warnings;
    kit.asks.pictures = kit.pictures;
    kit.asks.picture_count = 1;
    kit.asks.pictures_state = SCREENQUESTION_THERE;
    kit.asks.letters = screenframe_kit_letters("regular");
    kit.asks.line = 40;
    kit.asks.part = 1;
    kit.asks.deed = SCREENQUESTION_DEED_NEW_POST;
    kit.asks.may = true;
    kit.asks.whole = true;
    return &kit;
}

ask_kit *ask_begin_long(void) {
    static char text[ASK_LONG];
    ask_kit *kit = ask_begin();
    for (size_t index = 0; index < sizeof text; index++) text[index] = index % 40 == 39 ? '\n' : 'a';
    kit->asks.text = (core_str_t){.ptr = text, .len = sizeof text};
    kit->asks.line = 80;
    return kit;
}

ask_kit *ask_for(uint8_t deed) {
    ask_kit *kit = ask_begin();
    kit->asks.deed = deed;
    if (deed != SCREENQUESTION_DEED_SWITCH_OFF) return kit;
    memset(kit->asks.facts, 0, sizeof kit->asks.facts);
    kit->asks.facts[SCREENQUESTION_CHANNEL] = ask_there(ask_facts[SCREENQUESTION_CHANNEL]);
    kit->asks.text = (core_str_t){0};
    kit->asks.picture_count = 0;
    kit->asks.pictures_state = SCREENQUESTION_FAILED;
    return kit;
}

void ask_set(ask_kit *kit, uint32_t item, const char *words) {
    if (item == SCREENQUESTION_TEXT) {
        kit->asks.text = ask_str(words);
    } else if (item == SCREENQUESTION_PICTURES) {
        kit->pictures[0] = ask_str(words);
        kit->asks.picture_count = 1;
        kit->asks.pictures_state = SCREENQUESTION_THERE;
    } else {
        kit->asks.facts[item] = ask_there(words);
    }
}

void ask_leave_out(ask_kit *kit, uint32_t item) {
    if (item == SCREENQUESTION_TEXT) {
        kit->asks.text = (core_str_t){0};
    } else if (item == SCREENQUESTION_PICTURES) {
        kit->asks.picture_count = 0;
        kit->asks.pictures_state = SCREENQUESTION_FAILED;
    } else {
        kit->asks.facts[item] = (screenquestion_fact){0};
    }
}

bool ask_needs_item(uint8_t deed, uint32_t item) {
    return (screenquestion_needs(deed) >> item & 1U) == 1U;
}

bool ask_write(ask_kit *kit) {
    static _Alignas(16) unsigned char bytes[KIT_ARENA];
    core_arena_t arena;
    core_buf_t lines;
    core_arena_init(&arena, bytes, sizeof bytes);
    core_buf_init(&lines, ask_lines, sizeof ask_lines);
    if (!screenquestion_write(&lines, &kit->asked, &kit->asks, &arena) || core_arena_used(&arena) != 0) return false;
    return page_kit_read(&kit->read, core_buf_str(&lines));
}

bool ask_says(const char *words) {
    return strstr(ask_lines, words) != NULL;
}

bool ask_has_yes(void) {
    return ask_says("\"yes_0123") || ask_says("\"_yes\"") || ask_says("Yes, ");
}

bool ask_refuses(ask_kit *kit, uint32_t why, const char *said) {
    if (!ask_write(kit)) return false;
    return kit->asked.why == why && !kit->asked.offers_yes && !ask_has_yes() && ask_says(said);
}

bool ask_silent(ask_kit *kit) {
    return ask_write(kit) && kit->asked.why != 0 && !kit->asked.offers_yes && !ask_has_yes();
}

size_t ask_place(const char *list, const char *name) {
    const char *start = strstr(ask_lines, list);
    const char *place = start == NULL ? NULL : strstr(start, name);
    return place == NULL ? 0 : (size_t)(place - start);
}
