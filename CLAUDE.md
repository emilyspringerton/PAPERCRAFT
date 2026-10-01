# PAPERCRAFT

## Mission

**"Minecraft meets GTA3, plus Skate2."** A single-node persistent, online-only RPG set in the
TRAPX universe — real open-world city traversal (GTA3), real trick/movement identity where the
city itself is the skatepark (Skate2), and a real, hand-built (non-voxel) destructible-geometry
layer, R6-Siege-style, standing in for "Minecraft" in the pitch above (the creative/destructible
sandbox *feel*, not literal voxels — see `NORTHSTAR.md`'s own "Not voxels" section). Built by
iterating SHANKPIT's own C/SDL2 lineage forward, explicitly not GoblinFoxDragon/DragonsNShit's
voxel engine.

**Real, phased plan — see `NORTHSTAR.md` before writing any gameplay code.** Full founder-quote
provenance, the real technical decisions already settled (not voxels, single-node persistent,
online-only, mods-first PARENA), and the real relationship to `WEAKNIGHT_BEDROCK_RACERS`/
`skateboard`/`SHANKPIT`/`ECOWAR`/`PARENA`/`IDUNA` are all there — this file doesn't repeat it.

## Status

**Corrected (SAGA audit, 2026-09-07): this line was stale.** Real, live `apps/server`/`apps/client`
C (~3500 lines) exists now — a full progression/talent/persistence/paper-engine/weapon system and
14+ real PARENA mods (weapon switching, item drops, and more under
`PARENA/stdlib/papercraft/*.prn`). `NORTHSTAR.md` is the accurate, up-to-date source of truth for
current status — read that, not this line, for what's actually built. `SHANKPIT_CONSTRUCT.txt`
(this repo, root) remains the real reference snapshot `NORTHSTAR.md`'s own citations point into.

## Mods first, everything

Default assumption for any new mechanic: **it's a PARENA mod until proven otherwise.** Follow the
exact real ABI `ECOWAR/docs/ARENA_API.md` already documents and `WEAKNIGHT_BEDROCK_RACERS`
already proved outside ECOWAR (`racer/bike-gear-mod.prn`) — a module under
`PARENA/stdlib/papercraft/*.prn`, compiled via the real `parena build` CLI into a committed `.c`
file (`packages/simulation/`), called by name from host C.

**Mod-boundary evolution (2026-08-30, founder real-time: "evolve the mod boundary")**: every mod
before this date was real I32-only scalar decision logic, with host C owning everything VS0
couldn't do yet (float physics, structs/arrays crossing the boundary) — that's still the default
for a genuinely simple decision (see `:level`/`:phone`/`:item_drop`/etc. in
`packages/simulation/BUILD.bazel`). `:editor` (`PARENA/stdlib/editor/{buffer,document,registry}.prn`
+ `papercraft/note_version_mod.prn`) is the real, first mod to cross that boundary with structs
and `String`s directly — a real document/version-management mod needs a `Buffer`'s own text, not
just an I32 verdict. This needed `packages/simulation/parena_runtime.{h,c}` grown from its own
prior deliberately-minimal 17-line stub to the full, real PARENA runtime (Arena/Vec/String
support) — vendored verbatim from `PARENA/runtime/`, not reimplemented. Verified this doesn't
regress any prior scalar-only mod: `bazel build //packages/simulation/...` and
`bazel test //packages/simulation/...` both clean, all 14 tests (13 pre-existing + `:editor`)
passing. Real, honest, still true: a mod crossing with a struct/String still needs a real
`Arena *` from its caller for anything that allocates (host C now owns managing that Arena's own
lifetime, same as any other PARENA host integration in this monorepo) — this is real added
complexity, not free, and should still be the exception, not the new default, for a mod that
could just be a scalar decision instead.

## Related Repos

- `WEAKNIGHT_BEDROCK_RACERS` — real sibling, same-session pivot; "bedrock racers can evolve into
  papercraft" per the founder's own framing, no merge/hard dependency either direction.
- `skateboard` — the historical repo this idea was first scoped in (`skateboard/NORTHSTAR.md`,
  named 2026-07-24 under "[Working Title TBD]"); stays as the real audit trail, this repo is
  where it actually gets built.
- `SHANKPIT` / `shankpit-460` — source of `SHANKPIT_CONSTRUCT.txt` and of the real, current,
  more-hardened netcode pattern to grow toward.
- `ECOWAR` — source of the real, proven PARENA mod ABI this repo commits to following.
- `PARENA` — the language embedded deep into this repo's own core from day one.
- `IDUNA` — shared trust authority for login/ticket/queue, same real pattern
  `WEAKNIGHT_BEDROCK_RACERS` already proved.
- `GoblinFoxDragon` — `apps2/server-go`'s own real DragonsNShit MMO persistence model is the
  real reference for this repo's own "single-node persistent" architecture (`NORTHSTAR.md`'s own
  Architecture section) — study before inventing a new persistence model.
