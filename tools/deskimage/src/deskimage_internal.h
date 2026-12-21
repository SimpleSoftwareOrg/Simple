#ifndef TOOLS_DESKIMAGE_SRC_DESKIMAGE_INTERNAL_H
#define TOOLS_DESKIMAGE_SRC_DESKIMAGE_INTERNAL_H

#include "tools/deskimage/deskimage.h"

bool deskimage_playbook_validate_lines(deskimage_parser *parser);
bool deskimage_playbook_peek(deskimage_parser *parser, core_str_t *line);
void deskimage_playbook_advance(deskimage_parser *parser);
bool deskimage_playbook_has(deskimage_parser *parser, const char *keyword, core_str_t *line);
bool deskimage_playbook_keyword(core_str_t line, const char *word);
void deskimage_playbook_split(deskimage_parser *parser, core_str_t line, char separator);
void deskimage_playbook_split_control(deskimage_parser *parser, core_str_t line);
bool deskimage_playbook_fail_text(deskimage_parser *parser, const char *text);
bool deskimage_playbook_fail_token(deskimage_parser *parser, const char *prefix, core_str_t token);
bool deskimage_playbook_fail_line_token(deskimage_parser *parser, uint32_t line, const char *prefix, core_str_t token);
bool deskimage_parse_name_token(deskimage_parser *parser, core_str_t token, const char *label);
bool deskimage_parse_uint_token(deskimage_parser *parser, core_str_t token, const char *label, uint64_t *out);
bool deskimage_parse_rect_token(deskimage_parser *parser, core_str_t token);
bool deskimage_parse_header(deskimage_parser *parser);
bool deskimage_parse_host(deskimage_parser *parser, core_str_t line);
bool deskimage_parse_precond(deskimage_parser *parser, core_str_t line);
bool deskimage_parse_landmark(deskimage_parser *parser);
bool deskimage_parse_control(deskimage_parser *parser, core_str_t line);
bool deskimage_parse_screen(deskimage_parser *parser, core_str_t line);
bool deskimage_parse_check(deskimage_parser *parser, core_str_t line);
bool deskimage_parse_step(deskimage_parser *parser, core_str_t line, uint32_t expected_seq);
bool deskimage_parse_preview(deskimage_parser *parser);
bool deskimage_parse_gate(deskimage_parser *parser);
bool deskimage_parse_readback(deskimage_parser *parser, core_str_t line);
bool deskimage_hosts_add_local(deskimage_parser *parser, core_str_t hostname);
bool deskimage_hosts_merge(deskimage_work *work, const char *path);
void deskimage_hosts_sort(deskimage_hosts *hosts);
bool deskimage_load_playbooks(deskimage_work *work);
bool deskimage_parse_cli(deskimage_work *work, int count, char **arguments, bool *wants_help);
bool deskimage_cli_emit_help(const deskimage_cli_context *context);

#endif
