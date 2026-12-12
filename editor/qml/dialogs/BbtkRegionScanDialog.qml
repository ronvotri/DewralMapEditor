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
        questSourceRoot.text = entry.questRoot || "";
        sourceList.currentIndex = index + 1;
        notice = "";
        service.clearReport();
        service.clearPreview();
    }
    function remember() {
        settings.bbtkRegionSourcesJson = JSON.stringify({schema:1, sources:sources,
            repository:repoField.text, python:pythonField.text, targetProfile:targetProfile.text,
            questTargetRoot:questTargetRoot.text});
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
        const row = {name:name, map:sourceMap.text.trim(), profile:sourceProfile.text.trim(),
            questRoot:questSourceRoot.text.trim()};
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
        questTargetRoot.text = typeof config.questTargetRoot === "string" ? config.questTargetRoot : "";
        selectSource(sources.length > 0 ? 0 : -1);
    }
    onClosed: { if (service.busy) service.cancel(); remember() }
    FolderDialog {
        id: repoPicker
        onAccepted: repoField.text = selectedFolder.toString()
    }
    FolderDialog {
        id: assetScratchPicker
        onAccepted: scratchField.text=selectedFolder.toString()
    }
    FolderDialog {
        id: geometryScratchPicker
        onAccepted: geometryScratchField.text=selectedFolder.toString()
    }
    FolderDialog {
        id: questRootPicker
        property bool targetRoot: false
        onAccepted: {
            if (targetRoot) questTargetRoot.text=selectedFolder.toString();
            else questSourceRoot.text=selectedFolder.toString();
        }
    }
    function geometryConfiguration() {
        return {repository:repoField.text,python:pythonField.text,map:sourceMap.text,
            sourceProfile:sourceProfile.text,targetProfile:targetProfile.text,targetMap:targetMap.text,
            rect:[x1.value,y1.value,x2.value,y2.value],top:topField.value,bottom:bottomField.value,
            anchor:[destX.value,destY.value,destZ.value],geometryScratch:geometryScratchField.text,
            confirmGeometryOnly:geometryConfirm.checked,allowEquivalentRemap:remapConfirm.checked};
    }
    function assetConfiguration() {
        return {repository:repoField.text,python:pythonField.text,map:sourceMap.text,
            sourceProfile:sourceProfile.text,targetProfile:targetProfile.text,targetMap:targetMap.text,
            rect:[x1.value,y1.value,x2.value,y2.value],top:topField.value,bottom:bottomField.value,
            scratchRoot:scratchField.text,confirmAssetSync:assetConfirm.checked};
    }
    FileDialog {
        id: filePicker
        property int destination: 0
        nameFilters: destination === 0 || destination === 3 ? ["OTBM maps (*.otbm)"] : ["Scanner profiles (*.json)"]
        onAccepted: {
            if (destination === 0) sourceMap.text = selectedFile.toString();
            else if (destination === 1) sourceProfile.text = selectedFile.toString();
            else if (destination === 2) targetProfile.text = selectedFile.toString();
            else if (destination === 3) targetMap.text = selectedFile.toString();
        }
    }
    DmeDialog {
        id: previewDialog
        title: "Source map — read-only preview"
        movable: false
        width: Math.min(820, Math.max(1, dialog.viewportWidth-20))
        height: Math.min(790, Math.max(1, dialog.viewportHeight-20))
        property int viewX: 0
        property int viewY: 0
        property int viewZ: 7
        property int side: 48
        property var picked: []
        onViewXChanged: picked=[]
        onViewYChanged: picked=[]
        onViewZChanged: picked=[]
        onSideChanged: picked=[]
        readonly property var bounds: dialog.service.previewRect
        readonly property bool current: !dialog.service.busy && dialog.service.previewFloor === viewZ
            && bounds.length === 4 && bounds[0] === viewX && bounds[1] === viewY
            && bounds[2] === viewX+side-1 && bounds[3] === viewY+side-1
            && previewImage.status === Image.Ready
        function refresh() {
            if (dialog.service.busy) return;
            viewX = Math.max(0,Math.min(65536-side,viewX));
            viewY = Math.max(0,Math.min(65536-side,viewY));
            picked = [];
            dialog.service.startPreview({repository:repoField.text, python:pythonField.text,
                map:sourceMap.text, sourceProfile:sourceProfile.text,
                rect:[viewX,viewY,viewX+side-1,viewY+side-1],top:viewZ,bottom:viewZ});
        }
        function pan(dx,dy) {
            viewX += dx; viewY += dy;
            refresh();
        }
        function choose(a,b,c,d) {
            const clamp = (n,max) => Math.max(0,Math.min(max-1,Math.floor(n)));
            const sx=clamp(a*side/previewImage.width,side), sy=clamp(b*side/previewImage.height,side);
            const ex=clamp(c*side/previewImage.width,side), ey=clamp(d*side/previewImage.height,side);
            picked=[viewX+Math.min(sx,ex),viewY+Math.min(sy,ey),
                    viewX+Math.max(sx,ex),viewY+Math.max(sy,ey)];
        }
        onOpened: refresh()
        onClosed: { if(dialog.service.busy) dialog.service.cancel() }
        contentItem: Column {
            id: previewForm
            spacing: 7
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Browse one floor at a time. Drag a rectangle to set X/Y, then choose the full Z range in the manager. Static source art; pink marks unresolved objects."
            }
            Flow {
                width: parent.width; spacing: 6
                Text { text: "X"; color: FluentColors.c("text") }
                DmeSpinBox { width: 92; from: 0; to: 65535; value: previewDialog.viewX; enabled: !dialog.service.busy; onValueModified: { previewDialog.viewX=value; value=Qt.binding(()=>previewDialog.viewX); } }
                Text { text: "Y"; color: FluentColors.c("text") }
                DmeSpinBox { width: 92; from: 0; to: 65535; value: previewDialog.viewY; enabled: !dialog.service.busy; onValueModified: { previewDialog.viewY=value; value=Qt.binding(()=>previewDialog.viewY); } }
                Text { text: "Z"; color: FluentColors.c("text") }
                DmeSpinBox { width: 60; from: 0; to: 15; value: previewDialog.viewZ; enabled: !dialog.service.busy; onValueModified: { previewDialog.viewZ=value; value=Qt.binding(()=>previewDialog.viewZ); } }
                DmeComboBox {
                    width: 95; model: ["16 × 16","32 × 32","48 × 48","64 × 64"]; currentIndex: 2
                    enabled: !dialog.service.busy
                    onActivated: i => { previewDialog.side=[16,32,48,64][i]; previewDialog.refresh() }
                }
                DmeButton { text: "Go / Refresh"; enabled: !dialog.service.busy; onClicked: previewDialog.refresh() }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: "←"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(-previewDialog.side/2,0) }
                DmeButton { text: "↑"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(0,-previewDialog.side/2) }
                DmeButton { text: "↓"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(0,previewDialog.side/2) }
                DmeButton { text: "→"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(previewDialog.side/2,0) }
                DmeButton {
                    text: "Floor start"; enabled: !dialog.service.busy && dialog.service.previewBounds.length===4
                    onClicked: {
                        previewDialog.viewX=dialog.service.previewBounds[0]; previewDialog.viewY=dialog.service.previewBounds[1];
                        previewDialog.refresh();
                    }
                }
                DmeComboBox {
                    width: Math.min(250,previewForm.width)
                    model: ["Jump to Town..."].concat(dialog.service.previewTowns.map(t=>t.name+" (Z"+t.z+")"))
                    currentIndex: 0
                    enabled: !dialog.service.busy && dialog.service.previewTowns.length>0
                    onActivated: i => {
                        if(i<=0) return;
                        const town=dialog.service.previewTowns[i-1];
                        previewDialog.viewX=town.x-previewDialog.side/2;
                        previewDialog.viewY=town.y-previewDialog.side/2;
                        previewDialog.viewZ=town.z;
                        previewDialog.refresh();
                    }
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: dialog.service.previewInfo || dialog.service.status
            }
            Rectangle {
                id: previewFrame
                width: parent.width
                height: Math.max(80, Math.min(parent.width, previewDialog.availableHeight-210))
                color: "#1a1e22"; clip: true
                Image {
                    id: previewImage
                    anchors.centerIn: parent
                    width: Math.min(parent.width,parent.height)
                    height: width
                    cache: false; smooth: false
                    fillMode: Image.Stretch
                    source: dialog.service.previewUrl
                    opacity: previewDialog.current ? 1 : 0.45
                    Rectangle {
                        visible: previewDialog.current && previewDialog.picked.length===4
                        color: "#405ba9f5"; border.color: "#ffd166"; border.width: 2
                        x: visible ? (previewDialog.picked[0]-previewDialog.viewX)*previewImage.width/previewDialog.side : 0
                        y: visible ? (previewDialog.picked[1]-previewDialog.viewY)*previewImage.height/previewDialog.side : 0
                        width: visible ? (previewDialog.picked[2]-previewDialog.picked[0]+1)*previewImage.width/previewDialog.side : 0
                        height: visible ? (previewDialog.picked[3]-previewDialog.picked[1]+1)*previewImage.height/previewDialog.side : 0
                    }
                    MouseArea {
                        anchors.fill: parent
                        enabled: previewDialog.current
                        preventStealing: true
                        cursorShape: Qt.CrossCursor
                        property real startX: 0
                        property real startY: 0
                        onPressed: mouse => {
                            startX=mouse.x;startY=mouse.y;
                            previewDialog.choose(startX,startY,mouse.x,mouse.y);
                        }
                        onPositionChanged: mouse => { if(pressed) previewDialog.choose(startX,startY,mouse.x,mouse.y); }
                        onReleased: mouse => previewDialog.choose(startX,startY,mouse.x,mouse.y)
                    }
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: previewDialog.current && previewDialog.picked.length===4
                    ? "Selected X/Y: "+previewDialog.picked.join(", ") : "Drag on the loaded preview."
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: "Use selected rectangle"
                    enabled: previewDialog.current && previewDialog.picked.length===4
                    onClicked: {
                        x1.value=previewDialog.picked[0]; y1.value=previewDialog.picked[1];
                        x2.value=previewDialog.picked[2]; y2.value=previewDialog.picked[3];
                        // Keep a pre-selected multi-floor range if it already includes the viewed Z.
                        if(previewDialog.viewZ<topField.value || previewDialog.viewZ>bottomField.value) {
                            topField.value=previewDialog.viewZ; bottomField.value=previewDialog.viewZ;
                        }
                        dialog.service.clearReport();
                        previewDialog.close();
                    }
                }
                DmeButton { text: "Cancel job"; enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton { text: "Close preview"; onClicked: previewDialog.close() }
            }
        }
    }
    BbtkQuestBuilderDialog {
        id: builder
        service: dialog.service
        viewportWidth: dialog.viewportWidth
        viewportHeight: dialog.viewportHeight
    }
    function openQuestBuilder(referenceId) {
        builder.configuration = {repository:repoField.text,python:pythonField.text,targetMap:targetMap.text};
        builder.pasteAnchor = [destX.value,destY.value,destZ.value];
        if (referenceId.length) builder.referenceId = referenceId;
        builder.open();
    }
    DmeDialog {
        id: questViewer
        title: "Quest Reference Manager"
        movable: false
        width: Math.min(860, Math.max(1, dialog.viewportWidth-20))
        height: Math.min(710, Math.max(1, dialog.viewportHeight-20))
        property string selectedId: ""
        readonly property var entries: dialog.service.hasQuestReport
            ? dialog.service.findQuestReferences(questSearch.text,["all","uid","aid","conflicts"][questFilter.currentIndex] || "all") : []
        onOpened: {
            selectedId="";
            questSearch.text="";
            questFilter.currentIndex=0;
        }
        onEntriesChanged: {
            if (!entries.some(row=>row.id===selectedId))
                selectedId=entries.length>0 ? entries[0].id : "";
        }
        contentItem: Column {
            spacing: 6
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text"); textFormat: Text.PlainText
                text: "REFERENCE ONLY — no scripts executed or quests activated. AID/UID belong to source; destination coordinates are proposals."
            }
            DmeTextField {
                id: questSearch; width: parent.width
                placeholderText: "Search name, UID:55000, AID:20, SID:100, position or script..."
            }
            DmeComboBox {
                id: questFilter; width: parent.width
                model: ["All references","Has UID","Has AID","ID conflicts / reuse"]
            }
            Text {
                width: parent.width; color: FluentColors.c("text")
                text: questViewer.entries.length+" / "+dialog.service.questReferenceCount+" references"
            }
            ListView {
                id: questList
                width: parent.width; height: Math.max(50,Math.min(220,questViewer.availableHeight*0.31))
                clip: true; spacing: 2
                model: questViewer.entries
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: questRowDelegate
                    required property var modelData
                    width: questList.width; height: 64
                    color: questViewer.selectedId===modelData.id ? "#35495a" : "transparent"
                    border.color: questViewer.selectedId===modelData.id ? "#7190a9" : "#50565e"
                    radius: 4
                    Column {
                        anchors.fill: parent; anchors.margins: 5
                        spacing: 1
                        Text {
                            width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText
                            color: FluentColors.c("text"); font.bold: true
                            text: (questRowDelegate.modelData.conflict ? "⚠ " : "")+questRowDelegate.modelData.name
                        }
                        Text { width: parent.width; elide: Text.ElideRight; color: FluentColors.c("text"); textFormat: Text.PlainText; text: questRowDelegate.modelData.ids }
                        Text { width: parent.width; elide: Text.ElideRight; color: FluentColors.c("text"); textFormat: Text.PlainText; text: questRowDelegate.modelData.location }
                    }
                    MouseArea { anchors.fill: parent; onClicked: questViewer.selectedId=questRowDelegate.modelData.id }
                }
            }
            ScrollView {
                id: questDetailScroll
                width: parent.width
                height: Math.max(60,questViewer.availableHeight-questList.height-questViewer.availableHeight*0.20-115)
                clip: true
                TextArea {
                    readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                    color: FluentColors.c("text")
                    text: dialog.service.hasQuestReport && questViewer.selectedId.length
                        ? dialog.service.questDetail(questViewer.selectedId)
                        : "Select a quest reference."
                }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: "Copy source XYZ"; enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyQuestPosition(questViewer.selectedId,false) ? "Source X,Y,Z copied." : "No position copied."
                }
                DmeButton {
                    text: "Copy candidate XYZ"; enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyQuestPosition(questViewer.selectedId,true) ? "Candidate X,Y,Z copied (not activated)." : "No position copied."
                }
                DmeButton {
                    text: "Copy full JSON"; enabled: dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyReport() ? "Reference JSON copied." : "No report copied."
                }
                DmeButton {
                    text: "Draft a quest from reference"
                    enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: {
                        const reference=questViewer.selectedId;
                        questViewer.close();
                        dialog.openQuestBuilder(reference);
                    }
                }
                DmeButton { text: "Close"; onClicked: questViewer.close() }
            }
            Text {
                width: parent.width; color: FluentColors.c("text"); wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: dialog.notice
            }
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
                text: "Source and target use separate explicit JSON profiles (legacy 854 RGB/16-bit). Scan and preview are read-only. Asset Sync may create a separately confirmed scratch candidate; it never changes the active map or client."
            }
            Text { text: "Trusted local BBTK checkout (contains tools/smart-region-scan.py)"; color: FluentColors.c("text"); width: parent.width; wrapMode: Text.WordWrap }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: repoField; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearReport(); dialog.service.clearPreview() } }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: repoPicker.open() }
            }
            Row {
                width: parent.width; spacing: 6
                Text { text: "Python"; width: 65; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeTextField { id: pythonField; width: parent.width-71; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearReport(); dialog.service.clearPreview() } }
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
                DmeTextField { id: sourceMap; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearPreview(); dialog.service.clearReport() } }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=0;filePicker.open()} }
            }
            Text { text: "Source catalogue profile (.json)"; color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceProfile; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearPreview(); dialog.service.clearReport() } }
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
                DmeTextField { id: targetProfile; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: dialog.service.clearPlan() }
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
                    DmeSpinBox { id: x1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: "Y1"; color: FluentColors.c("text") }
                    DmeSpinBox { id: y1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: "X2"; color: FluentColors.c("text") }
                    DmeSpinBox { id: x2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: "Y2"; color: FluentColors.c("text") }
                    DmeSpinBox { id: y2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
            }
            Row {
                spacing: 8
                Text { text: "Z Start"; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: topField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                Text { text: "Z End"; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: bottomField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: "View source map..."; enabled: !dialog.service.busy && sourceMap.text.length>0 && sourceProfile.text.length>0
                    onClicked: {
                        previewDialog.viewX = x1.value;
                        previewDialog.viewY = y1.value;
                        previewDialog.viewZ = topField.value;
                        previewDialog.open();
                    }
                }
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
                DmeButton {
                    text: "Smart Copy — prepare package";
                    enabled: !dialog.service.busy && sourceMap.text.length>0 && sourceProfile.text.length>0
                        && topField.value<=bottomField.value && x1.value<=x2.value && y1.value<=y2.value
                    onClicked: {
                        dialog.remember();
                        dialog.notice="";
                        dialog.service.startPackage({repository:repoField.text,python:pythonField.text,
                            map:sourceMap.text,sourceProfile:sourceProfile.text,
                            rect:[x1.value,y1.value,x2.value,y2.value],top:topField.value,bottom:bottomField.value});
                    }
                }
                DmeButton {
                    text: "Copy package JSON";
                    enabled: dialog.service.hasPackage && !dialog.service.busy
                    onClicked: dialog.notice=dialog.service.copyPackage()
                        ? "Inert package copied to OS clipboard. No map pasted."
                        : "No package copied."
                }
                DmeButton { text: "Cancel job"; enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton {
                    text: dialog.service.hasPlan ? "Copy paste plan JSON" : dialog.service.hasAssetPlan ? "Copy asset plan JSON" : dialog.service.hasQuestReport ? "Copy quest reference JSON" : "Copy full JSON report"; enabled: dialog.service.hasReport && !dialog.service.busy
                    onClicked: dialog.notice = dialog.service.copyReport() ? "Report copied." : "No report copied."
                }
            }
            Rectangle {
                width: parent.width; height: 1; color: "#50565e"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: "Smart Paste Preview — saved destination only"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Choose a separate saved copy of the BBTK map. The preview reads the disk version; unsaved editor changes are not included. No map or assets will be written."
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: targetMap; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: "Saved destination map (.otbm)"
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=3;filePicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 8
                Column {
                    spacing: 3
                    Text { text: "Target X"; color: FluentColors.c("text") }
                    DmeSpinBox { id: destX; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
                Column {
                    spacing: 3
                    Text { text: "Target Y"; color: FluentColors.c("text") }
                    DmeSpinBox { id: destY; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
                Column {
                    spacing: 3
                    Text { text: "Target top Z"; color: FluentColors.c("text") }
                    DmeSpinBox { id: destZ; width: 110; from: 0; to: 15; value: 7; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Policy: EMPTY_ONLY. Existing tiles are not overwritten. Prepare Smart Copy first. Adjust destination and run the plan again as needed."
            }
            DmeButton {
                text: "Smart Paste Preview — check destination"
                enabled: !dialog.service.busy && dialog.service.hasPackage
                    && targetMap.text.length>0 && targetProfile.text.length>0
                onClicked: {
                    dialog.notice="";
                    geometryConfirm.checked=false;
                    remapConfirm.checked=false;
                    restoreConfirm.checked=false;
                    dialog.service.startPlan({repository:repoField.text,python:pythonField.text,
                        map:sourceMap.text,sourceProfile:sourceProfile.text,
                        targetProfile:targetProfile.text,targetMap:targetMap.text,
                        rect:[x1.value,y1.value,x2.value,y2.value],top:topField.value,bottom:bottomField.value,
                        anchor:[destX.value,destY.value,destZ.value]});
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: "Quest Reference Manager"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Optional local OT roots: only actions.xml, quests.xml and matched Lua hashes are read. Without roots, inspect map IDs and coordinates only. Source roots can be saved with the OT reference above."
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: questSourceRoot; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: "Optional source OT root"
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {questRootPicker.targetRoot=false;questRootPicker.open()} }
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: questTargetRoot; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: "Optional target OT root"
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: {questRootPicker.targetRoot=true;questRootPicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: "Scan quest references"
                    enabled: !dialog.service.busy && dialog.service.hasPackage && targetMap.text.length>0 && targetProfile.text.length>0
                    onClicked: {
                        const config=dialog.geometryConfiguration();
                        config.sourceRoot=questSourceRoot.text;
                        config.targetRoot=questTargetRoot.text;
                        dialog.notice="";
                        dialog.service.startQuestReference(config);
                    }
                }
                DmeButton {
                    text: "Open reference viewer ("+dialog.service.questReferenceCount+")"
                    enabled: !dialog.service.busy && dialog.service.hasQuestReport
                    onClicked: {dialog.notice="";questViewer.open()}
                }
            }
            DmeButton {
                text: "Open Quest Builder — draft authoring"
                enabled: !dialog.service.busy && targetMap.text.trim().length>0
                onClicked: dialog.openQuestBuilder("")
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: "Smart Paste Transaction — disposable map"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Requires a fresh destination plan without overlaps, missing assets or pending metadata. Static geometry only. Select a separate map scratch directory (not the asset candidate input directory). No live map editing."
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: geometryScratchField; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: "Existing isolated MAP scratch directory"
                    onTextChanged: geometryConfirm.checked=false
                }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: geometryScratchPicker.open() }
            }
            DmeCheckBox {
                id: geometryConfirm
                text: "Confirm rights and disposable geometry-only paste."
                enabled: dialog.service.canStageGeometry
                onClicked: checked=!checked
            }
            DmeCheckBox {
                id: remapConfirm
                text: "Allow verified equivalent cross-profile static IDs."
                enabled: dialog.service.canStageGeometry
                onClicked: checked=!checked
            }
            DmeButton {
                text: "Create map backup + candidate"
                enabled: dialog.service.canStageGeometry && geometryConfirm.checked && geometryScratchField.text.trim().length>0
                onClicked: {
                    const config=dialog.geometryConfiguration();
                    geometryConfirm.checked=false; remapConfirm.checked=false;
                    restoreConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.stageGeometry(config);
                }
            }
            DmeCheckBox {
                id: restoreConfirm
                text: "Create a separate restored copy; keep candidate."
                enabled: dialog.service.canRestoreGeometry
                onClicked: checked=!checked
            }
            DmeButton {
                text: "Restore verified backup copy"
                enabled: dialog.service.canRestoreGeometry && restoreConfirm.checked
                onClicked: {
                    restoreConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.restoreGeometry(true);
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Restore applies to the last verified map transaction in this session. Changing inputs or starting another job clears its reference, not its files. Never activate interrupted or unverified output."
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: "Asset Sync Manager — disposable catalogue"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "Preview missing static assets using the current Smart Copy package and saved destination. Existing IDs stay unchanged. Stage only to a separate scratch directory, never Working-World."
            }
            DmeButton {
                text: "Preview asset sync"
                enabled: !dialog.service.busy && dialog.service.hasPackage && targetMap.text.length>0 && targetProfile.text.length>0
                onClicked: {
                    assetConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.startAssetPlan(dialog.assetConfiguration());
                }
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: scratchField; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: "Existing isolated scratch directory"
                    onTextChanged: assetConfirm.checked=false
                }
                DmeButton { text: "Browse"; width: 70; enabled: !dialog.service.busy; onClicked: assetScratchPicker.open() }
            }
            DmeCheckBox {
                id: assetConfirm
                text: "I confirm source rights and disposable output only."
                enabled: dialog.service.canStageAssets
                onClicked: checked=!checked
            }
            DmeButton {
                text: "Create asset backup + candidate"
                enabled: dialog.service.canStageAssets && assetConfirm.checked && scratchField.text.trim().length>0
                onClicked: {
                    const config=dialog.assetConfiguration();
                    assetConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.stageAssets(config);
                }
            }
            DmeButton {
                text: "Use candidate profile for next preview"
                enabled: !dialog.service.busy && dialog.service.candidateProfile.length>0
                onClicked: {
                    const candidate=dialog.service.candidateProfile;
                    targetProfile.text=candidate;
                    dialog.notice="Candidate selected for planning only. Run Smart Paste Preview again; do not activate the catalogue.";
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: "No automatic activation. A stopped stage may leave isolated scratch output; inspect it before reuse."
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
