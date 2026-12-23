# apps/factory/said

`factory-said KEY_FILE STORE LIST` reads the stored stdout of an agent and prints its last message and its commands in the form of
`lib/fmt/said` (#302). It is a trusted program of the factory's host, like `factory-scan`, and must lie beside it: it uses
no network, and the key file comes by path.

It reads both OpenCode (`type`) and agy (`event`) lines. A top-level text `event` selects agy. For agy, the last message joins
the `text_delta` parts of the last `agent_response` step that has text (up to 65,536 bytes; `result.response` is not used), and
commands come from `run_command` tool steps in state `DONE` or `ERROR` with exit codes read from the first five lines of
`tool_info.output`, and only above its line `Command output:`: what the command itself printed is never taken for its exit code.

`LIST` names the chunks (`said_list_head` and their hashes); each is a file of the blob store. A message or command that holds the key, in any
form `factory-scan` knows, is left out and marked as hidden. For agy, the key check runs on the whole joined message before it is
clipped to 12,000 bytes. When the key file cannot be read, or a chunk is missing or is not what its hash says, it prints nothing
and its exit code is not 0.

`factory-said --agy-login FILE STORE LIST` uses a JSON login file in place of the key file.
It reads `FILE` with the same rules as `factory-scan --agy-login` and hides any message or command holding those tokens or a renewed `ya29.` or `1//0` token.
