---
name: pureengine-preflight
description: Run and interpret the PureEngine governance preflight (records, FILE_MAP, change records, fail-closed write-intent gate) before ANY file change in this repository. Use this skill whenever a task in D:\PureEngine is about to create, edit, or delete a file.
---

# PureEngine governance preflight

Single sources of truth (no duplicate copies exist): PROJECT_RULING.md (owner
rulings), CURRENT_STATE.md (live git state + next authorized task + blockers),
FILE_MAP.json (path -> governing documents), CHANGE_RECORDS/ (authorizations),
governance/preflight.ps1 (the gate).

## The loop (binding; enforced by the gate)

1. READ `PROJECT_RULING.md` and `CURRENT_STATE.md`.
2. Look up every file you intend to change in `FILE_MAP.json`. A target with
   `knowledge_status: UNKNOWN` must be documented first (inspect it, raise the
   status, add governing documents).
3. Read the governing documents of each target.
4. Register a change record: copy `CHANGE_RECORDS/TEMPLATE.json` to
   `CHANGE_RECORDS/<id>.json`, fill every field, `status: PROPOSED`.
5. Obtain owner authorization. ONLY the owner sets `status: AUTHORIZED`; cite
   the owner's authorization verbatim in `authorization_ref`.
6. Modify ONLY the record's `target_files`.
7. Verify (`expected_tests`); record results in `post_execution`.
8. Update the same record, `FILE_MAP.json`, and `CURRENT_STATE.md`.

## The gate (run it yourself; the OpenCode plugin runs it for you)

```powershell
# read (always allowed)
powershell -NoProfile -ExecutionPolicy Bypass -File governance\preflight.ps1 -Mode read

# write-intent (fails closed, exit 2) - run BEFORE touching a file
powershell -NoProfile -ExecutionPolicy Bypass -File governance\preflight.ps1 -Mode write-intent -Target <path>
```

Fail-closed reasons: missing records; FILE_MAP.json unparseable; target unmapped or
UNKNOWN; no AUTHORIZED/IN_PROGRESS change record covering the target; empty
authorization_ref; a VERIFIED record without evidence; CURRENT_STATE.md HEAD mismatch;
protected path (assets/hostile_default.txt, Testing/, agent_evidence/, .kilo/).

## Hard rules

- Failed or unexecuted work may never become VERIFIED; failed attempts are kept.
- No commit/stage/push without an explicit owner instruction.
- Protected paths are never written by agents.
- Step 362 stays NOT ACCEPTED / push HOLD until the owner changes it.
