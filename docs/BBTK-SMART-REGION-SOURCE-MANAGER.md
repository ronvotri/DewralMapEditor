# Smart Region Phase 1B — Source OT Manager / isolated scanner candidate

Companion BBTK PR #95 (39cfccbb) scanner passed focused Ubuntu/Windows synthetic tests, run 48798863064. Custom floor range editor c83b3fc1 passed Windows native CI run 48801898054. This candidate extends the editor on the same isolated feature branch.

## Workflow (after exact candidate QA and side-by-side install)

1. Obtain the trusted BBTK checkout containing tools/smart-region-scan.py (PR #95). Use Python 3.12 with Pillow as documented in docs/SMART-REGION-SCAN-PHASE-1.md in BBTK.
2. Prepare two private JSON profiles with explicit legacy-854-rgb16 format and dat/spr/otb/xml paths. Do not commit private files or profiles. Other layouts are not yet supported.
3. In editor open BBTK → Source OT Manager / Region Scan. Choose local repository, Python, source map, source JSON profile, and target JSON profile. Save source by name to keep a local reference; removal only removes the reference. The target profile is explicitly selected, not inferred or bound to the current document.
4. Enter the inclusive source X1/Y1/X2/Y2 and Z Start/End. Click Scan region. This first UI is coordinate-based, not a map preview. Review candidate status counts, then Copy full JSON report for detail.
5. A completed scan is still readyToImport=false. Do not paste from an incompatible catalogue or apply candidate IDs manually.

The scanner runs in its own QProcess, with exact argv, bounded report, cancel and timeout. No shell, download, save, runtime update, client switch or document read/write. Local settings retain paths only. Select only a trusted checkout/interpreter; process isolation is not an OS sandbox. Profile compatibility is checked by Python, not inferred from the source name. No actual cross-profile editor rendering, selection from a source view, asset writer or transaction yet. The source view and destination planning are subsequent work.

Native process tests use a deterministic Python fixture and cover valid report, exact argv including spaces/ampersand, stale/malformed/unsafe reports, input bounds, failure/cancel/recovery. Real app popup smoke checks visibility/geometry and invalid empty request. These do not replace real private-profile and GPU QA. CI required on exact commit; no PASS claimed before completion.

## Phase 1C — bounded visual source selection candidate

Requires the BBTK scanner preview commit ac711c2e. In Source OT Manager, choose source map and source profile, then View source map. Use X/Y/Z and Go/Refresh, pan arrows, 16/32/48/64-tile viewport sizes, Floor start or Jump to Town. Preview reads source DAT/SPR/OTB/XML in the isolated Python process, never loads the active editor client. Drag a rectangle on the loaded image; Use selected rectangle fills the existing X/Y fields. Adjust Z Start/End to include all floors, then Scan region. Static approximate first-frame item art; no NPC sprites/lighting/elevation/subtype fidelity. Pink unresolved anchors require analysis. Only validated, matching PNG data is decoded to a private temporary file; old previews are removed. This is not a full map renderer or paste/asset writer. Repeated navigation scans the source again; real-map performance is unmeasured. Native QProcess tests cover exact preview argv, stale geometry/PNG rejection, temp cleanup and unchanged source fixture; private-map UI drag and actual renderer parity remain unverified.

## Phase 2A — Smart Copy candidate

Requires BBTK scanner commit de2d19ae (or later compatible version). After choosing source map/profile and X/Y/Z, click Smart Copy — prepare package. It creates a bounded inert JSON envelope in the isolated Python process, retaining selected normalized tile stacks, nested items, relative Z offsets, source dependency fingerprints and pending metadata. Target profile is not required. NPC/House/Town/Quest are pending; Pokémon actor records are excluded, and teleport attributes remain inactive evidence. Missing dependencies are shown, opaque selected content blocks packaging. The package is not a native clipboard selection or import-ready file. Copy package JSON explicitly copies the current envelope to the system clipboard (private data; avoid syncing/sharing it). No automatic file save, sprite embedding, asset allocation, Smart Paste, runtime action, or Region Library yet. Changing the source/selection or starting another job invalidates the current package. Python verifies the envelope; native fixture tests only exercise argv/response boundaries. Real profile and interaction QA remain necessary.
