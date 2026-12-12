# Smart Region Phase 1B — explicit floor range candidate

This is a separate candidate based on feature/bbtk-editor d36cb805. Companion BBTK scanner: PR #95, commit 39cfccbb (read-only scanner; not an import transaction).

## Editor use after native QA and installation

Select → Selection Mode → Custom Floor Range... . Set Z Start and Z End (inclusive, 0–15, start <= end). Apply, then Shift-drag a rectangle or use the existing Lasso tool. The view may be on a different floor. All chosen floors use the same world X/Y, regardless of the previous compensation preference. Changing the range clears the previous selection; leaving custom mode returns to the normal compensation preference. Copying whole-stack selections contained in that range anchors Z offsets to Z Start (including an empty top floor); ordinary paste uses the viewed destination floor as that anchor. Test first on a disposable same-profile map and empty destination.

This extends the ordinary editor selection and clipboard only. It is NOT Smart Copy/Paste between client profiles. Ordinary paste still has its existing collision/overlap, tile metadata, actor and script limitations. It does not automatically apply Smart Region layer defaults, remap item/house/quest IDs, relocate explicit teleport destinations, add assets or guarantee complete house/town/quest copying. Do not paste into Working-World from another client profile or treat the ordinary clipboard as a safe import. Use the read-only companion scanner for inventory and wait for transaction/remap phases.

## Tests and release gates

- Existing rectangular selection oracle remains intact for Current, Lower and Visible Floors.
- Added custom floor rectangle/lasso cases from a different viewed floor, invalid range rejection and stale-selection clearing.
- Added disposable-map ordinary copy/paste across Z with top anchor, exclusion of adjacent floor, and single undo/redo.
- Windows branch CI builds the native editor, runs the existing full 15-suite selection/format/QML smoke gate and retains candidate package. Tests are not proof of real GPU or private profiles. No PASS claimed until exact commit completes.
- No source map, client assets, existing portable, published game, update feed or main changes. No release workflow; install candidate only side-by-side after verified QA.
- Next: source profile isolation and scanner UI; then transaction, remap, asset sync, metadata and runtime QA.
