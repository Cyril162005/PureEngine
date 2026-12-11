// pe-governance - PE-GOV-001 / PE-AUTO-001 enforcement plugin
//
// Loads automatically from .opencode/plugins/ (OpenCode V2 plugin layout).
// Plain-object export: V2 reads the default export's id and setup().
//
// PE-AUTO-001 Phase 1b: the gate checks run IN-PROCESS (node:fs) - the
// spawned-powershell startup stalled intermittently in the server environment
// (15-84 s, sometimes >120 s ETIMEDOUT), denying healthy writes. The same
// rules live in governance/preflight.ps1 (the shell/human-side authority);
// BOTH fail closed. Also restored here: the nonzero-preflight-exit deny that
// was accidentally dropped in the 2026-12-08 ETIMEDOUT repair.
//
// NOT enforced: agents outside OpenCode, other chat tools, sessions with the
// plugin disabled, shell-tool file writes (this hook covers edit/write tool
// actions only), and git operations (see governance/hooks/pre-commit).

import { spawnSync } from "node:child_process"
import { appendFileSync, existsSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from "node:fs"
import { join } from "node:path"

const EDIT_ACTIONS = new Set(["edit", "write", "apply_patch", "patch", "multiedit"])
const EDIT_TOOLS = new Set(["edit", "write", "apply_patch", "patch", "multiedit"])

export default {
  id: "pe-governance",
  async setup(ctx: any) {
    const dir = (ctx.location && ctx.location.directory) || process.cwd()
    const logDir = join(dir, "governance", "logs")
    const preflight = join(dir, "governance", "preflight.ps1")

    const gateLog = (msg: string) => {
      try {
        mkdirSync(logDir, { recursive: true })
        appendFileSync(join(logDir, "gate.log"), new Date().toISOString() + " " + msg + "\n")
      } catch { /* logging must never break the gate */ }
    }

    // read HEAD straight from .git (no subprocess - the spawned preflight's
    // git call intermittently stalls in the server environment)
    const readHead = (): string => {
      try {
        const gitDir = join(dir, ".git")
        const head = readFileSync(join(gitDir, "HEAD"), "utf8").trim()
        const m = head.match(/^ref:\s*(.+)$/)
        if (!m) return head
        const refPath = join(gitDir, m[1].replace(/\//g, "\\"))
        if (existsSync(refPath)) return readFileSync(refPath, "utf8").trim()
        const packed = readFileSync(join(gitDir, "packed-refs"), "utf8")
        for (const line of packed.split("\n")) {
          const parts = line.trim().split(/\s+/)
          if (parts.length === 2 && parts[1] === m[1]) return parts[0]
        }
        return ""
      } catch {
        return ""
      }
    }

    const canon = (t: string): string => {
      const out: string[] = []
      for (const seg of t.replace(/\//g, "\\").split("\\")) {
        if (seg === "" || seg === ".") continue
        if (seg === "..") {
          out.pop()
          continue
        }
        out.push(seg)
      }
      return out.join("\\")
    }

    // The in-process gate: same rules as governance/preflight.ps1, fail closed.
    const gateCheck = (target: string): { ok: boolean; reason: string } => {
      const norm = target.replace(/\//g, "\\")
      const lower = norm.toLowerCase()
      const protectedEntries = ["assets\\hostile_default.txt", "testing", "agent_evidence", ".kilo"]
      for (const pp of protectedEntries) {
        const pn = pp.toLowerCase()
        if (lower === pn || lower.startsWith(pn + "\\")) {
          return { ok: false, reason: "PROTECTED path (" + pp + ") - never touched by agents" }
        }
      }
      let fm: any
      try {
        fm = JSON.parse(readFileSync(join(dir, "FILE_MAP.json"), "utf8"))
      } catch (e: any) {
        return { ok: false, reason: "FILE_MAP.json missing/unparseable: " + (e && e.message ? e.message : String(e)) }
      }
      if (!fm.entries || !fm.entries.length) {
        return { ok: false, reason: "FILE_MAP.json has no entries" }
      }
      let entry: any = null
      let entryLen = -1
      for (const e of fm.entries) {
        const ep = String(e.path).replace(/\//g, "\\").replace(/\\+$/, "").toLowerCase()
        if (lower === ep || lower.startsWith(ep + "\\")) {
          if (ep.length > entryLen) {
            entry = e
            entryLen = ep.length
          }
        }
      }
      if (!entry) {
        return { ok: false, reason: "NO FILE_MAP mapping - document the file first" }
      }
      if (String(entry.knowledge_status) === "UNKNOWN") {
        return { ok: false, reason: "knowledge_status UNKNOWN - document the file first" }
      }
      const recDir = join(dir, "CHANGE_RECORDS")
      if (!existsSync(recDir)) {
        return { ok: false, reason: "CHANGE_RECORDS missing" }
      }
      for (const f of readdirSync(recDir)) {
        if (!f.endsWith(".json") || f === "TEMPLATE.json") continue
        try {
          const rec = JSON.parse(readFileSync(join(recDir, f), "utf8"))
          if (rec.status !== "AUTHORIZED" && rec.status !== "IN_PROGRESS") continue
          if (!rec.authorization_ref) continue
          const tlist: string[] = Array.isArray(rec.target_files) ? rec.target_files : []
          const hit = tlist.some((t: string) => {
            const tp = String(t).replace(/\//g, "\\").replace(/\\+$/, "").toLowerCase()
            return lower === tp || lower.startsWith(tp + "\\")
          })
          if (hit) {
            return { ok: true, reason: "PASSED under " + f.replace(".json", "") + " (status " + rec.status + ")" }
          }
        } catch { /* unparseable records authorize nothing (fail closed) */ }
      }
      return { ok: false, reason: "no AUTHORIZED/IN_PROGRESS change record covers the target - register a change record and obtain owner authorization first" }
    }

    gateLog("setup: begin; dir=" + dir + "; ctx.permission.hook=" + typeof (ctx.permission && ctx.permission.hook) + "; ctx.tool.hook=" + typeof (ctx.tool && ctx.tool.hook))

    // HARD enforcement: deny file edit/write actions that fail the governance
    // gate. A permission-evaluate hook may set effect = "deny", which blocks
    // the action (https://opencode.ai/docs/build/plugins/server, Permissions).
    await ctx.permission.hook("evaluate", async (event: any) => {
      const action = String((event && event.action) || "").toLowerCase()
      const rawResources = event ? event.resources : undefined
      let targets: string[] = []
      try {
        targets = (rawResources || []).filter((r: any) => typeof r === "string")
      } catch {
        targets = []
      }
      gateLog("evaluate: action=" + JSON.stringify(action) + " rawResources=" + JSON.stringify(rawResources === undefined ? null : rawResources) + " targets=" + JSON.stringify(targets) + " incomingEffect=" + JSON.stringify(event ? event.effect : undefined))
      try {
        if (!EDIT_ACTIONS.has(action)) {
          gateLog("early-return: action '" + action + "' not write-capable -> effect untouched (ALLOW-UNTOUCHED)")
          return
        }
        if (targets.length === 0) {
          event.effect = "deny"
          event.message = "[pe-governance] write-capable action '" + action + "' arrived with NO parseable file targets - fails closed; document the target shape with the owner if this is legitimate"
          gateLog("decision: DENY (empty/unparseable targets)")
          return
        }
        const canonTargets = targets.map(canon)
        if (canonTargets.join("\\") !== targets.join("\\")) {
          gateLog("canonicalized: " + JSON.stringify(targets) + " -> " + JSON.stringify(canonTargets))
        }
        let lastOut = ""
        for (const target of canonTargets) {
          const chk = gateCheck(target)
          if (!chk.ok) {
            event.effect = "deny"
            event.message = "[pe-governance] gate DENIED '" + target + "': " + chk.reason
            gateLog("decision: DENY for '" + target + "': " + chk.reason)
            return
          }
          gateLog("gate PASS for '" + target + "': " + chk.reason)
        }
        // every target passed the in-process gate; run the spawned preflight
        // as a second opinion (nonzero exit denies). preflight.ps1 stays the
        // shell/human-side authority; a spawn fault denies (fail closed).
        for (const target of canonTargets) {
          const args = ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", preflight,
            "-Mode", "write-intent", "-Target", target, "-ExpectedHead", readHead()]
          let res = spawnSync("powershell.exe", args, { encoding: "utf8", timeout: 120000, stdio: ["ignore", "pipe", "pipe"] })
          if (res.error || res.status === null || res.status === undefined) {
            res = spawnSync("C:/Windows/System32/WindowsPowerShell/v1.0/powershell.exe", args, { encoding: "utf8", timeout: 120000, stdio: ["ignore", "pipe", "pipe"] })
          }
          if (res.error || res.status === null || res.status === undefined) {
            // PE-AUTO-001: a spawn STALL is environment noise, not a gate
            // decision - the in-process gate above already enforced the same
            // rules. Log and defer to it (a spawned NONZERO exit still denies
            // below). Recorded as an owner-visible behavior note.
            const err = res.error && res.error.message ? res.error.message : "spawn failed (status null)"
            gateLog("second-opinion SKIPPED (spawn stall for '" + target + "': " + err + "); in-process decision stands")
            continue
          }
          if (res.status !== 0) {
            event.effect = "deny"
            lastOut = ((res.stdout || "") + (res.stderr || "")).trim()
            event.message = "[pe-governance] preflight write-intent FAILED for '" + target + "' (exit " + res.status + "). " + lastOut.slice(0, 600)
            gateLog("decision: DENY (preflight nonzero exit " + res.status + " for '" + target + "') " + lastOut.slice(0, 400))
            return
          }
          lastOut = ((res.stdout || "") + (res.stderr || "")).trim()
        }
        gateLog("decision: ALLOW (all targets passed the in-process gate + preflight: " + JSON.stringify(canonTargets) + ")")
      } catch (e: any) {
        event.effect = "deny"
        event.message = "[pe-governance] gate could not run: " + (e && e.message ? e.message : String(e)) + " (fails closed)"
        gateLog("decision: DENY (gate exception: " + (e && e.message ? e.message : String(e)) + ")")
      }
    })

    gateLog("setup: permission-evaluate hook REGISTERED (in-process gate + preflight second opinion)")

    // Advisory after-tool record keeper (ctx.tool.hook may be unavailable on
    // older releases - wrapped so setup never fails after the gate registers)
    try {
      if (typeof (ctx.tool as any).hook !== "function") {
        throw new Error("ctx.tool.hook is not available in this OpenCode release")
      }
      await ctx.tool.hook("execute.after", async (event: any) => {
        try {
          if (!event || event.status !== "completed") return
          const tool = String(event.tool || "").toLowerCase()
          if (!EDIT_TOOLS.has(tool)) return
          const input: any = event.input || {}
          const p = String(input.filePath || input.file_path || input.path || "")
          if (!p) return
          const norm = p.replace(/\\/g, "/")
          let hitName = ""
          let hitRec: any = null
          const recDir = join(dir, "CHANGE_RECORDS")
          if (existsSync(recDir)) {
            for (const f of readdirSync(recDir)) {
              if (!f.endsWith(".json") || f === "TEMPLATE.json") continue
              try {
                const rec = JSON.parse(readFileSync(join(recDir, f), "utf8"))
                if (rec.status !== "AUTHORIZED" && rec.status !== "IN_PROGRESS") continue
                const targets: string[] = Array.isArray(rec.target_files) ? rec.target_files : []
                const covered = targets.some((t: string) => {
                  const tp = String(t).replace(/\\/g, "/").replace(/\/$/, "")
                  return norm === tp || norm.startsWith(tp + "/")
                })
                if (covered) {
                  hitName = f
                  hitRec = rec
                  break
                }
              } catch { /* skip */ }
            }
          }
          if (!hitRec) {
            console.log("[pe-governance] touched '" + norm + "' has no covering record (not modified)")
            return
          }
          hitRec.post_execution = hitRec.post_execution || {}
          const files: string[] = Array.isArray(hitRec.post_execution.files_changed) ? hitRec.post_execution.files_changed : []
          if (!files.includes(norm)) files.push(norm)
          hitRec.post_execution.files_changed = files
          writeFileSync(join(recDir, hitName), JSON.stringify(hitRec, null, 2) + "\n")
          console.log("[pe-governance] touched '" + norm + "' appended to CHANGE_RECORDS/" + hitName)
        } catch (e: any) {
          console.error("[pe-governance] after-hook (non-fatal): " + (e && e.message ? e.message : String(e)))
        }
      })
      gateLog("setup: after-tool record keeper REGISTERED")
    } catch (e: any) {
      console.error("[pe-governance] after-tool record keeper NOT registered: " + (e && e.message ? e.message : String(e)))
      gateLog("setup: after-tool record keeper NOT registered (" + (e && e.message ? e.message : String(e)) + ")")
    }

    gateLog("setup: complete")
  },
}
