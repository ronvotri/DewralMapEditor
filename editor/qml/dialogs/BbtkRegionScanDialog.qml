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
    title: "Source OT Manager / Smart Region Scan"
    movable: false
    readonly property real viewportWidth: Overlay.overlay ? Overlay.overlay.width : 1024
    readonly property real viewportHeight: Overlay.overlay ? Overlay.overlay.height : 800
    readonly property real renderedFormWidth: form.width
    width: Math.min(760, Math.max(1, viewportWidth - 24))
    height: Math.min(720, Math.max(1, viewportHeight - 24))
    readonly property var service: Backend.regionScan
    property var sources: []
    property int selected: -1
    property string notice: ""

    function selectSource(index) {
        selected = index;
        const entry = index >= 0 && index < sources.length ? sources[index] : {};
        sourceName.text = entry.name || "";
        sourceMap.text = entry.map || "";
        sourceProfile.text = entry.profile || "";
        sourceList.currentIndex = index + 1;
        notice = "";
        service.clearReport();
    }
    function remember() {
        settings.bbtkRegionSourcesJson = JSON.stringify({schema:1, sources:sources,
            repository:repoField.text, python:pythonField.text, targetProfile:targetProfile.text});
    }
    function storeSource() {
        const name = sourceName.text.trim();
        if (!name || !sourceMap.text.trim() || !sourceProfile.text.trim()) {
            notice = "Enter a name, source map and source profile.";
            return;
        }
        if (sources.some((s,i) => i !== selected && s.name.toLowerCase() === name.toLowerCase())) {
            notice = "Source name already exists.";
            return;
        }
        let rows = sources.slice();
        const row = {name:name, map:sourceMap.text.trim(), profile:sourceProfile.text.trim()};
        if (selected < 0) {
            if (rows.length >= 100) { notice = "Source registry limit: 100."; return; }
            rows.push(row);
        } else rows[selected] = row;
        const index = selected < 0 ? rows.length-1 : selected;
        sources = rows;
        selectSource(index);
        remember();
        notice = "Saved local source reference. File compatibility is not verified yet.";
    }
    onOpened: {
        let config = {}, sync = {};
        try { config = JSON.parse(settings.bbtkRegionSourcesJson || "{}") || {}; } catch(e) {}
        try { sync = JSON.parse(settings.bbtkMapSyncJson || "{}") || {}; } catch(e) {}
        sources = config.schema === 1 && Array.isArray(config.sources)
            ? config.sources.filter(s => s && typeof s.name === "string"
                && typeof s.map === "string" && typeof s.profile === "string").slice(0,100) : [];
        repoField.text = config.repository || sync.repository || "";
        pythonField.text = config.python || sync.python || "python";
        targetProfile.text = config.targetProfile || "";
        selectSource(sources.length > 0 ? 0 : -1);
    }
    onClosed: { if (service.busy) service.cancel(); remember() }
    FolderDialog {
        id: repoPicker
        onAccepted: repoField.text = selectedFolder.toString()
    }
    FileDialog {
        id: filePicker
        property int destination: 0
        nameFilters: destination === 0 ? ["OTBM maps (*.otbm)"] : ["Scanner profiles (*.json)"]
        onAccepted: {
            if (destination === 0) sourceMap.text = selectedFile.toString();
            else if (destination === 1) sourceProfile.text = selectedFile.toString();
            else targetProfile.text = selectedFile.toString();
        }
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
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Read-only analysis. Source and target use separate explicit JSON profiles (legacy 854 RGB/16-bit). This does not open, edit or switch the current map/client. No paste or asset import."
            }
            Text { text: "Trusted local BBTK checkout (contains tools/smart-region-scan.py)"; color: FluentColors.c("text"); width: parent.width; wrapMode: Text.WordWrap }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: repoField; width: parent.width-76; enabled: !dialog.service.busy }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: repoPicker.open() }
            }
            Row {
                width: parent.width; spacing: 6
                Text { text: "Python"; width: 65; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeTextField { id: pythonField; width: parent.width-71; enabled: !dialog.service.busy }
            }
            Text { text: "Saved source OT"; color: FluentColors.c("text") }
            DmeComboBox {
                id: sourceList; width: parent.width; enabled: !dialog.service.busy
                model: ["New source..."].concat(dialog.sources.map(s=>s.name))
                onActivated: index => dialog.selectSource(index-1)
            }
            DmeTextField { id: sourceName; width: parent.width; placeholderText: "Source name"; enabled: !dialog.service.busy }
            Text { text: "Source map (.otbm)"; color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceMap; width: parent.width-76; enabled: !dialog.service.busy }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=0;filePicker.open()} }
            }
            Text { text: "Source catalogue profile (.json)"; color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceProfile; width: parent.width-76; enabled: !dialog.service.busy }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=1;filePicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: "Save source"; enabled: !dialog.service.busy; onClicked: dialog.storeSource() }
                DmeButton {
                    text: "Remove saved reference"; enabled: !dialog.service.busy && dialog.selected >= 0
                    onClicked: {
                        dialog.sources = dialog.sources.filter((s,i)=>i!==dialog.selected);
                        dialog.selectSource(-1); dialog.remember();
                        dialog.notice="Reference removed. No source file deleted.";
                    }
                }
            }
            Text { text: "BBTK target catalogue profile (.json)"; color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: targetProfile; width: parent.width-76; enabled: !dialog.service.busy }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=2;filePicker.open()} }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Source rectangle (inclusive world coordinates; same X/Y on each floor)."
            }
            Flow {
                width: parent.width; spacing: 8
                Column {
                    spacing: 3
                    Text { text: "X1"; color: FluentColors.c("text") }
                    DmeSpinBox { id: x1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy }
                }
                Column {
                    spacing: 3
                    Text { text: "Y1"; color: FluentColors.c("text") }
                    DmeSpinBox { id: y1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy }
                }
                Column {
                    spacing: 3
                    Text { text: "X2"; color: FluentColors.c("text") }
                    DmeSpinBox { id: x2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy }
                }
                Column {
                    spacing: 3
                    Text { text: "Y2"; color: FluentColors.c("text") }
                    DmeSpinBox { id: y2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy }
                }
            }
            Row {
                spacing: 8
                Text { text: "Z Start"; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: topField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy }
                Text { text: "Z End"; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: bottomField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: "Scan region"; enabled: !dialog.service.busy && topField.value <= bottomField.value
                    onClicked: {
                        dialog.remember();
                        dialog.notice = "";
                        dialog.service.start({repository:repoField.text, python:pythonField.text, map:sourceMap.text,
                            sourceProfile:sourceProfile.text, targetProfile:targetProfile.text,
                            rect:[x1.value,y1.value,x2.value,y2.value], top:topField.value, bottom:bottomField.value});
                    }
                }
                DmeButton { text: "Cancel scan"; enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton {
                    text: "Copy full JSON report"; enabled: dialog.service.hasReport && !dialog.service.busy
                    onClicked: dialog.notice = dialog.service.copyReport() ? "Report copied." : "No report copied."
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: dialog.notice
                visible: text.length > 0
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: dialog.service.status
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: dialog.service.summary
            }
            DmeButton { text: "Close"; enabled: !dialog.service.busy; onClicked: dialog.close() }
        }
    }
}
