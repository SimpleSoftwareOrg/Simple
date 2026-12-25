#include <string.h>

#include "tools/lake/names/tests/lakenames_kit.h"

bool lakenames_capture_write(void *context, const char *text, size_t length) {
    lakenames_capture *capture = context;
    capture->writes++;
    if (capture->writes == capture->fail_at || length > sizeof capture->text - capture->used) return false;
    memcpy(capture->text + capture->used, text, length);
    capture->used += length;
    return true;
}
