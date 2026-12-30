#ifndef APPS_FACTORY_LOOP_SRC_LOOPCLI_VERDICT_H
#define APPS_FACTORY_LOOP_SRC_LOOPCLI_VERDICT_H

#include "apps/factory/loop/loopcli.h"

__attribute__((warn_unused_result)) bool loopcli_say_verdict(const loopcli *cli, const loopcli_words *more, const char **trouble);

#endif
