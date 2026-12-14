/* PE-GOV-001 pre-commit launcher (2026-12-13, PE-AUTO-003.13)
 *
 * WHY THIS EXISTS: git on this host cannot spawn shell-script hooks -
 * C:\Program Files\Git\usr\bin is entirely absent, so a #!/bin/sh hook
 * fails with "error: cannot spawn .git/hooks/pre-commit: No such file or
 * directory" (verified 2026-12-13, T1; an absolute shebang to the existing
 * bin\sh.exe fails identically, T2 - git never consults the shebang for
 * hooks here). git DOES execute <hook>.exe (verified, T3): Git for Windows
 * resolves the .exe variant of the hook name and CreateProcess runs it.
 *
 * WHAT IT DOES: compile this file to .git\hooks\pre-commit.exe (see
 * governance/hooks/README.md for the one-line install command). git then
 * runs this launcher as the pre-commit hook with the repo top-level as the
 * CWD; the launcher hands the commit gate to the PowerShell implementation
 * (governance\hooks\pre-commit.ps1) and forwards its exit code.
 *
 * FAIL-CLOSED: if PowerShell cannot be launched, the commit is blocked
 * (exit 1) - a gate that cannot run must not silently pass.
 *
 * No bash, no global git config change, no --no-verify anywhere.
 */

#include <errno.h>
#include <stdio.h>
#include <process.h>

int main(void)
{
    const char *script = "governance\\hooks\\pre-commit.ps1";

    /* Absolute path: the hook process inherits git's environment, and on
     * this host the hook's PATH did not resolve bare "powershell.exe"
     * (observed 2026-12-13: _spawnl failed with errno 2 and the commit was
     * blocked - the fail-closed path working as designed). System32's
     * WindowsPowerShell directory exists on every Windows install. */
    const char *ps = "C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";

    /* git runs hooks with the repo top-level as the CWD, so the relative
     * script path resolves; if it does not, _spawnl fails and we block. */
    int rc = (int)_spawnl(_P_WAIT, ps, "powershell.exe",
                          "-NoProfile", "-ExecutionPolicy", "Bypass",
                          "-File", script, (char *)NULL);
    if (rc == -1) {
        fprintf(stderr,
                "[pe-governance] pre-commit: cannot launch %s (errno %d) - COMMIT BLOCKED (fail-closed)\n",
                script, errno);
        return 1;
    }
    return rc;
}
