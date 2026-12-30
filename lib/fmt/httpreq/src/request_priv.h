#ifndef LIB_FMT_HTTPREQ_SRC_REQUEST_PRIV_H
#define LIB_FMT_HTTPREQ_SRC_REQUEST_PRIV_H

#include "lib/fmt/httpreq/httpreq.h"

__attribute__((warn_unused_result)) bool httpreq_slice_arg_bad(core_str_t s);
__attribute__((warn_unused_result)) bool httpreq_args_bad(const http_url_t *url, const http_get_options_t *options);
__attribute__((warn_unused_result)) bool httpreq_invalid(const http_url_t *url, const http_get_options_t *options);
__attribute__((warn_unused_result)) bool httpreq_name_is(core_str_t n, core_str_t lower);

#endif