- `EMILY` — RSI loop / backlog coordination for cross-repo work.

## Founder Real-Time Direction

Whenever the founder gives real-time direction — a new ask, a correction, a "can we also..." —
route it through `emily observe -s info "Founder real-time: <summary>"` first, even if it isn't
this repo's usual domain, then sprint-plan it into `EMILY/BACKLOG.md` (`emily backlog curate`,
scoped into a real SECTION/sub-item, not just a one-line log), and only then implement. See
`EMILY/docs/THE_EMILY_WAY.md` Principle 18 ("Pave the Cow Paths").

## Apple Filing Protocol

After any meaningful change, file an Apple:
```bash
emily apples post -t completion -repo PAPERCRAFT "<title>" "<body with commit hash>"
```
Then mark the item done in `EMILY/BACKLOG.md` and commit.

## CHANGELOG Protocol

After any meaningful change, update CHANGELOG.md:
```bash
emily changelog add PAPERCRAFT "<what changed>"
# or manually: append a dated bullet under ## YYYY-MM-DD in PAPERCRAFT/CHANGELOG.md
```

## README Reality — SAGA reconciliation (standing instruction, monorepo-wide)

Founder real-time, 2026-09-18: if a change of yours **substantially changes the claim of this project's core README**,
then per SAGA protocols (`EMILY/docs/SAGA_SYSTEM_AUDIT_2026-07-18.md`, HQ-SPEC-DOC-102: intent ↔ claim ledger ↔ reality)
you **must update `README.md` in the same unit of work** so it reflects current reality. The README is the project's public
claim; it must not lag behind the code.

- **When it applies:** a capability is added or removed; status moves ("design only" → "working", "planned" → "shipped");
  the stack, build, run or install steps change; a claim in the README is now false or stale; or you add a **meaningful,
  genuinely interesting piece of kit** (a new tool, engine capability, protocol, pipeline, game system). For that last case
  especially: put it in the README — what it is, how to run it, and its honest status and limits.
- **When it does not:** ordinary fixes, refactors and small features that leave the README's claims true.
- **How:** re-read the README against what you just changed; fix or delete stale lines (including "not built yet" notes that
  are now built); verify any new claim by actually running it, and mark anything untested as untested; commit the README
  with (or immediately after) the change, and mention it in the CHANGELOG entry.

## Frame-Break Reframing

Founder-sourced prompting technique (REDGARDEN/NORTHSTAR.md §28, full origin in
REDGARDEN/docs2/MULTI_AGENT_RD_RESEARCH_NOTES.md §5): given a request, name the underlying
structural/systemic pattern it's one instance of — one level of abstraction up — as an added
lens during planning/triage/judgment calls. Use it to spot the general case behind a specific
ask. It augments judgment, it does not replace doing the work: direct, concrete execution of
the literal task asked for still happens every time.

## Commit Protocol (standing instruction)

Always commit and push completed work immediately — don't wait to be asked. This is the default for every repo in this monorepo.

Every commit — human-written or produced by automated code paths (git-commit helpers in emily-agent, emily.cli, IDUNA handlers, etc.) — must carry the active `emily session` fingerprint as a `session: <tag>` trailer (blank line, then the trailer). This was silently missing from several independently-implemented automated commit helpers across the monorepo until an audit on 2026-08-10 (founder, real-time: "where in the fuck is my llm session id anywhere"). If you add a new automated git-commit code path anywhere, wire in the session tag the same way — don't assume an existing helper already does it.

## Core Deps Are PARENA-First (standing, monorepo-wide)

Founder real-time, 2026-10-01: *"always implement core deps in PARENA — when core deps are missing
always implement the core deps in PARENA first."*

- **When a core dependency is missing** (a codec, a protocol client, an inference engine, a
  parser, a data structure — anything this repo's own functionality stands on), implement it in
  PARENA (`PARENA/stdlib/...`) **first**, before building the feature that needs it. Deps first,
  feature second.
- **If PARENA itself can't express the dep yet**, that gap is the real first task: fix or extend
  PARENA (compiler, emitter, or stdlib), with tests, then build the dep on top. Don't route around it.
- **Third-party tools/binaries are stopgaps, not the answer.** Shelling out to or FFI-binding an
  existing tool is allowed only to unblock a demo, and must be labeled as a stopgap in the code and
  in `EMILY/BACKLOG.md` with a PARENA replacement item. (Example: Piper via subprocess for
  MODE_TYLER TTS, 2026-10-01 — stopgap; the PARENA-native synthesis stack is the real work.)
- **Not a license to reimplement the OS.** Core deps = what the product's own behavior depends on.
  Compilers, kernels, system libraries and the like stay as-is; a repo's own CLAUDE.md may record a
  considered, specific exception (same standard as the LZ4 compression convention).
