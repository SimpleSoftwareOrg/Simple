#include "systems/inbox/system/tests/inbox_bench.h"

const mail_messages_book *inbox_bench_mail(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "mail.messages"), &bytes);
}

const mail_replies_book *inbox_bench_replies(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "mail.replies"), &bytes);
}

const telegram_in_poll *inbox_bench_telegram(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.telegram_in"), &bytes);
}

const reviews_in_poll *inbox_bench_reviews(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.reviews_in"), &bytes);
}

const hooks_in_book *inbox_bench_hooks(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.hooks_in"), &bytes);
}

const outcall_calls *inbox_bench_outcall(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "outcall.calls"), &bytes);
}

const outcall_blobs *inbox_bench_outcall_blobs(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "outcall.blobs"), &bytes);
}
