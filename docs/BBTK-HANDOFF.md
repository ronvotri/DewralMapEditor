## World Studio 38 • NPC và hội thoại

Dùng với BBTK development/build38-world-studio có tools/npc-studio/services.js trên bản sao map. Chọn NPC có sẵn, mở thuộc tính và chọn **BBTK • Nhân vật và hội thoại**. Áp dụng rồi lưu map. Giữ tệp .otbm.npcs.json cạnh OTBM khi sao chép. Tên gốc và tọa độ dùng để đối chiếu với spawn XML. Không di chuyển hoặc xóa NPC đã gắn thoại trong bản này.

Chỉ thử cục bộ. Xem trước dùng số liệu mẫu. Thẻ Chuỗi & mở khóa thêm điều kiện NPC trước, ngày địa phương, trang phục và vùng chữ nhật một tầng. Bản thử có nhiệm vụ, quà, giá cửa hàng và đội hình. Đọc [hướng dẫn kèm ảnh](https://github.com/ronvotri/BBTK/blob/development/build38-world-studio/docs/NPC38-VI.md). Kiểm tra lưu bằng otbm_spawn_owner và giao diện bằng tests/qml/tst_studio_npc.qml.
## Readable signs candidate

Item Properties recognizes catalog names containing the word sign, retains native Writable support, and enables Text for eligible decorations. Unicode and classic previews share the same verbatim OTBM Text. Manual sign replacement takes a catalog server ID and preserves the native item metadata. The existing Rotate Item command uses only the catalog rotateTo link. Existing map hover overlays already expose Text independently from Description.

Windows CI 48764524921 passed all 15 registered checks for 3dbb967. The typography follow-up uses 16 px at normal UI scale for editable Text and Unicode Preview while retaining dialog dimensions. The compatibility test covers Vietnamese UTF-8, legacy bytes, redo, sign replacement and save/reopen.
 
## 2026-12-11 — Source-backed terrain policy candidate

Adds the seventh explicit policy studio-world-v3, forwarded to matching BBTK tools for native terrain/room/stair/teleport/known-UID validation and map-authored service bindings. The previous six policies and unknown-policy rejection remain. Original maps/private client/profile are not edited. C++ regression exercises real async process arguments for the seventh mode; full Windows native/QML QA is required before installing a new version alongside27ce9b8. No GPU/private-map certification or main release claimed at this checkpoint.

## 2026-12-09 — Managed local test updates: verified Windows editor

Sourcefe07ea2572edb6d298dbc505b41b301ec7e7699d compiled/packaged and PASS15/15 native/QML suites: https://github.com/ronvotri/DewralMapEditor/actions/runs/48112295794 . Focused7-suite check PASS: https://github.com/ronvotri/DewralMapEditor/actions/runs/48112306707 . Exact Save→Build Test→activate count and dirty-map cancellation assertions retained; asynchronous completion is awaited and fixture logs use explicit binary LF across Windows/Linux. Earlier f666dc6/cf94720 red results were fixture line-ending failures, not successful certification.

Artifact16191873089 SHA2569abc899d3c3163888e9532679f706304fa3af2dddf5e58074eb0679d877070f0. Downloaded/SHA256-verified/extracted under Editor-fe07ea2 in the existing BBTK-MapSync-QA-20261208 root. New Mo-BBTK-Editor-Sync.cmd opens the unchanged Working-World copy; Mo-Game-Thu.cmd opens the stable managed game. Private catalog/profile readback and current-map/seed equality verified; receipt private-editor-fe07ea2-receipt.json and HUONG-DAN-SYNC-LOCAL.txt retained. The prepared private profile enables autoBuild/autoActivate; app defaults remain OFF. Full tests are slow; user can build once per batch. Original E: editor, prior launchers and all maps preserved. No manual private-client/GPU QA claimed.

The editor exposes initialize/use verified build/previous build/recover/open for an explicitly owned NEW local test folder. Build after Save and activation after successful Build Test are independent default-OFF options. Exact live-map binding, queued-save/dirty-map guards, strict protection flags, Cancel and interruption diagnostics are covered.

Matching game d57a4ae PASS64 Python safety checks on Windows/Ubuntu and full logic/build/all84 browser commands (48105510135 /48105525838); complete source-backed Build-09-Managed PASS. Actual Windows process crashes before/after swapping full verified artifacts recover safely. Same-URL A→B→A production-browser/save1 and live-map mismatch/version-reuse checks PASS. Local-Test-Game initially matches all three frozen files of the user's current Working-World copy; original maps/game checkout unchanged.

Overall Map Sync remains unfinished beyond supported lossless/same-Spawn monster XY/bare-ground policies: broader terrain/item/NPC/quest edits, spawn definitions/native scheduler semantics, remaining region-population/density tooling and route coverage. These stay BLOCKED rather than inventing data or native parity. No merge/tag/version/public deployment. Read game docs/MAP-SYNC-COMPLETION.md before extending policies.

## Verified combined-policy editor delivery — 2026-12-08 (current)

Code88069f42f3239919b4ae3a244c7a1025142ecd1f PASS15 native/QML suites: https://github.com/ronvotri/DewralMapEditor/actions/runs/48069170640 . Four modes: lossless save, same-Spawn/floor Pokémon moves, bare existing-art ground additions, combined additions+moves. Exact argv/default/unknown-policy checks remain; automatic Save opt-in/coalescing/cancel/recovery/failed-Save regressions also PASS. Source6978abc ground-only mode passed15 earlier. No assertion relaxed.

Artifact16172594538 SHA256a967308d6f5b729149052f49ad6e8254e07ecbf0deef9fceeab0c6c131d1f4bb fully verified after a stalled transfer was resumed into a NEW zip/folder. Source/LICENSE/NOTICE retained. Private catalog/profile/recovery prepared separately under C:/Users/win/Documents/Codex/BBTK-MapSync-QA-20261208/Editor-88069f4-resumed. New launcher Mo-BBTK-Editor-Moi.cmd opens the existing Working-World map; combined policy selected, automatic builds default OFF. A0 and original E: editor/shortcut/maps are preserved. No manual private-client/GPU QA on this PC; the old offscreen1x1 geometry failure remains a limitation, not PASS.

Matching game code81b7ba6 has49 Python safety Windows/Ubuntu and full logic/build/84-browser CI PASS (48073939760 /48073951426). Combined Build-08 atba17b02 PASS complete export/reconcile/logic/84 browser/final build and restore24 hashes. Additional actual-browser test walks onto the new tile, confirms Pidgey moved correctly,99 prepared NPCs and zero NPC/spawn overlaps. Source81b7ba6 only adds shared protected tool caches; two offline npm installs, two no-download browser installs and actual restored-game launch from shared cache PASS. Cache prepared for the private launcher.

Current imports preserve all old terrain/actors/quest data except allowed Pokémon X/Y, and may only add bare ground with existing palette/art outside offline overlay search areas. Broader terrain/item/NPC/quest changes, spawn definitions/parameters and runtime radius/respawn, region population tools and active-runtime activation/rollback remain unfinished. No merge/tag/version/deploy; public game unchanged. Read latest game HANDOFF/MAP-SYNC-COMPLETION before further work. All older pending/pause entries below are historical.

## Verified native automatic test builds — 2026-12-08

Source a0ed7ad5a97c2613eaf54f0873857493facddf50 passed all15 native/QML suites in https://github.com/ronvotri/DewralMapEditor/actions/runs/47885433701 . The process-service suite exercises explicit policy argv, unknown-policy rejection, automatic Save opt-in, repeated-Save coalescing, cancellation before start, and ignoring recovery/failed Save. The real dialog smoke also passed. No assertion was removed or relaxed.

Map Sync dialog now offers lossless-editor-save-v1 and monster-placement-v1. The latter only moves existing Pokémon within their original Spawn/floor; requires matching BBTK tools. Auto Build after Save is opt-in and creates separate candidates. It never publishes or replaces the active game. One latest successful manual Save may wait behind a running worker; changing/closing the document prevents starting on the wrong map.

Artifact16090297952 SHA256 c7ff91fefa147e80157a6d9234af59c0430715ab06aac602ece0a0e1f7d58c3e includes the corresponding source and licenses. Latest portable/private-client QA is in progress in a new C:/Users/win/Documents/Codex/BBTK-MapSync-QA-20261208 folder. Existing E: editor, shortcut and original maps remain unchanged. See the game HANDOFF and MAP-SYNC-COMPLETION audit for runtime gaps; full terrain/NPC import, runtime scheduling and active activation/rollback remain incomplete.

## Resumed by owner — 2026-12-08

Owner explicitly resumed completion work; the pause entry below is historical. Latest code f1d444e includes exact multi-result actor selection (29 local QML cases PASS), spawn resize membership guards, linear batch Undo-capacity validation and context-menu ordering fix.

Native code a132be1 compiled and passed14/15 suites in run47875237653. The only failure was smokeSearchResults: Use as brush parent/Reset brush parent had split the required contiguous brush selector group. f1d444e moves those actions before the group and adds both names to the existing ordering assertion; no old assertion removed. Full native f1d444e must pass before installing a new portable. Actor movement/batch/brush/storage/ownership tests passed in the a132 run; this is not full latest certification or GUI evidence.

Focused code7bec549 passed all7 model/QML/format suites: https://github.com/ronvotri/DewralMapEditor/actions/runs/47874786793 . Portrait hiding is reversible and only affects palettes. Source items.xml has478 portrait SIDs. Existing user editor/shortcut are still unchanged; all map operations stay on copies. Never kill an editor with unsaved work.

Game branch code16752ea adds imported-map save landing with HP/progression preservation and raw exported actor collision checks; source Map Sync still only certifies lossless saves. Full terrain/actor edit policy, automatic Sync/rebase/runtime scheduling/active rollback remain unfinished. No merge/tag/version/deploy. Read the current BBTK HANDOFF for ongoing isolated pipeline results.

## Paused by owner — 2026-12-07: map building handoff

Owner asked to stop development temporarily to conserve credits and receive a Cloud prompt for learning map building. Do not continue implementation, launch more QA or replace the user's editor until resumed.

Latest development includes reversible portrait hiding (source items.xml names 478 portrait SIDs), expandable exact level-variant families, explicit brush spawn-parent choice and reviewed atomic actor batches. Local palette QML: 44 cases PASS; model/QML focused run 47856455640 PASS (5 suites). Full native latest is NOT certified: run 47858847110 failed compiling palette_visibility_test because the new QStandardItemModel fixture reused the existing variable `names`. Renamed only that new fixture to portraitItems in this paused checkpoint; no assertion removed; build not rerun. Batch/brush tests still require complete native execution.

Last fully certified source is 24a3cde: all 13 native/QML suites PASS, run https://github.com/ronvotri/DewralMapEditor/actions/runs/47846031100 . Its portable is retained separately at Editor-QA-24a3cde, but private client setup/manual GUI QA is incomplete. Existing user shortcut still opens Editor-QA-f5ccd98 and Verified-GUI-World. Do not replace it with unverified latest code. Own 8512f2f QA window was left open on Lock-GUI-World; saved before attempted lock check, then user input interrupted automation. No lock click/paint proof was obtained. Preserve user edits and never terminate that window blindly.

Game Map Sync branch remains ee32f1f, code62ce9c2; isolated GUI-saved map Build-Test-GUI-Lineage-05 passed export, full logic, all 83 browser commands and final production build; restore artifact hash verification PASS. This certifies lossless editor saves ONLY. Edited terrain/actors auto import, full runtime Sync/save migration and active rollback are unfinished. No merge/tag/version/deploy. Original Source/map/editor and gameplay checkout remain separate.

For the user-facing Cloud teaching prompt, see BBTK repo docs/CLOUD-MAP-BUILDING-GUIDE-20261207.md. Teach the verified existing editor and disposable map copies; Cloud has no automatic access to local D:/E: resources.

## Verified editor checkpoint — 2026-12-07

Code `f5ccd98` passed all 11 Windows CTest suites: https://github.com/ronvotri/DewralMapEditor/actions/runs/47694493164 . Visible-window geometry: dialog 760×640, content 744×607, form width 744, valid=1. The test presents the real window and waits for Qt layout; no geometry assertion was removed.

The exact downloaded, hash-verified portable completed real GUI Save Map → Backup Map → Analyze Changes on a fresh restored map copy. Both backups verified all 3 file hashes. Report: 270 source XML names, 254 binding anchors, 9 fingerprint rebase warnings, 1 metadata-only change, `runtimeWritten=false`, `runtimeReady=false`. Original map/XML and previous editor remain untouched. Actor drag/save/undo evidence below remains valid. This does not certify physical-device or new-runtime parity.

Local portable: `E:/BBTK-Edition-Sync/Editor-QA-f5ccd98`. The artifact's release directory includes corresponding source/LICENSE/NOTICE. Client metadata/profile were added locally after download, never to Git/artifact. The shortcut opens only `Verified-GUI-World`. Ordinary Save/Save As are not a universal source-root lock: always open copies.

Game code `ed31880` on `feature/map-sync-pipeline` passed 28 Python checks and full 83-command browser CI. An isolated exported-world candidate still fails the healer fingerprint logic assertion, despite passing the browser suite. Preserve original source evidence and guards.

Remaining: terrain lock, new-brush overlap choice, palette grouping/favorites, manager/bulk tools and runtime reconciliation/Sync/Build/rollback. No merge, tag, version bump or deploy. Earlier pending entries below are historical; this checkpoint supersedes their tested-code status. This follow-up changes documentation only.

## Visible-window geometry QA and actual drag/undo proof

3497c13kept the stronger size assertions but CI exposed that the smoke editor still starts hidden. The test now shows the real window, invokes the actual menu Action, then verifies dialog/content/form dimensions after Qt layout on the event loop. It prints the measured geometry and avoids the generic first-frame quit until verification. No size assertion was removed. Flickable explicitly sets contentWidth to keep the form independent of a zero-sized lazy host.

Actual GUIe0ac752on the private restored map copy: Pokémon Only, Go To1263,902,7, drag Pidgey40-45one tile right, Ctrl+S, then whole-map semantic diff: exactly1monster removed+1added; no tile/spawn/NPC/house changes. Ctrl+Zand Save again yields ZERO semantic changes over the complete map. Original map hashes remain unchanged. This demonstrates real drag/save/undo separately from native synthetic tests. Map Sync positive GUI flow remains pending the repaired geometry build.

## Baseline save guard (native CI pending)

Save Map also refuses the exact configured baseline file when that file lives outside Original Source, e.g. a separately retained original OTBM. Native regression uses only temporary files and asserts rejection while dirty state remains. This is an additional service guard; ordinary editor Save/Save As still requires opening a separate editable copy. No user's original file was opened for writing to test the refusal.

## Real GUI Map Sync sizing regression (fix pending CI)

Nativee0ac752passed all11CTest suites, but actual GUI Ctrl+Shift+M exposed a zero-size dialog: BbtkMapSyncDialog used its LazyToolHost parent (0x0) for width/height. It now sizes against the window Overlay and clamps to the viewport. Native smoke now asserts meaningful dialog AND content dimensions in addition to visibility/menu wiring. No assertion was relaxed. The private map was not saved during discovery; only a disposable restored copy was opened. Await repeat actual GUI Save/Analyze after this build before calling the flow verified.

## Preflight report UI / menu action (native CI pending)

The editor now displays BLOCKED when an analysis completes with unsafe findings, instead of a generic success label. Native process regression covers that result. BBTK Sync Map uses a real Action with Ctrl+Shift+M; native dialog smoke triggers that same menu action/lazy loader rather than opening the dialog directly. This is still distinct from manual GUI picking on the private map.

Canary clipboard regression failed because the source selection was not certified after switching documents. It now selects and asserts the exact live NPC through the existing context selection API; all destination ownership/terrain/undo assertions remain, and the separate large-sprite pixel picking cases remain unchanged. Await native CI before declaring fixed.

## Typed actor movement outside parent (native CI pending)

Typed Pokémon/NPC movement on classic BBTK maps now retains a valid recorded parent. Moving outside that parent creates an independent radius-one center in the same undo group; an unrelated existing destination center blocks the complete operation. Save no longer gets to guess a different overlapping parent. Canary NPC sidecar ownership is excluded from this classic path. Added native cases cover blocked destination, original terrain/parent survival, save/reload ownership and single undo. New-brush overlap choice remains pending.

CI52f420b passed standalone actor paste. CIc1638ee in the game repository passed full npm/browser checks. Map Sync real GUI menu/action remains under verification; do not call it certified from the dialog smoke alone.

## Canary separation regression added (pending CI)

Standalone NPC duplication on Canary creates an NPC sidecar area, never a monster spawn. It refuses a pre-existing NPC area and can coexist with an untouched monster center. Native fixture covers collision rejection, separate parent type and atomic undo/terrain survival. Classic BBTK keeps the shared spawn XML representation.

## Standalone typed actor paste safety (pending native CI)

Typed actor paste previously recorded a self-parent key without creating that spawn, so Save could later attach it to an unrelated center at that coordinate. It now creates its own live radius1parent immediately, in the same undo group, and rejects an occupied unrelated center before any mutation. Group paste retains its copied parent/radius. Normal selection's legacy paste behavior is unchanged. Added regression covers blocked center, fresh owned parent, ground survival and one-step undo. New-brush overlap-parent choice and out-of-radius actor moves remain separate pending work.

## Actor sprite picking (pending native CI)

Pokémon/NPC selection now checks actual nontransparent actor quads, including the head/body extending above/left of the storage tile, instead of falling through to the ground tile. Normal mode retains its old behavior. Group mode selects an explicit center first, or the clicked Pokémon's recorded XML parent; it never guesses from overlapping radii.

Added a synthetic2x2outfit test: click the head outside storage, delete only the matching actor while both grounds survive, reject NPC in Pokémon mode, select NPC in NPC mode, then click an owned actor and move/undo its exact group while an overlapping spawn remains intact. This does not yet implement Terrain Lock or certify all live-GPU drag cases.

## Real-map search and house save QA

6e979b3 was downloaded/hash-verified into its own directory, configured with a local copy of the existing creature definitions and tested in the real GUI. All3097Pokémon search results appear with sprites/levels/respawn/owner coordinates. Ctrl+S on a fresh copy now produces ZERO semantic changes across1153893tiles/2159groups/3097monsters/83NPCs/71houses/9towns. Original map and existing editor remain untouched.

GUI QA caught the actor filter still displaying the old item placeholder and missing Enter dispatch (UTF-8-sensitive replacement had not applied). Fixed explicitly; new QML regression verifies backend name filtering happens before the10000row cap and selecting a result focuses its exact floor/entity. Existing search_results_qml suite is now explicitly built/run in BBTK CI, alongside native/sidebar/dialog/subprocess tests. No assertions removed.

## Explicit Map Sync menu (pending native CI)

BBTK → Sync Map is a lazy QML tool backed by BbtkMapSync/QProcess with exact argv (no shell). Configuration is kept in the isolated editor settings. Save Map rejects Original Source; Backup and Analyze require a saved, non-loading editable copy. Analyze calls the game branch CLI: backup the exact XML references, inventory baseline/frozen copy, semantic diff and local report. Open Report accepts only a JSON file inside the analysis run. No automatic file watcher, runtime Sync, Build, deployment or runtime rollback is enabled.

Game branch must include the analyze/restore-copy CLI checkpoint. Python3 is required on the user's PC for this development tool. Native tests now include the real dialog, guarded unconfigured actions, exact Python subprocess argv with spaces/ampersands and source-save rejection; this is separate from private-map runtime validation. Search sidebar smoke assertions were updated to the deliberate Select Creature/Spawn Brush names and extended typed actions, not removed.

## Real-map Save regression found (fix pending native CI)

Actual GUI Ctrl+S on a disposable copy of the1,153,893-tile map preserved the exact OTBM bytes and all2159spawn parents/3097monsters/83NPCs. XML spawn formatting changed only. Semantic diff correctly found71house size changes, e.g.98→172, despite no house edits. Do NOT normalize away this difference.

Fix preserves a declared classic-map size while that house's membership count is unchanged; metadata edits no longer trigger global size recalculation. An edited house recalculates without changing its neighbors. Extra house/root attributes now survive save, adoption and recovery snapshots. Added native regression covers no-op save, rename, geometry change/undo, unknown attrs and recovery. Canary geometry rules remain on their existing path. Needs full CI and repeat real-map save before certification.

## Definition safety (pending native CI)

Production CreatureStore probes all open DocumentManager maps before removing a definition or renaming/changing its NPC type. Used placements and alternative spawn choices block removal; loading maps block an absence claim. Same-name appearance edits remain possible. Manager says Remove from palette and reports that gameplay source files are unchanged. Store regression covers in-use/loading rejection and legitimate appearance edit/removal after zero use. This is an open-document guard, not a scan of unopened user maps or permission to delete gameplay definitions.

Context menu also exposes duplicate Spawn / Spawn+Pokémon and delete group through the typed clipboard/ownership path. Bulk preview/confirmation and terrain lock are still pending.

## Whole-map actor search checkpoint (pending native CI)

Search menu now has Find Pokémon / NPC / Spawn. It captures only sparse actor rows (no terrain stack copies), then uses the existing cancellable worker/query lifetime. Results retain exact source names, explicit suffix levels where present, positions on all floors, respawn, recorded owner/radius and owner-based member counts. Spawn name filtering searches its actual XML members, never geometric overlaps. Enter in the search field reruns before the 10,000-row display limit. Double-click validates the current object, changes floor and selects that entity only.

Regression added for case-insensitive actor search, overlap ownership, cross-floor NPC lookup and focus without terrain selection. No bulk editing or definition-level metadata inferred from missing source. Palette grouping/favorites, usage guards, multi-result editing and terrain lock remain unfinished.

## Follow-up in progress

Sparse XML spawn ownership is now recorded and included in undo snapshots; saved overlapping groups no longer select members by geometry alone. Spawn+creatures selection/move/clipboard uses original parents, with occupied destinations guarded and parent-only movement blocked if members would fall outside the radius. A native format regression covers save/reload and undo/redo parent preservation. These changes still require the new CI run; do not claim complete phase1 or install on the only map copy.

Updater service had a second hardcoded upstream URL: now redirected to the fork and explicitly disabled for BBTKMapEditor, with isolated updater settings too. Normal selection keeps legacy overwrite behavior; typed entity clipboard carries its own safety flag.

# BBTK Edition — implementation in progress

Fork baseline: upstream73888cc,1.1.58. Branch feature/bbtk-editor. No upstream write, tag, main merge, original-map edit or existing-editor replacement.

Current phase1 introduces typed selection (Normal/Terrain/Item/Monster/NPC/Spawn), area filtering, exact entity clipboard/cut/move behavior and regression checks. Spawn+creatures ownership, Lock Terrain, context operations, full search/manager/bulk editing and map-sync integration are NOT complete. Do not install this candidate over the existing editor.

Settings use BBTK/BBTKMapEditor rather than Dewral/DewralMapEditor; release repository is the fork. Upstream main publication is guarded out on the fork. Windows artifact workflow only builds/tests/uploads candidates.

Game pipeline has its own isolated worktree on feature/map-sync-pipeline. Original Source stays read-only; Editable World and generated test runtime must remain separate. Follow the owner's full attached specification; preservation of spawn sidecar ownership, unknown attributes, overlays/fingerprints/save1 and ambiguous diffs is mandatory before declaring Sync complete.

## 2026-12-13 · Studio interface language

File → Preferences → General → Language / Ngôn ngữ switches English and Vietnamese without reopening the map. The profile stores studioLanguage separately from map data. English is the default on a fresh install. The Studio translation context reads editor/bbtk-vi.json from Qt resources, with optional same-name local overrides beside the executable. Translate display strings only. Do not translate palette keys, command IDs, client names, map text or server definitions. Diagnostics supplied by the local checker may include messageEn, reasonEn and labelEn. Missing translations keep their source text. Some technical messages, dynamic descriptions and legacy tools remain in the original language.
Run tests/qml/tst_preferences_layout.qml for the two themes. Use a disposable map for native switch, save check and startup persistence QA.

### Vietnamese technical messages (2026-12-13)
StudioMessage localizes complete display lines from Region Scan, Zone, Quest Builder and Map Sync. Catalog keys prefixed with @msg match templates with numbered captures in source order. Leave JSON evidence, subprocess output, IDs and user content intact. Verify both languages on disposable maps, including failed scans, before distributing.
