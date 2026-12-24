#include "lib/fmt/boxorder/boxorder.h"

#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"

enum { BOXORDER_FIRST_PRINTED = 0x20, BOXORDER_DELETE = 0x7f };

static const char boxorder_head[] = "boxorder 1";
static const char boxorder_cwd[] = "cwd ";
static const char boxorder_environment[] = "env ";
static const char boxorder_argument[] = "arg ";
static const char boxorder_clear[] = "clear ";
static const char boxorder_end[] = "end";

typedef struct boxorder_rest {
    char *next;
    size_t left;
} boxorder_rest;

typedef struct boxorder_list {
    const char *mark;
    size_t most;
} boxorder_list;

static const boxorder_list boxorder_environments = {boxorder_environment, BOXORDER_ENVIRONMENT};
static const boxorder_list boxorder_arguments = {boxorder_argument, BOXORDER_ARGUMENTS};
static const boxorder_list boxorder_clears = {boxorder_clear, BOXORDER_CLEAR};

static bool boxorder_plain(core_str_t text, char allowed) {
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        if ((byte < BOXORDER_FIRST_PRINTED || byte == BOXORDER_DELETE) && text.ptr[place] != allowed) {
            return false;
        }
    }
    return true;
}

static bool boxorder_absolute(const char *path) {
    return path != NULL && path[0] == '/';
}

static bool boxorder_valid(const boxorder *order) {
    for (size_t place = 0; place < BOXORDER_ENVIRONMENT && order->environment[place] != NULL; place++) {
        const char *equals = strchr(order->environment[place], '=');
        if (equals == NULL || equals == order->environment[place]) {
            return false;
        }
    }
    return boxorder_absolute(order->cwd) && boxorder_absolute(order->arguments[0])
        && (order->clear[0] == NULL || boxorder_absolute(order->clear[0]));
}

static bool boxorder_take(boxorder_rest *rest, const char *mark, char **value) {
    size_t skipped = strlen(mark);
    char *end;
    if (rest->left < skipped || memcmp(rest->next, mark, skipped) != 0) {
        return false;
    }
    end = memchr(rest->next, '\n', rest->left);
    if (end == NULL) {
        return false;
    }
    *end = '\0';
    *value = rest->next + skipped;
    rest->left -= (size_t)(end - rest->next) + 1u;
    rest->next = end + 1;
    return true;
}

static bool boxorder_take_word(boxorder_rest *rest, const char *word) {
    char *after = NULL;
    return boxorder_take(rest, word, &after) && after[0] == '\0';
}

static bool boxorder_take_list(boxorder_rest *rest, const boxorder_list *list, char **words) {
    size_t count = 0;
    char *word = NULL;
    while (boxorder_take(rest, list->mark, &word)) {
        if (count == list->most) {
            return false;
        }
        words[count] = word;
        count++;
    }
    return true;
}

static bool boxorder_take_lines(boxorder *order, boxorder_rest *rest) {
    return boxorder_take_word(rest, boxorder_head) && boxorder_take(rest, boxorder_cwd, &order->cwd)
        && boxorder_take_list(rest, &boxorder_environments, order->environment)
        && boxorder_take_list(rest, &boxorder_arguments, order->arguments) && boxorder_take_list(rest, &boxorder_clears, order->clear)
        && boxorder_take_word(rest, boxorder_end) && rest->left == 0u;
}

bool boxorder_read(boxorder *order, char store[BOXORDER_BYTES], core_str_t text) {
    boxorder_rest rest = {store, text.len};
    memset(order, 0, sizeof *order);
    if (text.len == 0u || text.len > BOXORDER_BYTES || !boxorder_plain(text, '\n')) {
        return false;
    }
    memcpy(store, text.ptr, text.len);
    if (!boxorder_take_lines(order, &rest) || !boxorder_valid(order)) {
        memset(order, 0, sizeof *order);
        return false;
    }
    return true;
}

static bool boxorder_put(core_buf_t *into, const char *mark, const char *value) {
    core_str_t bytes = core_str_from_cstr(value);
    core_buf_put_str(into, core_str_from_cstr(mark));
    core_buf_put_str(into, bytes);
    core_buf_put_char(into, '\n');
    return boxorder_plain(bytes, ' ');
}

static bool boxorder_put_list(core_buf_t *into, const boxorder_list *list, char *const *words) {
    size_t count = 0;
    while (count <= list->most && words[count] != NULL) {
        if (count == list->most || !boxorder_put(into, list->mark, words[count])) {
            return false;
        }
        count++;
    }
    return true;
}

static bool boxorder_put_lines(core_buf_t *into, const boxorder *order) {
    return boxorder_put(into, boxorder_head, "") && boxorder_put(into, boxorder_cwd, order->cwd)
        && boxorder_put_list(into, &boxorder_environments, order->environment)
        && boxorder_put_list(into, &boxorder_arguments, order->arguments) && boxorder_put_list(into, &boxorder_clears, order->clear)
        && boxorder_put(into, boxorder_end, "");
}

size_t boxorder_write(char text[BOXORDER_TEXT_BYTES], const boxorder *order) {
    core_buf_t into;
    if (!core_buf_init(&into, text, BOXORDER_TEXT_BYTES)) {
        return 0;
    }
    if (!boxorder_valid(order) || !boxorder_put_lines(&into, order) || core_buf_overflow(&into)) {
        text[0] = '\0';
        return 0;
    }
    return core_buf_len(&into);
}
