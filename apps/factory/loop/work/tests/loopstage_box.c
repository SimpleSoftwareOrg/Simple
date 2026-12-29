#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/tests/loopstage.h"

const char *loopstage_new_box(loopstage *stage, loopworld_answer *answer) {
    if (stage->stays_created == 0) return "running:Up 3 seconds";
    stage->stays_created--;
    answer->code = 1;
    return "created:Created";
}

core_str_t loopstage_say_box(loopstage *stage, const char *box, const char *command) {
    const char *start = strstr(command, "--label=start=");
    core_buf_t into;
    (void)core_buf_init(&into, stage->boxes, sizeof stage->boxes);
    looptext_put(&into, box);
    if (box[0] == '\0' || start == NULL) return core_buf_str(&into);
    core_buf_put_char(&into, ' ');
    start += strlen("--label=start=");
    core_buf_put_str(&into, (core_str_t){start, strcspn(start, "\n")});
    return core_buf_str(&into);
}
