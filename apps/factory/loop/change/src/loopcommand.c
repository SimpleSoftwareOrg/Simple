#include <string.h>

#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPCOMMAND_NUMBER_BYTES = 64 };

static char *loopcommand_text(loopcommand *command, core_str_t head, core_str_t tail) {
    char *place = command->text + command->used;
    const size_t left = sizeof command->text - command->used;
    if (head.len >= left || tail.len >= left - head.len) command->fits = false;
    if (head.len > 0 && memchr(head.ptr, '\0', head.len) != NULL) command->fits = false;
    if (tail.len > 0 && memchr(tail.ptr, '\0', tail.len) != NULL) command->fits = false;
    if (!command->fits) return NULL;
    if (head.len > 0) memcpy(place, head.ptr, head.len);
    if (tail.len > 0) memcpy(place + head.len, tail.ptr, tail.len);
    place[head.len + tail.len] = '\0';
    command->used += head.len + tail.len + 1u;
    return place;
}

void loopcommand_begin(loopcommand *command, core_str_t program, uint32_t seconds) {
    command->input = (core_str_t){NULL, 0};
    command->used = 0;
    command->words = 0;
    command->settings = 0;
    command->seconds = seconds;
    command->fits = true;
    command->setting[0] = NULL;
    loopcommand_add(command, program);
}

void loopcommand_add_pair(loopcommand *command, core_str_t head, core_str_t tail) {
    if (command->words == LOOPCOMMAND_WORDS) command->fits = false;
    if (!command->fits) return;
    command->word[command->words] = loopcommand_text(command, head, tail);
    command->words++;
    command->word[command->words] = NULL;
}

void loopcommand_add(loopcommand *command, core_str_t word) {
    loopcommand_add_pair(command, word, (core_str_t){NULL, 0});
}

void loopcommand_add_words(loopcommand *command, const char *words) {
    core_str_t rest = core_str_from_cstr(words);
    core_str_t word;
    while (rest.len > 0) {
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &word, &rest);
        loopcommand_add(command, word);
    }
}

void loopcommand_add_number(loopcommand *command, const char *head, int64_t number) {
    char text[LOOPCOMMAND_NUMBER_BYTES];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, head);
    core_buf_put_u64(&into, number > 0 ? (uint64_t)number : 0u);
    if (core_buf_overflow(&into)) command->fits = false;
    loopcommand_add(command, core_buf_str(&into));
}

void loopcommand_set(loopcommand *command, const char *name, core_str_t value) {
    if (command->settings == LOOPCOMMAND_SETTINGS) command->fits = false;
    if (!command->fits) return;
    command->setting[command->settings] = loopcommand_text(command, core_str_from_cstr(name), value);
    command->settings++;
    command->setting[command->settings] = NULL;
}

bool loopcommand_run(const loopworld *world, const loopcommand *command, loopworld_answer *answer) {
    *answer = (loopworld_answer){0};
    if (!command->fits) {
        answer->err = core_str_from_cstr("the command is too long");
        return false;
    }
    return world->ops->run(world->context, command, answer);
}
