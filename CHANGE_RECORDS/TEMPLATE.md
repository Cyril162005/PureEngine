# Change Record Template (human-readable twin of TEMPLATE.json)

Copy both files when registering a change: `CHANGE_RECORDS/<id>.json` (machine,
consumed by `governance/preflight.ps1`) and optionally `CHANGE_RECORDS/<id>.md`
(human summary). The JSON is authoritative; the `.md` must never contradict it.

## Field contract

| Field | Rule |
|---|---|
| `id` | Unique, one record per change; failed attempts keep their id, never reused |
| `date_opened` / `date_closed` | From the system clock; `date_closed` null until terminal state |
| `agent` | Session name of the registering agent |
| `objective` | One sentence |
| `authorization_ref` | VERBATIM owner citation (prompt name + section). **Null until the owner authorizes. Only the owner sets `status: AUTHORIZED`; an agent may not self-authorize.** |
| `target_files` | Exact repo-relative paths; the preflight blocks any write outside this list |
| `governing_documents` | FILE_MAP entries + line anchors for each target (from FILE_MAP.json) |
| `existing_behaviour` / `intended_behaviour` | With file:line evidence; the compatibility-law check reads these |
| `dependencies` | Engine/test/asset dependencies affected |
| `compatibility_risks` | Each risk against accepted interfaces, frozen contracts, or the 2026-12-02 compatibility law (PROJECT_RULING.md). `NONE` only with reasoning |
| `expected_tests` | Exact ctest targets/commands that must pass |
| `rollback` | Exact revert commands (pathspec checkout / revert commit). Never reset/amend (Step 287) |
| `status` | See the state machine below |

## State machine

```
PROPOSED -> AUDITING -> AWAITING_OWNER -> AUTHORIZED -> IN_PROGRESS -> VERIFICATION -> VERIFIED
                                                                                        FAILED
Any state -> DEFERRED / REJECTED / SUPERSEDED (kept, never erased)
```

- `FAILED` and `SUPERSEDED` records are permanent history.
- `VERIFIED` requires a **non-empty** `post_execution` block: `files_changed`,
  `verification_commands`, `results` (with exit codes), `failures` (empty only if
  nothing failed), `git_checkpoint` (HEAD hash), `remaining_risks`, `final_status`.
- **Failed or unexecuted work may never become VERIFIED.**

## The agent loop (enforced by governance/preflight.ps1 write-intent)

READ PROJECT_RULING.md + CURRENT_STATE.md -> look up each target in
FILE_MAP.json -> read its governing docs (if the target is UNKNOWN, document it
first) -> register a change record -> owner authorizes -> modify only the listed
files -> verify -> update the same record, FILE_MAP.json, CURRENT_STATE.md ->
the next agent starts by reading these.
