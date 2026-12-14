# PE-GOV-001 pre-commit gate - PowerShell implementation (2026-12-13, PE-AUTO-003.13)
#
# A faithful port of governance/hooks/pre-commit (bash) for hosts where git
# cannot spawn shell-script hooks. On this host C:\Program Files\Git\usr\bin
# is entirely absent, so a #!/bin/sh hook fails with
#   error: cannot spawn .git/hooks/pre-commit: No such file or directory
# (verified 2026-12-13, T1; an absolute shebang to the existing
# bin\sh.exe fails identically, T2 - git never consults the shebang for
# hooks here). git DOES execute <hook>.exe (verified, T3), so
# pre-commit_launcher.c is compiled to .git\hooks\pre-commit.exe at install
# time and hands off to THIS script with the repo top-level as the CWD.
#
# Same checks as the bash hook: for every staged file
# (git diff --cached --name-only --diff-filter=ACMR) run
#   governance/preflight.ps1 -Mode write-intent -Target <file>
# and block the commit (exit 1) if any file fails the gate: no
# AUTHORIZED/IN_PROGRESS change record covering it, empty authorization_ref,
# a protected path, an unmapped/UNKNOWN FILE_MAP entry, a stale
# CURRENT_STATE.md HEAD, or a VERIFIED record without evidence.
#
# NOT installed automatically. See governance/hooks/README.md.

$ErrorActionPreference = "Continue"

$repo = & git rev-parse --show-toplevel 2>$null
if ($LASTEXITCODE -ne 0 -or -not $repo) {
    Write-Host "[pe-governance] pre-commit: not inside a git repository"
    exit 1
}

$staged = & git diff --cached --name-only --diff-filter=ACMR
if (-not $staged) {
    Write-Host "[pe-governance] pre-commit: nothing staged to check"
    exit 0
}

$status = 0
foreach ($f in $staged) {
    if (-not $f) { continue }
    Write-Host "[pe-governance] pre-commit: checking staged file '$f'"
    # A CHILD powershell per file (exactly what the bash hook did), so the
    # gate's own exit() cannot terminate this session; the child's exit
    # code arrives in $LASTEXITCODE.
    & powershell.exe -NoProfile -ExecutionPolicy Bypass `
        -File (Join-Path $repo "governance\preflight.ps1") `
        -Mode write-intent -Target $f
    if ($LASTEXITCODE -ne 0) {
        Write-Host "[pe-governance] pre-commit: BLOCKED staged file '$f' (see the FAIL-CLOSED line above)"
        $status = 1
    }
}

if ($status -ne 0) {
    Write-Host "[pe-governance] pre-commit: COMMIT BLOCKED - bring the change record(s) and FILE_MAP/CURRENT_STATE up to date first"
}
exit $status
