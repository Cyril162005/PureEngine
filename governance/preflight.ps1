# governance/preflight.ps1 - PE-GOV-001 (2026-12-05)
# Governance gate for PureEngine agents. No new dependencies (PowerShell 5.1+, git).
#
# Usage:
#   powershell -File governance\preflight.ps1 -Mode read
#       Always allowed. Verifies the record inventory + CURRENT_STATE/HEAD match.
#   powershell -File governance\preflight.ps1 -Mode write-intent -Target <path> [-Record <id>]
#       FAILS CLOSED (exit 2) unless every check passes.
#
# Exit codes: 0 = pass, 2 = fail-closed, 3 = usage/environment error.
#
# Checks (write-intent):
#   1. Required records exist: PROJECT_RULING.md, CURRENT_STATE.md, FILE_MAP.json,
#      CHANGE_RECORDS/TEMPLATE.json
#   2. FILE_MAP.json parses as JSON
#   3. Target has a FILE_MAP mapping; knowledge_status UNKNOWN -> FAIL "document the file first"
#   4. A change record CHANGE_RECORDS\<id>.json exists, status AUTHORIZED or IN_PROGRESS,
#      with a non-empty authorization_ref
#   5. The target is inside the record's target_files
#   6. Completed (VERIFIED) records carry verification evidence (post_execution filled)
#   7. CURRENT_STATE.md recorded HEAD matches git rev-parse HEAD
#   8. Protected paths always fail: assets/hostile_default.txt, Testing/, agent_evidence/
param(
    [Parameter(Mandatory = $false)][string]$Mode = "read",
    [Parameter(Mandatory = $false)][string]$Target = "",
    [Parameter(Mandatory = $false)][string]$Record = "",
    [Parameter(Mandatory = $false)][string]$ExpectedHead = ""
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo
$exitFail = 2
function Fail([string]$msg) {
    Write-Output ("PREFLIGHT FAIL-CLOSED: " + $msg)
    exit $exitFail
}
function Info([string]$msg) { Write-Output ("[preflight] " + $msg) }

# ---- check 0: required records (both modes) --------------------------------
$required = @("PROJECT_RULING.md", "CURRENT_STATE.md", "FILE_MAP.json",
              (Join-Path "CHANGE_RECORDS" "TEMPLATE.json"))
foreach ($r in $required) {
    if (-not (Test-Path (Join-Path $repo $r))) {
        Fail "required record missing: $r (governance foundation is incomplete; document it before any change)"
    }
}

# ---- check 7 (both modes): CURRENT_STATE HEAD matches git ------------------
$statePath = Join-Path $repo "CURRENT_STATE.md"
$stateText = Get-Content $statePath -Raw
$gitHead = ""
if (-not [string]::IsNullOrWhiteSpace($ExpectedHead)) {
    $gitHead = $ExpectedHead.Trim()
} else {
    try { $gitHead = (git --no-optional-locks rev-parse HEAD).Trim() } catch { Fail "git rev-parse HEAD failed: $($_.Exception.Message)" }
}
$headMatch = [regex]::Match($stateText, "\*\*HEAD\*\*: \`"([0-9a-f]{40})\`"")
if (-not $headMatch.Success) { $headMatch = [regex]::Match($stateText, "\*\*HEAD\*\*: ``([0-9a-f]{40})``") }
if (-not $headMatch.Success) { $headMatch = [regex]::Match($stateText, "([0-9a-f]{40})") }
if (-not $headMatch.Success) { Fail "CURRENT_STATE.md does not record a HEAD hash" }
if ($headMatch.Groups[1].Value -ne $gitHead) {
    # PE-AUTO-001 fix: updating CURRENT_STATE.md itself is HOW staleness is
    # fixed - waive the check for that one target (write-intent only). Every
    # other target stays blocked until the pointer is refreshed.
    if ($Mode -eq "write-intent" -and ($Target -replace "/", "") -eq "CURRENT_STATE.md") {
        Info ("CURRENT_STATE.md HEAD is stale (" + $headMatch.Groups[1].Value + " vs git " + $gitHead + ") - allowed: this write IS the pointer refresh")
    } else {
        Fail ("CURRENT_STATE.md HEAD " + $headMatch.Groups[1].Value + " does not match git HEAD " + $gitHead +
              " - update CURRENT_STATE.md first (the state pointer is stale)")
    }
}

# ---- check 2: FILE_MAP parses ----------------------------------------------
$fileMapPath = Join-Path $repo "FILE_MAP.json"
try {
    $fileMap = Get-Content $fileMapPath -Raw | ConvertFrom-Json
} catch {
    Fail "FILE_MAP.json does not parse as JSON: $($_.Exception.Message)"
}
if (-not $fileMap.entries) { Fail "FILE_MAP.json has no entries array" }

# PE-AUTO-001 STEP 1a: per-invocation debug trace (hook vs shell environment)
try {
    $logDir = Join-Path $repo "governance\logs"
    if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Path $logDir -Force | Out-Null }
    $dbg = "preflight: mode=$Mode target=[$Target] entries=$($fileMap.entries.Count) cwd=$(Get-Location) ps=$($PSVersionTable.PSVersion) pid=$PID"
    Add-Content -Path (Join-Path $logDir "preflight_debug.log") -Value ((Get-Date -Format o) + " " + $dbg)
} catch { }

if ($Mode -eq "read") {
    Info ("read mode: records OK; HEAD match OK (" + $gitHead + ")")
    Info ("FILE_MAP entries: " + $fileMap.entries.Count)
    $recs = @(Get-ChildItem (Join-Path $repo "CHANGE_RECORDS") -Filter "*.json" -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -ne "TEMPLATE.json" })
    Info ("change records registered: " + ($recs | ForEach-Object { $_.BaseName }) -join ", ")
    Info "read preflight PASSED (exit 0)"
    exit 0
}

if ($Mode -ne "write-intent") {
    Write-Output "usage: -Mode read | write-intent -Target <path> [-Record <id>]"
    exit 3
}

# ============================ write-intent mode =============================
if ([string]::IsNullOrWhiteSpace($Target)) { Fail "write-intent requires -Target <path>" }
$target = ($Target -replace "/", "\")
if ($target.StartsWith(".\")) { $target = $target.Substring(2) }
$target = $target.TrimStart("\")
if ($target -notmatch "\.(ps1|json|md|txt|ts|js|h|cpp|c|py)$|^[A-Za-z0-9_.-]+$") {
    # keep raw; path shape is not policed beyond existence checks below
}

# ---- check 8: protected paths (absolute fail) ------------------------------
$protected = @("assets\hostile_default.txt", "Testing", "agent_evidence", ".kilo")
foreach ($p in $protected) {
    $full = (Resolve-Path (Join-Path $repo $target) -ErrorAction SilentlyContinue)
    if ($full -and $full.Path -like (Join-Path $repo ($p + "*"))) {
        Fail "target '$target' is a PROTECTED path ('$p') - never touched by agents (owner-only)"
    }
    if ($target -eq $p -or $target.StartsWith($p + "\")) {
        Fail "target '$target' is a PROTECTED path ('$p') - never touched by agents (owner-only)"
    }
}

# ---- check 3: FILE_MAP mapping / UNKNOWN -----------------------------------
$entry = $null
foreach ($e in $fileMap.entries) {
    $ep = ($e.path -replace "/", "\").TrimEnd("\")
    if ($target -eq $ep -or $target.StartsWith($ep + "\")) {
        if ($null -eq $entry -or $ep.Length -gt ($entry.path -replace "/", "\").Length) { $entry = $e }
    }
}
if ($null -eq $entry) {
    try { Add-Content -Path (Join-Path $logDir "preflight_debug.log") -Value ((Get-Date -Format o) + " preflight: lookup RESULT: NO MATCH for [$target]") } catch { }
    Fail "target '$target' has NO FILE_MAP mapping - document the file first (add a FILE_MAP.json entry with governing_documents before any change)"
}
try { Add-Content -Path (Join-Path $logDir "preflight_debug.log") -Value ((Get-Date -Format o) + " preflight: lookup RESULT: matched [$($entry.path)] status=[$($entry.knowledge_status)]") } catch { }
if ($entry.knowledge_status -eq "UNKNOWN") {
    Fail ("target '$target' is knowledge_status UNKNOWN in FILE_MAP (governing docs: " +
          ($entry.governing_documents -join "; ") + ") - document the file first (inspect it and raise the status before any change)")
}

# ---- check 4+5: change record exists, AUTHORIZED/IN_PROGRESS, target listed -
$recDir = Join-Path $repo "CHANGE_RECORDS"
if ([string]::IsNullOrWhiteSpace($Record)) {
    # find any AUTHORIZED/IN_PROGRESS record that covers the target
    $candidates = @(Get-ChildItem $recDir -Filter "*.json" -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -ne "TEMPLATE.json" })
    foreach ($c in $candidates) {
        try { $rec = Get-Content $c.FullName -Raw | ConvertFrom-Json } catch { continue }
        if ($rec.status -in @("AUTHORIZED", "IN_PROGRESS")) {
            $covers = $false
            foreach ($t in @($rec.target_files)) {
                $tp = ($t -replace "/", "\").TrimEnd("\")
                if ($target -eq $tp -or $target.StartsWith($tp + "\")) { $covers = $true; break }
            }
            if ($covers) { $Record = $c.BaseName; break }
        }
    }
}
if ([string]::IsNullOrWhiteSpace($Record)) {
    Fail "no change record with status AUTHORIZED or IN_PROGRESS covers target '$target' - register a change record and obtain owner authorization first (only the owner sets AUTHORIZED)"
}
$recPath = Join-Path $recDir ($Record + ".json")
if (-not (Test-Path $recPath)) { Fail "change record '$Record' not found at $recPath" }
try { $rec = Get-Content $recPath -Raw | ConvertFrom-Json } catch { Fail "change record '$Record' does not parse as JSON: $($_.Exception.Message)" }
if ($rec.status -notin @("AUTHORIZED", "IN_PROGRESS")) {
    Fail ("change record '$Record' has status '" + $rec.status + "' - write-intent requires AUTHORIZED or IN_PROGRESS")
}
if ([string]::IsNullOrWhiteSpace($rec.authorization_ref)) {
    Fail "change record '$Record' has an empty authorization_ref - owner authorization must be cited verbatim"
}
$covers = $false
foreach ($t in @($rec.target_files)) {
    $tp = ($t -replace "/", "\").TrimEnd("\")
    if ($target -eq $tp -or $target.StartsWith($tp + "\")) { $covers = $true; break }
}
if (-not $covers) {
    Fail ("target '$target' is NOT inside change record '$Record' target_files [" +
          ($rec.target_files -join ", ") + "] - widen the record via the owner first")
}

# ---- check 6: completed records carry verification evidence ----------------
foreach ($c in (Get-ChildItem $recDir -Filter "*.json" -ErrorAction SilentlyContinue)) {
    if ($c.Name -eq "TEMPLATE.json") { continue }
    try { $r2 = Get-Content $c.FullName -Raw | ConvertFrom-Json } catch { continue }
    if ($r2.status -eq "VERIFIED") {
        $pe = $r2.post_execution
        if ($null -eq $pe -or
            (@($pe.verification_commands).Count -eq 0) -or
            (@($pe.results).Count -eq 0) -or
            [string]::IsNullOrWhiteSpace([string]$pe.git_checkpoint)) {
            Fail ("completed record '" + $c.BaseName + "' is VERIFIED without verification evidence (post_execution.verification_commands/results/git_checkpoint must be filled) - fix the record")
        }
        if ($pe.final_status -notin @("VERIFIED", "IN_PROGRESS")) {
            Fail ("completed record '" + $c.BaseName + "' is VERIFIED but final_status is '" + $pe.final_status + "' - failed or unexecuted work may never become VERIFIED")
        }
    }
}

Info ("write-intent PASSED for '$target' under change record '$Record' (status " + $rec.status + ")")
Info ("FILE_MAP entry: " + $entry.path + " [" + $entry.knowledge_status + "]; governing docs: " + ($entry.governing_documents -join "; "))
Info ("HEAD match OK: " + $gitHead)
exit 0
