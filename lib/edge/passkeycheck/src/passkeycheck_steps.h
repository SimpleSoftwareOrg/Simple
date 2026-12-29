#ifndef LIB_EDGE_PASSKEYCHECK_SRC_PASSKEYCHECK_STEPS_H
#define LIB_EDGE_PASSKEYCHECK_SRC_PASSKEYCHECK_STEPS_H

#include "lib/edge/passkeycheck/passkeycheck.h"

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_client_step(const passkeycheck_question *question, core_str_t text, const char *type,
                                                                               passkeycheck_work *work);

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_device_step(const passkeycheck_question *question, es256_bytes_t bytes,
                                                                               passkeydata_device *device);

#endif
