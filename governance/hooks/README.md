# governance/hooks — manual installation (PE-GOV-001)

`pre-commit` is an in-repo SCRIPT only. This repository intentionally does
**not** set `core.hooksPath` and does not touch global git config — the owner
installs it manually when wanted.

## What it does

For every staged file (`git diff --cached --name-only --diff-filter=ACMR`) it
runs `governance/preflight.ps1 -Mode write-intent -Target <file>` and blocks
the commit (exit 1) if any file fails the gate: no AUTHORIZED/IN_PROGRESS
change record covering it, empty `authorization_ref`, protected path
(`assets/hostile_default.txt`, `Testing/`, `agent_evidence/`, `.kilo/`),
unmapped/UNKNOWN FILE_MAP entry, stale `CURRENT_STATE.md` HEAD, or a VERIFIED
record without evidence.

## Install (per clone)

PowerShell (from the repo root):

```powershell
Copy-Item governance\hooks\pre-commit .git\hooks\pre-commit
# git for Windows runs hooks through its bundled sh; no chmod needed there.
# On Linux/macOS: chmod +x .git/hooks/pre-commit
```

Uninstall:

```powershell
Remove-Item .git\hooks\pre-commit
```

## Verification

```powershell
# with a change record covering governance\preflight.ps1 (e.g. PE-GOV-001) staged:
git add governance/preflight.ps1
git commit -m "probe" --dry-run        # passes the hook

# with an uncovered/protected file staged:
git add Testing/HarnessA.txt           # (hypothetical - Testing/ is protected)
git commit -m "probe" --dry-run        # BLOCKED, exit non-zero
```

## Limits

- A `--no-verify` commit bypasses this hook entirely (git semantics; nothing
  in-repo can prevent it).
- Clones without the manual install step have no commit gate.
- The hook is advisory for tooling that commits outside git's hook path.
