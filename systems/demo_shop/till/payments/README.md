# till.payments

Takes each opened payment to the payment service through the queue of `lib/mod/outcall` and says how it ended.

| Phase | Meaning | Next |
|---|---|---|
| NEW | not sent | a tick wants PAY: PAYING |
| PAYING | the one request to pay is in the queue or outside | paid, refused, or DOUBT |
| DOUBT | the end of the call is not known | after 10 ticks a tick wants ASK: ASKING |
| ASKING | a question about the payment is in the queue or outside | paid, refused, or DOUBT |

**The request to pay is sent at most once.** No phase leads back to NEW, and only NEW leads to PAYING. Once the request has gone out, only the question `GET /payments/N` follows, also after a lost answer or a restart. A payment whose request had not gone out before a restart is still sent, once.

**R5.** After 590 seconds a payment ends: `UNKNOWN`, or `REFUSED` with the reason `NOT_SENT` when it was never handed to the queue. A tick ends at most 64, so 512 payments end within 10 minutes. The time counted is the time in which the program runs and gets ticks. Time in which it is off does not count, and a restart does not set the count back. The clock ticks only for a system that asked for it, so while a payment has no end the module asks for the next second with `clock.wake`: when a payment is opened, at each tick and at a start.

The form of the service is invented (`pay.shop.invalid`). To pay: `POST /payments` with `payment=N&cents=C`. To ask: `GET /payments/N`. Only the status counts when the driver outcome is `0`: 200 and 201 map to `OK` (paid), 402 to `REFUSED`, and everything else (also 404) to `BAD_ANSWER` (`DOUBT`). A `PAY` call counts as `NOT_SENT` (`REFUSED`) on `outcall.done` when the outcome is `UNREACHABLE` (driver outcome 1..8 with nothing exchanged) or `LIMITED` with 0 attempts (queue refusal, no driver call), and a `NEW` payment reaching age 590 ends as `REFUSED` with `NOT_SENT` without any driver reply. For a non-zero driver outcome, `AGAIN` (9) or higher, or any non-zero driver outcome with `exchanged` non-zero, maps to `OUTCALL_OUTCOME_UNKNOWN` (which emits `till.payment_unclear` and puts the payment into `DOUBT` on `outcall.done`). When `outcall.go` arrives for a gone or non-waiting payment, `payments_on_outcall_go` emits `outcall.result` with `UNREACHABLE` without sending a request; `payments_on_outcall_done` ignores a gone or non-waiting payment, so it emits no `till.payment_ended`. An `ASK` call with `UNREACHABLE` or `LIMITED` leaves the payment in `DOUBT`.

`payments_clock_probe` tells a host how soon the module needs a tick.
