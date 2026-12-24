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
