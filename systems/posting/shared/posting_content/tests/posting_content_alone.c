#include "systems/posting/shared/posting_content/tests/posting_content_alone.h"

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { ALONE_FOLDS = 64 };

static ev_fold alone_folds[ALONE_FOLDS];
static ev_selector alone_selector;
ev_module posting_content_alone;

void posting_content_alone_open(void) {
    const ev_selector *whole = &posting_content_module.selectors[0];
    uint16_t count = 0;
    for (uint16_t index = 0; index < whole->fold_count && count < ALONE_FOLDS; index++) {
        if (whole->folds[index].kind / EV_SCOPE_KINDS == CHANNELS_SCOPE) continue;
        alone_folds[count] = whole->folds[index];
        count++;
    }
    alone_selector = *whole;
    alone_selector.folds = alone_folds;
    alone_selector.fold_count = count;
    posting_content_alone = posting_content_module;
    posting_content_alone.selectors = &alone_selector;
}
