# governance/hooks - manual installation (PE-GOV-001)

The pre-commit gate is an in-repo set of SCRIPTS/SOURCE only. This repository
intentionally does **not** set `core.hooksPath` and does not touch global git
config - the owner installs it manually when wanted.

## What it does

For every staged file (`git diff --cached --name-only --diff-filter=ACMR`) it
runs `governance/preflight.ps1 -Mode write-intent -Target <file>` and blocks
the commit (exit 1) if any file fails the gate: no AUTHORIZED/IN_PROGRESS
change record covering it, empty `authorization_ref`, protected path
(`assets/hostile_default.txt`, `Testing/`, `agent_evidence/`, `.kilo/`),
unmapped/UNKNOWN FILE_MAP entry, stale `CURRENT_STATE.md` HEAD, or a VERIFIED
record without evidence.

## The two implementations

- `pre-commit` (bash) - the original. Use on any host whose git spawns
  shell-script hooks (a full Git for Windows install, Linux, macOS).
- `pre-commit.ps1` + `pre-commit_launcher.c` (PowerShell, PE-AUTO-003.13,
  2026-12-13) - for hosts where git cannot spawn shell-script hooks.

The measured reason this host needs the PowerShell form (T1-T3, full output
in CHANGE_RECORDS/PE-AUTO-003.13.json): `usr\bin` is absent from this
partial Git install, so a `#!/bin/sh` hook fails with "cannot spawn" (T1)
and an absolute shebang to the existing `bin\sh.exe` fails identically (T2)
- git never consults the shebang for hooks here - while git DOES execute
`pre-commit.exe` (T3). The same missing `usr\bin` is why `git submodule`
fails on this host (see docs/mission_handoff_PE-AUTO-003_2026-12-13.md).

## Install (per clone, this host)

PowerShell (from the repo root, MSVC environment) - compile the launcher to
the hook name git actually executes:

```powershell
cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 && cl /nologo /O2 /Fe:D:\PureEngine\.git\hooks\pre-commit.exe /Fo:%TEMP%\ governance\hooks\pre-commit_launcher.c'
```

The launcher runs `governance\hooks\pre-commit.ps1` with the repo top-level
as the CWD and FAILS CLOSED (blocks the commit) if PowerShell or the script
cannot be launched. On Linux/macOS or a full Git for Windows install, use
the bash form instead:

```powershell
Copy-Item governance\hooks\pre-commit .git\hooks\pre-commit
# On Linux/macOS: chmod +x .git/hooks/pre-commit
```

Uninstall (both forms):

```powershell
Remove-Item .git\hooks\pre-commit, .git\hooks\pre-commit.exe -ErrorAction SilentlyContinue
```

## Verification

Both directions were measured on 2026-12-13 in the main repo on a temporary
branch (deleted afterwards): a covered file passed through the gate (exit 0)
and an unmapped file was BLOCKED (exit 1); the launcher's fail-closed path
was observed live. Full quoted output: CHANGE_RECORDS/PE-AUTO-003.13.json.

## Limits

- A `--no-verify` commit bypasses this hook entirely (git semantics; nothing
  in-repo can prevent it).
- Clones without the manual install step have no commit gate.
- The hook is advisory for tooling that commits outside git's hook path.
- The launcher resolves `governance\hooks\pre-commit.ps1` relative to the
  CWD (git runs hooks from the repo top-level); run from anywhere else it
  fails closed.
