pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Tibia 1.0
import "../style"
import "../themes/fluent/Colors.js" as FluentColors

DmeDialog {
    id: dialog
    required property var settings
    title: qsTranslate("Studio", "BBTK Map Sync")
    movable: false
    // LazyToolHost deliberately has zero size. Use the window overlay rather
    // than that loader parent, otherwise the real dialog collapses to zero.
    readonly property real viewportWidth: Overlay.overlay ? Overlay.overlay.width : 1024
    readonly property real viewportHeight: Overlay.overlay ? Overlay.overlay.height : 800
    readonly property real renderedFormWidth: form.width
    width: Math.min(760, Math.max(1, viewportWidth - 24))
    height: Math.min(640, Math.max(1, viewportHeight - 24))
    readonly property var service: Backend.mapSync
    property string testEntryAlias: ""
    function configuration() {
        return {repository:repositoryField.text, source:sourceField.text,
            backups:backupField.text, analysis:analysisField.text,
            baseline:baselineField.text, python:pythonField.text,
            policy:["lossless-editor-save-v1","monster-placement-v1","ground-extension-v1","ground-and-monsters-v1","source-monsters-v1","studio-actors-v2","studio-world-v3"][policyField.currentIndex] || "lossless-editor-save-v1",
            runtime:runtimeField.text, testEntryAlias:testEntryAlias, autoActivate:autoActivateField.checked,
            autoBuild:autoBuildField.checked};
    }
    function remember() {
        settings.bbtkMapSyncJson = JSON.stringify(configuration());
        service.configureReadOnlyRoots(configuration());
        service.configureAutomaticBuild(configuration());
    }
    onClosed: remember()
    function choose(target) { folderPicker.destination = target; folderPicker.open(); }
    onOpened: {
        let c = ({});
        try { c = JSON.parse(settings.bbtkMapSyncJson || "{}"); } catch (e) {}
        repositoryField.text = c.repository || "";
        sourceField.text = c.source || "";
        backupField.text = c.backups || "";
        analysisField.text = c.analysis || "";
        baselineField.text = c.baseline || "";
        pythonField.text = c.python || "python";
        policyField.currentIndex = c.policy === "studio-world-v3" ? 6 : c.policy === "studio-actors-v2" ? 5 : c.policy === "source-monsters-v1" ? 4 : c.policy === "ground-and-monsters-v1" ? 3 : c.policy === "ground-extension-v1" ? 2 : c.policy === "monster-placement-v1" ? 1 : 0;
        autoBuildField.checked = c.autoBuild === true;
        runtimeField.text = c.runtime || "";
        testEntryAlias = c.testEntryAlias || "";
        autoActivateField.checked = c.autoActivate === true;
        service.configureReadOnlyRoots(configuration());
        service.configureAutomaticBuild(configuration());
    }
    FolderDialog {
        id: folderPicker
        property string destination: ""
        onAccepted: {
            const value = selectedFolder.toString();
            if (destination === "repository") repositoryField.text = value;
            else if (destination === "source") sourceField.text = value;
            else if (destination === "backups") backupField.text = value;
            else analysisField.text = value;
        }
    }
    FileDialog {
        id: baselinePicker
        nameFilters: ["OTBM maps (*.otbm)"]
        onAccepted: baselineField.text = selectedFile.toString()
    }
    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: form.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: form
            width: parent.width
            spacing: 8
            Text {
                width: parent.width; wrapMode: Text.Wrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Original Source stays read-only. Save, analysis and backup are separate actions; nothing deploys automatically.")
            }
            Text { text: qsTranslate("Studio", "BBTK repository"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: repositoryField; objectName: "bbtkSyncRepository"; width: parent.width - 76; enabled: !dialog.service.busy }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: dialog.choose("repository") }
            }
            Text { text: qsTranslate("Studio", "Original Source (server folder)"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceField; objectName: "bbtkSyncSource"; width: parent.width - 76; enabled: !dialog.service.busy }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: dialog.choose("source") }
            }
            Text { text: qsTranslate("Studio", "Immutable backups"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: backupField; width: parent.width - 76; enabled: !dialog.service.busy }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: dialog.choose("backups") }
            }
            Text { text: qsTranslate("Studio", "Analysis / test candidates folder"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: analysisField; width: parent.width - 76; enabled: !dialog.service.busy }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: dialog.choose("analysis") }
            }
            Text { text: qsTranslate("Studio", "Baseline OTBM (keep its read-only folder separate from Editable World)"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: baselineField; width: parent.width - 76; enabled: !dialog.service.busy }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: baselinePicker.open() }
            }
            Row {
                width: parent.width; spacing: 8
                Text { text: qsTranslate("Studio", "Python 3"); color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeTextField { id: pythonField; width: Math.max(160, parent.width - 100); enabled: !dialog.service.busy }
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Editable World: ") + (Backend.otbmReader.filePath || qsTranslate("Studio", "Open a map copy first"))
            }
            Text { text: qsTranslate("Studio", "Build Test import policy"); color: FluentColors.c("text") }
            DmeComboBox {
                id: policyField; objectName: "bbtkImportPolicy"
                width: parent.width; enabled: !dialog.service.busy
                model: [qsTranslate("Studio", "Lossless save — unchanged content"), qsTranslate("Studio", "Pokémon positions — same Spawn / floor"), qsTranslate("Studio", "Add bare ground — preserve all existing tiles"), qsTranslate("Studio", "Add bare ground + move Pokémon (combined)"), qsTranslate("Studio", "Copy/remove source Pokémon + Spawn and bare ground"), qsTranslate("Studio", "Map Studio 2.0 — Pokémon / level / NPC từ Source"), "Map Studio 3 — Địa hình / phòng / cầu thang / UID"]
                currentIndex: 0
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: qsTranslate("Studio", "Save Map"); enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.saveEditableMap(dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Backup Map"); enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("backup",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Analyze Changes"); objectName: "bbtkAnalyzeChanges"; enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("analyze",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Build Test"); objectName: "bbtkBuildTest"; enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("build-test",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Cancel job"); enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton { text: qsTranslate("Studio", "Open Change Report"); enabled: dialog.service.reportPath.length > 0; onClicked: dialog.service.openReport() }
            }
            CheckBox {
                id: autoBuildField; objectName: "bbtkAutoBuild"
                text: qsTranslate("Studio", "Build a separate test candidate after Save (slow; no publish)")
                enabled: !dialog.service.busy
                onToggled: dialog.remember()
            }
            Text { text: qsTranslate("Studio", "Managed LOCAL test folder (NEW folder for initialization)"); color: FluentColors.c("text") }
            DmeTextField { id: runtimeField; objectName: "bbtkTestRuntime"; width: parent.width; enabled: !dialog.service.busy }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: qsTranslate("Studio", "Initialize test folder"); enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("init-runtime",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Use verified build"); enabled: !dialog.service.busy && dialog.service.lastBuild.length > 0; onClicked: { dialog.remember(); dialog.service.start("activate-build",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Previous test build"); enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("rollback-runtime",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Recover interrupted update"); enabled: !dialog.service.busy; onClicked: { dialog.remember(); dialog.service.start("recover-runtime",dialog.configuration()); } }
                DmeButton { text: qsTranslate("Studio", "Open test game"); enabled: !dialog.service.busy && dialog.service.testEntry.length > 0; onClicked: dialog.service.openTestGame() }
            }
            CheckBox {
                id: autoActivateField; objectName: "bbtkAutoActivate"
                text: qsTranslate("Studio", "After verified Build Test, update this local test game (never publish)")
                enabled: !dialog.service.busy
                onToggled: dialog.remember()
            }
            Text { width: parent.width; wrapMode: Text.Wrap; color: FluentColors.c("accent"); text: qsTranslate("StudioMessage", dialog.service.status) }
            Text {
                width: parent.width; wrapMode: Text.Wrap; color: FluentColors.c("muted")
                text: qsTranslate("Studio", "Lossless: no content changes. Pokémon: move existing members inside the same Spawn/floor. Ground: add bare walkable ground of existing art types; preserve every old tile and actor, avoid overlay search areas. Source copies may add/remove existing source Pokémon/Spawn with unchanged level/timer/metadata prototypes and validated parent bounds. Studio 2.0 additionally accepts validated existing-species level variants, explicit timers/radii and source NPC placements. Its editable Source copy may receive backed-up exact registry/level XML additions. Original D: sources remain separate. Studio 3 validates native terrain pixels/collision and rebuilds PC, depot, stair, teleport and known UID bindings from the saved map. It preserves original quest rewards and checks outbound/return routes; unknown scripts, incomplete rewards and invalid destinations are reported instead of guessed. All modes run full logic/browser checks in a NEW runtime. Requires matching BBTK tools, Python 3, Pillow, Node/npm and a first-time browser download. Only the explicitly initialized local test folder may be updated. Original map, online game and existing saves are untouched. The page is never forcibly reloaded.")
            }
            TextArea {
                objectName: "bbtkSyncLog"; width: parent.width; height: 130
                readOnly: true; text: dialog.service.log; wrapMode: TextEdit.Wrap
                selectByMouse: true
                color: FluentColors.c("text")
                background: Rectangle { color: FluentColors.c("field"); border.color: FluentColors.c("border") }
            }
        }
    }
}
