#include <string.h>

#include "lib/fmt/findingform/findingform.h"

findingform_answer findingform_judge(const findingform *form, const findingform_change *change) {
    if (!form->whole) return FINDINGFORM_DID_NOT_SAY;
    if (memcmp(form->base, change->base, sizeof form->base) != 0) return FINDINGFORM_OTHER_CHANGE;
    if (memcmp(form->patch, change->patch, sizeof form->patch) != 0) return FINDINGFORM_OTHER_CHANGE;
    if (form->verdict == FINDINGFORM_APPROVE) return FINDINGFORM_APPROVED;
    if (form->verdict == FINDINGFORM_REPAIR) return FINDINGFORM_MUST_REPAIR;
    return FINDINGFORM_DID_NOT_SAY;
}
