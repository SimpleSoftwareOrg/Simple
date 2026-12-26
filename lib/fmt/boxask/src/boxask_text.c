#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/boxask/boxask.h"
#include "lib/fmt/boxask/src/boxask_check.h"
#include "lib/fmt/boxask/src/boxask_line.h"

static const char text_head[] = "boxask 1";
static const char text_name[] = "name ";
static const char text_image[] = "image ";
static const char text_write[] = "write ";
static const char text_read[] = "read ";
static const char text_socket[] = "socket ";
static const char text_word[] = "word ";
static const char text_end[] = "end";

static bool take_folder(core_str_t *rest, boxask_folder *folder) {
    core_str_t value = {0};
    folder->writable = boxask_line(rest, text_write, &value);
    if (!folder->writable && !boxask_line(rest, text_read, &value)) return false;
    boxask_halves(value, &folder->from, &folder->into);
    return true;
}

static boxask_refusal take_folders(boxask *ask, core_str_t *rest) {
    boxask_folder folder;
    while (take_folder(rest, &folder)) {
        if (ask->folder_count == BOXASK_FOLDERS) return BOXASK_TOO_MANY;
        ask->folders[ask->folder_count] = folder;
        ask->folder_count++;
    }
    return BOXASK_FINE;
}

static boxask_refusal take_sockets(boxask *ask, core_str_t *rest) {
    core_str_t value;
    while (boxask_line(rest, text_socket, &value)) {
        if (ask->socket_count == BOXASK_SOCKETS) return BOXASK_TOO_MANY;
        boxask_halves(value, &ask->sockets[ask->socket_count].from, &ask->sockets[ask->socket_count].into);
        ask->socket_count++;
    }
    return BOXASK_FINE;
}

static boxask_refusal take_command(boxask *ask, core_str_t *rest) {
    core_str_t value;
    while (boxask_line(rest, text_word, &value)) {
        if (ask->command_count == BOXASK_COMMAND) return BOXASK_TOO_MANY;
        ask->command[ask->command_count] = value;
        ask->command_count++;
    }
    return BOXASK_FINE;
}

static boxask_refusal take_all(boxask *ask, core_str_t rest) {
    boxask_refusal refusal;
    if (!boxask_line_is(&rest, text_head) || !boxask_line(&rest, text_name, &ask->name)) return BOXASK_NO_FORM;
    if (!boxask_line(&rest, text_image, &ask->image) || !boxask_numbers_read(&rest, ask->numbers)) return BOXASK_NO_FORM;
    refusal = take_folders(ask, &rest);
    refusal = refusal == BOXASK_FINE ? take_sockets(ask, &rest) : refusal;
    refusal = refusal == BOXASK_FINE ? take_command(ask, &rest) : refusal;
    if (refusal != BOXASK_FINE) return refusal;
    return boxask_line_is(&rest, text_end) && rest.len == 0u ? boxask_check(ask) : BOXASK_NO_FORM;
}

boxask_refusal boxask_read(boxask *ask, core_str_t text) {
    boxask_refusal refusal;
    memset(ask, 0, sizeof *ask);
    if (text.len > BOXASK_TEXT) return BOXASK_TOO_LONG;
    refusal = take_all(ask, text);
    if (refusal != BOXASK_FINE) memset(ask, 0, sizeof *ask);
    return refusal;
}

static void put_line(core_buf_t *into, const char *mark, core_str_t value) {
    core_buf_put_str(into, core_str_from_cstr(mark));
    core_buf_put_str(into, value);
    core_buf_put_char(into, '\n');
}

static void put_folder(core_buf_t *into, const char *mark, const boxask_folder *folder) {
    core_buf_put_str(into, core_str_from_cstr(mark));
    core_buf_put_str(into, folder->from);
    core_buf_put_char(into, ' ');
    core_buf_put_str(into, folder->into);
    core_buf_put_char(into, '\n');
}

static void put_all(core_buf_t *into, const boxask *ask) {
    put_line(into, text_head, (core_str_t){0});
    put_line(into, text_name, ask->name);
    put_line(into, text_image, ask->image);
    for (uint32_t index = 0; index < BOXASK_NUMBERS; index++) {
        core_buf_put_str(into, core_str_from_cstr(boxask_ranges[index].mark));
        core_buf_put_u64(into, ask->numbers[index]);
        core_buf_put_char(into, '\n');
    }
    for (uint32_t index = 0; index < ask->folder_count; index++) {
        put_folder(into, ask->folders[index].writable ? text_write : text_read, &ask->folders[index]);
    }
    for (uint32_t index = 0; index < ask->socket_count; index++) put_folder(into, text_socket, &ask->sockets[index]);
    for (uint32_t index = 0; index < ask->command_count; index++) put_line(into, text_word, ask->command[index]);
    put_line(into, text_end, (core_str_t){0});
}

size_t boxask_write(char text[BOXASK_TEXT + 1], const boxask *ask) {
    core_buf_t into;
    if (!core_buf_init(&into, text, BOXASK_TEXT + 1) || boxask_check(ask) != BOXASK_FINE) return 0;
    put_all(&into, ask);
    if (!core_buf_overflow(&into)) return core_buf_len(&into);
    text[0] = '\0';
    return 0;
}
