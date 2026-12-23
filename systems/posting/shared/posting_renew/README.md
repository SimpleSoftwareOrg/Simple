# posting_renew

The words for an access token that could not be fetched, and the step that puts it right. The alert `refresh_failed` takes both
from here. No state, no events, no dependencies.

`posting_renew_reason(key_missing, http_status)` turns the answer of the token host into a reason. `posting_renew_word(reason)`
and `posting_renew_step(reason)` give the sentence and the step.

| Answer | Reason | Word | Step |
|---|---:|---|---|
| a key is not in the key book | 1 | a key is missing: the client id, the client secret or the refresh token | put all three in place |
| 401 (`invalid_client`, `unauthorized_client`) | 2 | the client id or the client secret was refused, or the refresh token belongs to another client id | put the three keys of one sign-in in place |
| 400 (`invalid_grant`), 403 | 3 | the refresh token was refused: it has run out or was taken back | sign in at the platform again and put the new refresh token in place |
| anything else | 0 | the platform gave no access token | check the three keys |

The reason comes from the status alone, never from the text of the answer, so no part of an answer reaches a person.
Any other reason number gives the words of 0.
