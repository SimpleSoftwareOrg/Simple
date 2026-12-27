# apps/factory/keyfiles

The files that `apps/factory/root` looks at before it starts, because a key or a login lies in them or is searched with them. Nothing here keeps or
prints what stands in such a file.

- `factory_model.h`: the file with the model key. It must be a regular file with mode 0600 or narrower and hold one key; `factory_model_index` makes the
  list with which the output of a run is searched for the key.
- `factory_login.h`: the login file of `gh`; one that the group or others can read is refused, with the command that closes it.
- `factory_leaks.h`: the scan program and its two files must be those of this build (`apps/factory/leaks`).

All files are read through `factory_model_sys`, so a test gives its own.
