#ifndef HOUSE_ACCESS_MODEL_H
#define HOUSE_ACCESS_MODEL_H

#include "systems/house/shared/house_access/house_access.h"

__attribute__((warn_unused_result)) house_verdict house_access_model_case(const house_caller *caller, const house_case_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_model_media_get(const house_caller *caller, const house_media_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_model_media_attach(const house_caller *caller, const house_media_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_model_knowhow(const house_caller *caller, const house_knowhow_ask *ask);

#endif
