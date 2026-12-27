# channels.picture

Before a post with a picture leaves a channel that has the flag `asks_picture` (256), asks the picture store whether the file was
replaced since a person could see the post in its present form. The gate that waits for the answer is in `chan_sync_base`; the
channel without the flag is not touched. The flag is off by default.

## The way of one question

The moment asked about belongs to the set of picture addresses the post itself uses: the first moment this revision stood with
exactly that set, less one second, as it stood at the last yes. A list that goes back to an earlier set brings that moment back, and
"no address" is a set too. A post remembers four sets, the one at the writing first; every further set takes the writing time, which
may hold more and never less. Nothing after the yes moves the moment. Without a yes, or without a known writing time, nothing is
asked and nothing is sent.

1. `channels.sync` says `channels.picture_wanted` (publication, channel, the moment) and this module wakes the clock.
2. At a tick: one `outcall.want` (service 7, operation 17, one attempt). One question is out at a time.
3. At `outcall.go`: the address must still be under the image base of the owner, `https` on port 443, or nothing leaves. An address
   from a draft never makes this server ask another host. Then `GET` with `Range: bytes=0-0` and `If-Modified-Since`, with no key.
4. Only the status counts: 304 the same; 200 and 206 replaced; 404 and 410 missing; anything else silent.
5. Several pictures are asked one after another. `channels.picture_said` is "the same" only when every one is; the first other
   answer ends the set. The 60 s limits of the gate and its 5 tries count for the whole set.

## Known limits

- A store that lets a file keep an old date hides a replacement.
- A store that never answers 304 makes every post refused.
- An answer larger than the driver takes (65,400 bytes) comes without a status and counts as silent.
  The long error page of a failing store looks the same, so it is asked again, at most five times in all.
- A store that ignores `Range` and sends a smaller file leaves that body in `outcall.answered`; this module never reads it.
- A new file put under an address the post already had is held until a new text or a new yes on a new revision; the way out is
  `edit`, then approve.
- After a change of the image base or of a channel's picture prefix the moment stays the old one, because only the stored address counts.
  A file that the store makes only at the new address is younger, so the post is not sent until `edit` and approve.
- An event that is removed withdraws its posts for good, also when it comes back: nothing is asked and nothing is sent.
- A correction of a post that is online asks nothing: it changes only the text, and the picture online is the one approved then.
- The pictures asked are all those of the post that have an address, also where a channel sends fewer.
