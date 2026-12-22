# apps/factory/said

`factory-said KEY_FILE STORE LIST` reads the stored stdout of an agent and prints its last message and its commands in the form of
`lib/fmt/said` (#302). It is a trusted program of the factory's host, like `factory-scan`, and must lie beside it: it uses
no network, and the key file comes by path.

`LIST` names the chunks (`said_list_head` and their hashes); each is a file of the blob store. A message or command that holds the key, in any
form `factory-scan` knows, is left out and marked as hidden. When the key file cannot be read, or a chunk is missing or is not what its hash says, it
prints nothing and its exit code is not 0.
