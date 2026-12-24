# tools/nodelab

Test programs that treat containers as machines. Nothing here is for production.

## nodewire

    nodewire ADDRESS PORT SOCKET RULES

Joins machines over TCP to the Unix socket of the head, and holds, delays or breaks a connection on purpose, without any added right. In
production a ready proxy inside an encrypted tunnel does the joining.

It listens on one IPv4 address (port 0: the system chooses) and connects each caller to the Unix socket. At most 16 connections. When nobody
listens there, or its queue is full, the caller is closed at once. Each way holds at most 64 KiB, then nothing more is read, so the sender
feels it. Exit code 1: a rule or the waiting failed; 2: refused words or address.

**RULES** is a text file, read again four times a second. One line for each node, named by the last number of its address (1 to 254).
`into` is towards the node, `from` comes from it, `both` is both. Amounts are 1 to 1,000,000,000.

| Line | Effect |
|---|---|
| `2 into hold` | passes nothing on, and loses nothing while both sides live |
| `2 both late 300` | passes every byte on after 300 ms, in order |
| `2 from break 700` | after 700 more bytes that way the connection is cut; each new connection starts to count again |

A missing file means no rules. Every line ends with a line end; a line that cannot be read, or a second line for a node, stops the program
with its number. So write a new file beside it and rename it.

**When one side ends**, what is held for the other side is still sent, then that side is closed too. Only while the way from the ended side is
on `hold`, its bytes are dropped: a machine that dies takes along what was still on its way. There is no half end: a side that only stops
sending counts as ended. The end of a sender that has much more on its way than wire and kernel hold is seen only when they take the rest.

**The last bytes.** What went out towards the node also arrives, with a `break` to the byte: the wire ends its own sending, throws away what the
node still sends, and closes when the node ends, at the latest two seconds later. Limit: a node that after this time still has not taken all
and goes on sending is cut by the kernel and loses the rest. Sixteen such connections wait beside the open ones; one more cuts the oldest.

**Output**, one line each:

    listening 40123
    rule 2 into hold 0
    open 2 1
    closed 2 1 node_ended dropped=512
    refused 3 nobody

After `open` and `closed` stand the node and the number of the connection. A reason is `head_ended`, `node_ended` or `break`; `dropped` counts
the bytes the wire still held. A refusal is `nobody` or `full`. A rule taken away is `rule 2 into none 0`.

| Header | Job |
|---|---|
| `wirerules.h` | text to rules |
| `wirepass.h` | one way of a connection: bytes, given times and the rule; no sockets |
| `wireloop.h` | the connections; one `poll` a turn |
| `wiresock.h` | the TCP listener |
| `nodewire.h` | the program |

The program has 10 MB of static memory: a time of arrival stands beside every held byte.

## labwork

    labwork JOB pure|exclusive MS CODE WITNESS [memory MB]

The work of a test job. It lasts the given time (at most an hour), touches the given memory (at most 1536 MiB), prints one line,
`job 12 try 1-1-14`, and ends with CODE (0 to 255). It notes in the file WITNESS, one append for each line, times in milliseconds of the
monotonic clock:

    start 1-1-14 12 node=2 pid=31 at=81234567
    end 1-1-14 12 code=7 at=81239571
    twice 1-1-15 12 node=3

- `start` comes first, before the lock, the memory and the output. `end` comes last, after the output.
- `twice` stands there when an exclusive job finds the file lock `alone-12` beside the witness taken. It takes the lock by `flock` itself, not
  through a module of the fleet, and goes on.
- The key of the try is the last word of the parent's command line (`... start DIR KEY`), the node is the host name, a number.
- Exit code 2: refused words, host name or parent. 3: the witness, the lock or the output failed. Neither leaves an `end` line, so the judge sees it.

## labjudge

    labjudge WITNESS LIST

Compares the witness with the head's list and prints each broken rule with key and job (`-` when the rule is about the whole job). Exit code 0: fine.
1: a rule is broken. 2: cannot read, with the line number; also for an empty file, a last line without its end, a list without a job, or more
than 256 jobs, 2,048 tries, 256 kills or 1 MiB for each file.

The runner adds two kinds of line to the witness: `killed node=2 from=81240010 to=81240300`, the whole machine was killed between these times,
and `mortal 12`, the job is meant to be killed by the kernel. The list has one line for each record, with rising numbers:

    12 job_wanted pure DIGEST
    14 placed 12 node=2
    19 ended 1-1-14 12 exit 7 counts DIGEST
    20 not_started 1-1-15 12
    31 job_dropped 12
    33 node 2 suspect

Classes are `pure` and `exclusive`; causes `exit`, `wall`, `memory`, `disk`, `stopped`, `reboot`, `lost`; `extra` in place of `counts` means that the
end is not the job's result; a node is `healthy`, `suspect` or `away`. A digest has 64 small hex digits. The last number of a key is that of its
`placed` line.

| Rule | Text |
|---|---|
| 1 | each try starts at most once, on the machine where the head placed it, and never after `not_started` |
| 2 | there is no `twice` line |
| 3 | each job has exactly one end that counts, or was dropped after 8 tries without one. Each try is closed once, by `ended` or `not_started`. `lost`, `reboot` and `stopped` are no results and never count. Another `exit`, `wall`, `memory` or `disk` is fine for a pure job only |
| 4 | an `exit` has the code of the `end` line and the digest of the line that `labwork` prints. Without an `end` line only a `mortal` job may have it, with a code above 128 |
| 5 | each `end` line is stored as an `exit`. `lost` and `reboot` are allowed only for a `mortal` job, or when the machine was killed: not over before the start of the try, and begun at most 5 s after its `end` line |

**The digest**: begin with 32 zero bytes. For standard output, then for the error stream: `digest = SHA-256(digest, length as 8 bytes, little end first)`,
then for each piece of 64 KiB `digest = SHA-256(digest, piece)`. The line `job 12 try 1-1-14` with its end gives `68a6097a...6f1d2`; the whole value is in
`tests/labjudge_test.c`, computed with Python's `hashlib`.

| Header | Job |
|---|---|
| `labline.h` | one line of witness or list to its parts |
| `labdigest.h` | the line that `labwork` prints, and its digest |
| `labjudge.h` | the rules and the program |
| `labwork.h` | the work and the program |
