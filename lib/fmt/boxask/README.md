# lib/fmt/boxask

A request for one box, the policy of a machine, and the judgement between them. Pure: no I/O, no allocation, no clock. It starts nothing.

A program that wants a box writes a `boxask`. The program that may start boxes reads it, reads the policy file of the machine, and gets either a
refusal or the argument list for the container program. There is **no field** for a device, more rights, the machine's own network, the socket of
the container program or a free option, so nobody can ask for them.

| Call | Does |
|---|---|
| `boxask_read`, `boxask_write` | text to struct and back, to the same bytes. The struct points into the text: the text must live as long |
| `boxask_policy_read` | the policy file. After a refusal the policy is all zeros and allows nothing |
| `boxask_judge` | checks the form of the request again, then compares it with the policy. A request filled by hand is judged like one that was read |
| `boxask_list` | judges, then writes the words of the argument list, each ended by a zero byte. After a refusal the list is empty |

## The request

At most 16,384 bytes. The lines stand in this order, each ends with a line break, one space between the parts, nothing follows `end`.

| Line | How many | Content |
|---|---|---|
| `boxask 1` | 1 | the version |
| `name NAME` | 1 | 2 to 64 of `a-z 0-9 . _ -`, a letter or digit first. Docker takes no name of one character |
| `image NAME@sha256:DIGEST` | 1 | at most 256 bytes, 64 hex digits, no tag |
| `user N`, `group N` | 1 each | 1 to 2,147,483,647. Never 0 |
| `processor N` | 1 | thousandths of a processor, 1 to 1,024,000 |
| `memory N` | 1 | bytes, from 6,291,456. There is no swap |
| `operations N` | 1 | reads per second and writes per second on each disk of the policy, 1 to 1,000,000,000 |
| `processes N` | 1 | 1 to 4,194,304 |
| `seconds N` | 1 | how long the box may run, 1 to 604,800. **Not in the argument list**: who starts the box must end it |
| `write FROM INTO`, `read FROM INTO` | 0 to 16 | a folder or a file of the machine, and its place in the box |
| `socket FROM INTO` | 0 to 4 | a socket of the machine, and its place in the box |
| `word WORD` | 1 to 32 | the command, 1 to 256 printed characters without a space. The first is the program and does not begin with `-` |
| `end` | 1 | |

Paths are absolute, at most 256 bytes of `a-z A-Z 0-9 . _ - /`, without an empty part, `.` or `..`. No two things go to the same place, and
nothing goes to `/proc`, `/sys`, `/dev` or `/tmp`, or below them.

## The policy

| Line | How many | Content |
|---|---|---|
| `boxpolicy 1` | 1 | |
| `client PATH` | 1 | the container program |
| `user` to `seconds` | 1 each | the one user and group, and the highest limits |
| `disk /dev/NAME` | 1 to 4 | the disks that `operations` limits |
| `read PATH`, `write PATH`, `offline PATH` | 0 to 16 | roots; see below |
| `socket PATH` | 0 to 4 | the only sockets. The path ends in `.sock`, and never in `/docker.sock`, `/containerd.sock` or `/podman.sock` |
| `start bridge PROGRAM IMAGE`, `start none PROGRAM IMAGE` | 0 to 8 | what may be started, with or without a network |
| `scratch BYTES PATH` | 0 or 1 behind each `start` | a disk in memory for this program, on which files may be run |
| `end` | 1 | |

- A folder must lie **below** a root. A folder that is a root itself, or that holds one, is refused, also when it lies below another root. The
  nearest root decides: `read /a` with `write /a/b` allows writing only below `/a/b`.
- `offline` is a `read` root whose content goes only into a box without network: a login, for example.
- Never, whatever the policy says: folders in, or around, `/home /root /run /var/run /var/lib/docker /var/lib/containerd /proc /sys /dev /etc
  /boot /usr`, and any path with a part that ends in `.sock`.
- **A `start` line decides image, network and scratch disk. It does not say which code runs**: a request may lay its own folder over `/usr/bin`,
  and the program name then starts a file of that folder. A request cannot name a network, and nothing else goes to the place of the scratch disk.
- **One root does not separate two boxes from each other**: who may ask for `/runs/42` may also ask for `/runs/41`.
- Text only: whether a path is a link, or a `.sock` in the policy really a socket and which program listens on it, is not seen here. Whoever
  writes the policy answers for its sockets.

## The list

Every option is one word with `=`, so no value can become an option; the words of the command stand behind the image. Always there: `--init`, the
label `boxask=1`, no rights, no new ones, a system that can only be read, 1 GiB `/tmp`, no swap, no core file.

`boxask_factory_test` builds the orders the factory gives today with `apps/factory/container` and compares word by word. Ours has three words more:
the label and the two limits of the disk. The factory's `--rm` for the harvest is missing here: who starts the box also removes it.
`apps/factory/container` refuses every command word that begins with `-`; here only the first one is refused.
