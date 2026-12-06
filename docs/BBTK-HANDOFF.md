# BBTK Edition — implementation in progress

Fork baseline: upstream73888cc,1.1.58. Branch feature/bbtk-editor. No upstream write, tag, main merge, original-map edit or existing-editor replacement.

Current phase1 introduces typed selection (Normal/Terrain/Item/Monster/NPC/Spawn), area filtering, exact entity clipboard/cut/move behavior and regression checks. Spawn+creatures ownership, Lock Terrain, context operations, full search/manager/bulk editing and map-sync integration are NOT complete. Do not install this candidate over the existing editor.

Settings use BBTK/BBTKMapEditor rather than Dewral/DewralMapEditor; release repository is the fork. Upstream main publication is guarded out on the fork. Windows artifact workflow only builds/tests/uploads candidates.

Game pipeline has its own isolated worktree on feature/map-sync-pipeline. Original Source stays read-only; Editable World and generated test runtime must remain separate. Follow the owner's full attached specification; preservation of spawn sidecar ownership, unknown attributes, overlays/fingerprints/save1 and ambiguous diffs is mandatory before declaring Sync complete.
