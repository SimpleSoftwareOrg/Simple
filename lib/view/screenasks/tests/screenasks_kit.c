#include "lib/view/screenasks/tests/screenasks_kit.h"

#include <string.h>

screenasks_number screenasks_kit_number(uint32_t seed) {
    screenasks_number number;
    memset(&number, 0xA5, sizeof number);
    memcpy(number.bytes + SCREENASKS_NUMBER_BYTES - sizeof seed, &seed, sizeof seed);
    return number;
}

screenasks_question screenasks_kit_question(uint64_t person, uint32_t action) {
    screenasks_question question = {.person = person, .action = action, .part = 1, .parts = 1, .offers_yes = true, .argument_bytes = 5};
    memset(question.shown, (int)(action % 251u), sizeof question.shown);
    memcpy(question.arguments, "post4", question.argument_bytes);
    return question;
}

screenasks_press screenasks_kit_press(uint32_t seed, uint64_t person, uint64_t after) {
    return (screenasks_press){.number = screenasks_kit_number(seed), .person = person, .now = SCREENASKS_KIT_START + after};
}

screenasks_opened screenasks_kit_open(screenasks_book *book, uint32_t seed, uint64_t person, uint64_t after) {
    screenasks_question question = screenasks_kit_question(person, seed);
    screenasks_number number = screenasks_kit_number(seed);
    return screenasks_open(book, &question, &number, SCREENASKS_KIT_START + after);
}

bool screenasks_kit_same(const screenasks_question *left, const screenasks_question *right) {
    bool plain = left->person == right->person && left->action == right->action && left->part == right->part && left->parts == right->parts;
    bool words = left->offers_yes == right->offers_yes && left->argument_bytes == right->argument_bytes;
    return plain && words && memcmp(left->shown, right->shown, sizeof left->shown) == 0 &&
           memcmp(left->arguments, right->arguments, sizeof left->arguments) == 0;
}

bool screenasks_kit_there(const screenasks_book *book, uint32_t seed, uint64_t person, uint64_t after) {
    screenasks_press press = screenasks_kit_press(seed, person, after);
    screenasks_question held;
    return screenasks_look(book, &press, &held);
}
