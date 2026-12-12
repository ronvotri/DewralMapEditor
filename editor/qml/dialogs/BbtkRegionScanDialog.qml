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
    title: qsTranslate("Studio", "Source OT Manager / Smart Region Scan")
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
            notice = qsTranslate("Studio", "Enter a name, source map and source profile.");
            return;
        }
        if (sources.some((s,i) => i !== selected && s.name.toLowerCase() === name.toLowerCase())) {
            notice = qsTranslate("Studio", "Source name already exists.");
            return;
        }
        let rows = sources.slice();
        const row = {name:name, map:sourceMap.text.trim(), profile:sourceProfile.text.trim(),
            questRoot:questSourceRoot.text.trim()};
        if (selected < 0) {
            if (rows.length >= 100) { notice = qsTranslate("Studio", "Source registry limit: 100."); return; }
            rows.push(row);
        } else rows[selected] = row;
        const index = selected < 0 ? rows.length-1 : selected;
        sources = rows;
        selectSource(index);
        remember();
        notice = qsTranslate("Studio", "Saved local source reference. File compatibility is not verified yet.");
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
        title: zoneTarget ? qsTranslate("Studio", "Saved target map — select zone") : qsTranslate("Studio", "Source map — read-only preview")
        property bool zoneTarget: false
        movable: false
        width: Math.min(820, Math.max(1, dialog.viewportWidth-20))
        height: Math.min(790, Math.max(1, dialog.viewportHeight-20))
        property int viewX: 0
        property int viewY: 0
        property int viewZ: 7
        property int side: 48
        property var picked: []
        property bool brushMode: false
        property bool brushErase: false
        property int brushSize: 1
        property var strokeLast: null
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
                map:zoneTarget?targetMap.text:sourceMap.text, sourceProfile:zoneTarget?targetProfile.text:sourceProfile.text,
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
        function paintAt(px,py,start) {
            if(!current||!zoneTarget||!brushMode)return;
            const cx=viewX+Math.max(0,Math.min(side-1,Math.floor(px*side/previewImage.width)));
            const cy=viewY+Math.max(0,Math.min(side-1,Math.floor(py*side/previewImage.height)));
            if(start)strokeLast=null;
            if(zoneDialog.paintStroke(strokeLast,[cx,cy,viewZ],brushSize,brushErase))strokeLast=[cx,cy,viewZ];
        }
        onOpened: {brushMode=zoneTarget&&zoneDialog.brushActive;strokeLast=null;refresh();}
        onClosed: {strokeLast=null;if(dialog.service.busy) dialog.service.cancel() }
        contentItem: Column {
            id: previewForm
            spacing: 7
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Browse one floor at a time. Drag a rectangle to set X/Y, then choose the full Z range in the manager. Static source art; pink marks unresolved objects.")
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
                DmeButton { text: qsTranslate("Studio", "Go / Refresh"); enabled: !dialog.service.busy; onClicked: previewDialog.refresh() }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: "←"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(-previewDialog.side/2,0) }
                DmeButton { text: "↑"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(0,-previewDialog.side/2) }
                DmeButton { text: "↓"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(0,previewDialog.side/2) }
                DmeButton { text: "→"; enabled: !dialog.service.busy; onClicked: previewDialog.pan(previewDialog.side/2,0) }
                DmeButton {
                    text: qsTranslate("Studio", "Floor start"); enabled: !dialog.service.busy && dialog.service.previewBounds.length===4
                    onClicked: {
                        previewDialog.viewX=dialog.service.previewBounds[0]; previewDialog.viewY=dialog.service.previewBounds[1];
                        previewDialog.refresh();
                    }
                }
                DmeComboBox {
                    width: Math.min(250,previewForm.width)
                    model: [qsTranslate("Studio", "Jump to Town...")].concat(dialog.service.previewTowns.map(t=>t.name+" (Z"+t.z+")"))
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
                text: qsTranslate("StudioMessage", dialog.service.previewInfo) || qsTranslate("StudioMessage", dialog.service.status)
            }
            Flow {
                visible: previewDialog.zoneTarget
                width: parent.width;spacing: 6
                DmeCheckBox { text:qsTranslate("Studio", "Zone Brush");checked:previewDialog.brushMode;enabled:!dialog.service.busy
                    onClicked:{previewDialog.brushMode=!previewDialog.brushMode;previewDialog.picked=[];previewDialog.strokeLast=null}
                }
                DmeComboBox { width:85;model:["1 x 1","3 x 3","5 x 5"];enabled:previewDialog.brushMode
                    onActivated:i=>previewDialog.brushSize=[1,3,5][i] }
                DmeCheckBox { text:qsTranslate("Studio", "Eraser");checked:previewDialog.brushErase;enabled:previewDialog.brushMode
                    onClicked:previewDialog.brushErase=!previewDialog.brushErase }
                DmeButton { text:qsTranslate("Studio", "Undo stroke");enabled:previewDialog.brushMode&&zoneDialog.brushHistory.length>0
                    onClicked:zoneDialog.undoBrush() }
                DmeButton { text:qsTranslate("Studio", "Clear brush");enabled:previewDialog.brushMode&&zoneDialog.brushRuns.length>0
                    onClicked:zoneDialog.setBrush([]) }
                Text { color:FluentColors.c("text");text:zoneDialog.brushCellCount+qsTranslate("Studio", " painted cells") }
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
                    Canvas {
                        anchors.fill: parent
                        visible:previewDialog.current&&previewDialog.zoneTarget&&previewDialog.brushMode
                        property var runs:zoneDialog.brushRuns
                        property var viewport:[previewDialog.viewX,previewDialog.viewY,previewDialog.viewZ,previewDialog.side]
                        onRunsChanged:requestPaint()
                        onViewportChanged:requestPaint()
                        onWidthChanged:requestPaint()
                        onHeightChanged:requestPaint()
                        onVisibleChanged:requestPaint()
                        onPaint:{
                            const ctx=getContext("2d");ctx.clearRect(0,0,width,height);
                            if(!visible)return;
                            const [vx,vy,vz,side]=viewport,s=width/side;
                            ctx.fillStyle=zoneDialog.kind==="arena"?"#99e6a34f":zoneDialog.kind==="no-landing"?"#999970d6":"#9944cc88";
                            for(const [z,y,a,b] of runs){
                                if(z!==vz||y<vy||y>=vy+side||b<vx||a>=vx+side)continue;
                                const x1=Math.max(vx,a),x2=Math.min(vx+side-1,b);
                                ctx.fillRect((x1-vx)*s,(y-vy)*s,(x2-x1+1)*s,s);
                            }
                        }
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
                            if(previewDialog.zoneTarget&&previewDialog.brushMode){zoneDialog.beginBrushStroke();previewDialog.paintAt(mouse.x,mouse.y,true)}
                            else previewDialog.choose(startX,startY,mouse.x,mouse.y);
                        }
                        onPositionChanged: mouse => { if(pressed){if(previewDialog.zoneTarget&&previewDialog.brushMode)previewDialog.paintAt(mouse.x,mouse.y,false);else previewDialog.choose(startX,startY,mouse.x,mouse.y)} }
                        onReleased: mouse => {if(previewDialog.zoneTarget&&previewDialog.brushMode){previewDialog.paintAt(mouse.x,mouse.y,false);previewDialog.strokeLast=null}else previewDialog.choose(startX,startY,mouse.x,mouse.y)}
                    }
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: previewDialog.current && previewDialog.picked.length===4
                    ? qsTranslate("Studio", "Selected X/Y: ")+previewDialog.picked.join(", ") : qsTranslate("Studio", "Drag on the loaded preview.")
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text:qsTranslate("Studio", "Use painted cells");visible:previewDialog.zoneTarget&&previewDialog.brushMode
                    enabled:!dialog.service.busy&&zoneDialog.brushRuns.length>0
                    onClicked:{zoneDialog.viewFloor=zoneDialog.floors.includes(previewDialog.viewZ)?previewDialog.viewZ:zoneDialog.floors[0];previewDialog.close()}
                }
                DmeButton {
                    text: qsTranslate("Studio", "Use selected rectangle")
                    visible:!previewDialog.zoneTarget||!previewDialog.brushMode
                    enabled: previewDialog.current && previewDialog.picked.length===4
                    onClicked: {
                        if(previewDialog.zoneTarget){
                            zoneDialog.clearBrush();
                            zoneDialog.rect=previewDialog.picked.slice();
                            if(!zoneDialog.floors.includes(previewDialog.viewZ))zoneDialog.floors=[previewDialog.viewZ];
                            zoneDialog.viewFloor=previewDialog.viewZ;
                            previewDialog.close();
                            return;
                        }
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
                DmeButton { text: qsTranslate("Studio", "Cancel job"); enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton { text: qsTranslate("Studio", "Close preview"); onClicked: previewDialog.close() }
            }
        }
    }
    DmeDialog {
        id: zoneDialog
        title: qsTranslate("Studio", "Zone Editor — Protection / Arena / No Landing")
        movable: false
        width: Math.min(850,Math.max(1,dialog.viewportWidth-24))
        height: Math.min(800,Math.max(1,dialog.viewportHeight-24))
        property var rect: [0,0,15,15]
        property var floors: [7]
        property bool brushActive: false
        property var brushRuns: []
        property var brushHistory: []
        readonly property int brushCellCount: brushRuns.reduce((sum,r)=>sum+r[3]-r[2]+1,0)
        property int viewFloor: 7
        property string notice: ""
        readonly property string kind: ["","protection","arena","no-landing"][zoneKind.currentIndex] || ""
        readonly property var configuration: ({
            repository:repoField.text,python:pythonField.text,targetMap:targetMap.text,
            rect:rect.slice(),floors:floors.slice(),brushActive:brushActive,brushRuns:brushRuns.map(r=>r.slice()),kind:kind,
            operation:kind?(kind==="protection"&&zoneOperation.currentIndex===1?"remove":"add"):"",
            key:kind?zoneKey.text.trim():""})
        readonly property bool current: dialog.service.hasZoneReport && !dialog.service.busy
            && dialog.service.currentZoneReport(configuration)
        property string librarySha: ""
        property bool inspectingLibrary: false
        readonly property bool canAddOverlay: current && (kind==="arena"||kind==="no-landing")
            && Number(totals.decisions?.BLOCKED||0)===0 && Number(totals.decisions?.OVERLAY_CANDIDATE||0)>0
        readonly property bool canApply: current && dialog.service.canStageZone
        onCanApplyChanged: { if(zoneApplyConfirm)zoneApplyConfirm.checked=false; }
        onConfigurationChanged: { if(zoneApplyConfirm)zoneApplyConfirm.checked=false; }
        readonly property var rows: current ? dialog.service.zoneRuns(viewFloor) : []
        readonly property var totals: current ? dialog.service.zoneCounts : ({})
        readonly property real boundingCells: Math.max(0,rect[2]-rect[0]+1)*Math.max(0,rect[3]-rect[1]+1)*floors.length
        readonly property real cellCount: brushActive?brushCellCount:boundingCells
        function beginBrushStroke(){
            brushHistory=brushHistory.concat([brushRuns.map(r=>r.slice())]).slice(-32);
        }
        function setBrush(runs){
            brushActive=true;brushRuns=runs;
            if(!runs.length)return;
            let ax=65535,ay=65535,bx=0,by=0,zs=[];
            for(const [z,y,a,b] of runs){ax=Math.min(ax,a);ay=Math.min(ay,y);bx=Math.max(bx,b);by=Math.max(by,y);if(!zs.includes(z))zs.push(z)}
            rect=[ax,ay,bx,by];floors=zs;viewFloor=zs.includes(viewFloor)?viewFloor:zs[0];
        }
        function undoBrush(){
            if(!brushHistory.length)return;
            const next=brushHistory[brushHistory.length-1];brushHistory=brushHistory.slice(0,-1);setBrush(next);
        }
        function clearBrush(){brushActive=false;brushRuns=[];brushHistory=[]}
        function paintStroke(previous,next,size,erase){
            const selected=new Set();
            for(const [z,y,a,b] of brushRuns)for(let x=a;x<=b;x++)selected.add(z+","+y+","+x);
            const start=previous&&previous[2]===next[2]?previous:next;
            let x=start[0],y=start[1],dx=Math.abs(next[0]-x),dy=-Math.abs(next[1]-y),sx=x<next[0]?1:-1,sy=y<next[1]?1:-1,err=dx+dy;
            const radius=Math.floor(size/2);
            for(;;){
                for(let oy=-radius;oy<=radius;oy++)for(let ox=-radius;ox<=radius;ox++){
                    const xx=x+ox,yy=y+oy;
                    if(xx<previewDialog.viewX||yy<previewDialog.viewY||xx>=previewDialog.viewX+previewDialog.side||yy>=previewDialog.viewY+previewDialog.side)continue;
                    const k=next[2]+","+yy+","+xx;
                    if(erase)selected.delete(k);else selected.add(k);
                }
                if(x===next[0]&&y===next[1])break;
                const e=2*err;if(e>=dy){err+=dy;x+=sx}if(e<=dx){err+=dx;y+=sy}
            }
            if(selected.size>65536){notice=qsTranslate("Studio", "Brush exceeds the cell budget.");return false}
            const points=Array.from(selected).map(k=>k.split(",").map(Number)).sort((a,b)=>a[0]-b[0]||a[1]-b[1]||a[2]-b[2]),runs=[];
            let ax=65535,ay=65535,bx=0,by=0,zs=[];
            for(const [z,y,x] of points){
                ax=Math.min(ax,x);ay=Math.min(ay,y);bx=Math.max(bx,x);by=Math.max(by,y);if(!zs.includes(z))zs.push(z);
                const r=runs[runs.length-1];if(r&&r[0]===z&&r[1]===y&&r[3]+1===x)r[3]=x;else runs.push([z,y,x,x]);
            }
            if(runs.length>512||runs.map(r=>r.join(",")).join(";").length>12000||(bx-ax+1)*(by-ay+1)*zs.length>65536){
                notice=qsTranslate("Studio", "Brush limit: 512 runs / 65536 bounding cells. Stroke refused.");return false;
            }
            setBrush(runs);return true;
        }
        function changeCoordinate(i,n){
            if(brushActive)return;
            const next=rect.slice();next[i]=n;rect=next;
        }
        function changeFloor(z,checked){
            if(brushActive)return;
            let next=floors.filter(n=>n!==z);
            if(checked)next.push(z);
            next.sort((a,b)=>a-b);floors=next;
            if(next.length&&!next.includes(viewFloor))viewFloor=next[0];
        }
        function colorFor(r){
            if(r.decision==="BLOCKED")return "#e65d68";
            if(r.decision==="SET_PZ_BIT")return "#34ae73";
            if(r.decision==="CLEAR_PZ_BIT")return "#54a7d6";
            if(r.decision==="OVERLAY_CANDIDATE"||r.decision==="OVERLAY_VOID")return kind==="arena"?"#dc934d":"#9970d6";
            if(r.state==="PROTECTION")return "#247b53";
            if(r.state==="MISSING")return "#22262b";
            if(r.state==="PLAIN")return "#606974";
            return "#b7435b";
        }
        onClosed: { if(dialog.service.busy)dialog.service.cancel();zoneApplyConfirm.checked=false;zoneRestoreConfirm.checked=false;zoneLibraryConfirm.checked=false;inspectingLibrary=false; }
        Connections {
            target: dialog.service
            function onChanged() {
                if(!dialog.service.busy&&zoneDialog.inspectingLibrary){
                    zoneDialog.inspectingLibrary=false
                    zoneDialog.librarySha=dialog.service.zoneArtifactIsLibrary?dialog.service.zoneArtifactSha:""
                }
            }
        }
        FileDialog {
            id: zoneLibraryPicker
            title: qsTranslate("Studio", "Choose saved Zone Library")
            nameFilters: ["Zone library (*.json)"]
            onAccepted: zoneLibraryFile.text=selectedFile.toString()
        }
        FolderDialog {
            id: zoneLibraryScratchPicker
            title: qsTranslate("Studio", "Choose a separate existing Zone Library scratch directory")
            onAccepted: zoneLibraryScratch.text=selectedFolder.toString()
        }
        FolderDialog {
            id: zoneScratchPicker
            title: qsTranslate("Studio", "Choose a separate existing map scratch directory")
            onAccepted: zoneScratch.text=selectedFolder.toString()
        }
        contentItem: ScrollView {
            id: zoneScroll
            clip: true
            contentWidth: availableWidth
            Column {
                width: zoneScroll.availableWidth
                spacing: 8
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text"); textFormat: Text.PlainText
                    text: qsTranslate("Studio", "Saved target: ")+targetMap.text+qsTranslate("Studio", "\nReview a rectangle. Protection edits create a scratch map copy. Arena / No Landing use a separate candidate library. Unsaved map edits are not included.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Browse saved target map / drag rectangle")
                    enabled: !dialog.service.busy && targetProfile.text.trim().length>0
                    onClicked: {
                        previewDialog.zoneTarget=true;
                        previewDialog.viewX=zoneDialog.rect[0];previewDialog.viewY=zoneDialog.rect[1];
                        previewDialog.viewZ=zoneDialog.viewFloor;previewDialog.open();
                    }
                }
                DmeButton {
                    text:qsTranslate("Studio", "Clear brush / return to rectangle");visible:zoneDialog.brushActive;enabled:!dialog.service.busy
                    onClicked:zoneDialog.clearBrush()
                }
                Text { text: qsTranslate("Studio", "Rectangle (inclusive X1, Y1, X2, Y2)"); color: FluentColors.c("text"); font.bold: true }
                Flow {
                    width: parent.width; spacing: 6
                    Repeater {
                        model: ["X1","Y1","X2","Y2"]
                        delegate: Row {
                            id: coord
                            required property string modelData
                            required property int index
                            spacing: 3
                            Text { text: coord.modelData; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                            DmeSpinBox {
                                width: 96;from: 0;to: 65535;value: zoneDialog.rect[coord.index]
                                enabled: !dialog.service.busy&&!zoneDialog.brushActive
                                onValueModified: { const i=coord.index;zoneDialog.changeCoordinate(i,value);value=Qt.binding(()=>zoneDialog.rect[i]); }
                            }
                        }
                    }
                }
                Text { text: qsTranslate("Studio", "Exact floors (non-contiguous selection allowed)"); color: FluentColors.c("text"); font.bold: true }
                Flow {
                    width: parent.width; spacing: 5
                    Repeater {
                        model: 16
                        delegate: DmeCheckBox {
                            required property int index
                            text: "Z"+index
                            checked: zoneDialog.floors.includes(index)
                            enabled: !dialog.service.busy&&!zoneDialog.brushActive
                            onClicked: zoneDialog.changeFloor(index,!zoneDialog.floors.includes(index))
                        }
                    }
                }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: (zoneDialog.brushActive?qsTranslate("Studio", "Brush: "):qsTranslate("Studio", "Selected: "))+zoneDialog.cellCount+qsTranslate("Studio", " / 65536 cells · floors ")+zoneDialog.floors.join(", ")+(zoneDialog.brushActive?qsTranslate("Studio", " · exact painted cells."):"")
                }
                Flow {
                    width: parent.width;spacing: 6
                    DmeComboBox { id: zoneKind;width: 180;model: [qsTranslate("Studio", "Inspect native flags"),qsTranslate("Studio", "Protection Zone"),qsTranslate("Studio", "Arena"),qsTranslate("Studio", "No Landing")];enabled: !dialog.service.busy }
                    DmeComboBox { id: zoneOperation;width: 112;model: [qsTranslate("Studio", "Add"),qsTranslate("Studio", "Remove")];visible: zoneDialog.kind==="protection";enabled: !dialog.service.busy }
                    DmeTextField { id: zoneKey;width: 180;placeholderText: qsTranslate("Studio", "stable-zone-key");visible: zoneDialog.kind!=="";enabled: !dialog.service.busy }
                    DmeButton {
                        text: zoneDialog.kind?qsTranslate("Studio", "Review zone draft"):qsTranslate("Studio", "Inspect zones")
                        enabled: !dialog.service.busy && zoneDialog.cellCount>0 && zoneDialog.cellCount<=65536
                            && zoneDialog.boundingCells<=65536
                            && zoneDialog.rect[0]<=zoneDialog.rect[2] && zoneDialog.rect[1]<=zoneDialog.rect[3]
                            && (!zoneDialog.kind || /^[a-z0-9][a-z0-9-]{0,47}$/.test(zoneKey.text.trim()))
                        onClicked: {
                            zoneDialog.notice="";
                            dialog.service.startZoneReview(zoneDialog.configuration);
                        }
                    }
                    DmeButton { text: qsTranslate("Studio", "Cancel scan");enabled: dialog.service.busy;onClicked: dialog.service.cancel() }
                }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: zoneDialog.kind==="no-landing"?qsTranslate("Studio", "Draft: block ending Fly in this zone, not walking or flying over."):
                        zoneDialog.kind==="arena"?qsTranslate("Studio", "Draft only: no PvP enabled. Native PZ is a conflict, not erased."):
                        qsTranslate("Studio", "Native legacy PZ bit only. Unknown flags, houses and missing tiles are not silently changed.")
                }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: qsTranslate("StudioMessage", dialog.service.status)+"\n"+(zoneDialog.current||dialog.service.zoneCandidateMap.length?qsTranslate("StudioMessage", dialog.service.summary):qsTranslate("Studio", "Review the current selection after changing inputs."))
                }
                Flow {
                    visible: zoneDialog.current;width: parent.width;spacing: 6
                    Text { text: qsTranslate("Studio", "Evidence floor:");color: FluentColors.c("text");anchors.verticalCenter: parent.verticalCenter }
                    DmeComboBox {
                        width: 95;model: zoneDialog.floors.map(z=>"Z"+z)
                        currentIndex: Math.max(0,zoneDialog.floors.indexOf(zoneDialog.viewFloor))
                        onActivated: i => {zoneDialog.viewFloor=zoneDialog.floors[i];currentIndex=Qt.binding(()=>Math.max(0,zoneDialog.floors.indexOf(zoneDialog.viewFloor)));}
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Copy inert zone report");enabled: zoneDialog.current
                        onClicked: zoneDialog.notice=dialog.service.copyZoneReview(zoneDialog.configuration)?qsTranslate("Studio", "Report copied. No activation."):qsTranslate("Studio", "Review changed.")
                    }
                }
                Canvas {
                    id: zoneCanvas
                    width: parent.width;height: zoneDialog.current?Math.max(140,Math.min(420,parent.width)):0
                    visible: zoneDialog.current
                    property var runs: zoneDialog.rows
                    property var bounds: zoneDialog.rect
                    property string mode: zoneDialog.kind
                    onRunsChanged: requestPaint()
                    onBoundsChanged: requestPaint()
                    onModeChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onPaint: {
                        const ctx=getContext("2d");
                        ctx.clearRect(0,0,width,height);
                        if(!zoneDialog.current||!runs.length)return;
                        const w=bounds[2]-bounds[0]+1,h=bounds[3]-bounds[1]+1;
                        const scale=Math.min(width/w,height/h),left=(width-w*scale)/2,top=(height-h*scale)/2;
                        ctx.fillStyle="#22262b";ctx.fillRect(left,top,w*scale,h*scale);
                        for(const r of runs){
                            ctx.fillStyle=zoneDialog.colorFor(r);
                            ctx.fillRect(left+(r.x1-bounds[0])*scale,top+(r.y-bounds[1])*scale,(r.x2-r.x1+1)*scale,scale);
                        }
                        if(scale>=8){
                            ctx.strokeStyle="#30404c";ctx.lineWidth=0.5;ctx.beginPath();
                            for(let x=0;x<=w;++x){ctx.moveTo(left+x*scale,top);ctx.lineTo(left+x*scale,top+h*scale);}
                            for(let y=0;y<=h;++y){ctx.moveTo(left,top+y*scale);ctx.lineTo(left+w*scale,top+y*scale);}
                            ctx.stroke();
                        }
                    }
                    MouseArea {
                        anchors.fill: parent;hoverEnabled: true
                        onPositionChanged: mouse => {
                            const b=zoneCanvas.bounds,w=b[2]-b[0]+1,h=b[3]-b[1]+1;
                            const scale=Math.min(width/w,height/h),left=(width-w*scale)/2,top=(height-h*scale)/2;
                            const x=b[0]+Math.floor((mouse.x-left)/scale),y=b[1]+Math.floor((mouse.y-top)/scale);
                            const row=zoneCanvas.runs.find(r=>r.y===y&&x>=r.x1&&x<=r.x2);
                            zoneDialog.notice=row?"X"+x+" Y"+y+" Z"+row.z+" · "+row.state+" · "+row.decision+
                                (row.blocker?" · "+row.blocker:"")+" · flags "+(row.flags===null?"unknown":row.flags):"";
                        }
                        onExited: zoneDialog.notice=""
                    }
                }
                Text {
                    visible: zoneDialog.current;width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Schematic evidence (not map art) · Green: PZ · Orange: Arena · Purple: no landing · Blue: PZ removal · Red: blocked/unknown · Gray: ordinary · Dark: void")
                }
                Text {
                    visible: zoneDialog.current;width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: Object.keys(zoneDialog.totals.states||{}).map(k=>k+": "+zoneDialog.totals.states[k]).join(" · ")
                        +"\n"+Object.keys(zoneDialog.totals.decisions||{}).map(k=>k+": "+zoneDialog.totals.decisions[k]).join(" · ")
                }
                Text { width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text");textFormat: Text.PlainText;text: zoneDialog.notice }
                Rectangle { width: parent.width;height: 1;color: "#50565e" }
                Text { text: qsTranslate("Studio", "Apply Protection Zone / Restore");color: FluentColors.c("text");font.bold: true }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Requires an exact, unblocked PZ review with actual changes. Creates backup and candidate in a separate scratch folder. No overwrite or automatic activation. Arena / No Landing use the separate library below.")
                }
                Row {
                    width: parent.width;spacing: 6
                    DmeTextField {
                        id: zoneScratch;width: parent.width-76;enabled: !dialog.service.busy
                        placeholderText: qsTranslate("Studio", "Existing isolated PZ scratch directory")
                        onTextChanged: zoneApplyConfirm.checked=false
                    }
                    DmeButton { text: qsTranslate("Studio", "Browse");width: 70;enabled: !dialog.service.busy;onClicked: zoneScratchPicker.open() }
                }
                DmeCheckBox {
                    id: zoneApplyConfirm
                    text: qsTranslate("Studio", "Apply PZ only to a new backup/candidate pair.")
                    enabled: zoneDialog.canApply
                    onClicked: checked=!checked
                }
                DmeButton {
                    text: qsTranslate("Studio", "Apply PZ to scratch copy")
                    enabled: zoneDialog.canApply&&zoneApplyConfirm.checked&&zoneScratch.text.trim().length>0
                    onClicked: {
                        zoneApplyConfirm.checked=false;zoneRestoreConfirm.checked=false;zoneDialog.notice="";
                        if(!dialog.service.stageZone(zoneDialog.configuration,zoneScratch.text,true))
                            zoneDialog.notice=qsTranslate("Studio", "Not staged. Review current PZ selection and choose a separate scratch folder.");
                    }
                }
                Text {
                    visible: dialog.service.zoneCandidateMap.length>0
                    width: parent.width;wrapMode: Text.WrapAnywhere;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: qsTranslate("Studio", "Candidate (NOT activated): ")+dialog.service.zoneCandidateMap
                }
                DmeCheckBox {
                    id: zoneRestoreConfirm
                    text: qsTranslate("Studio", "Restore last verified PZ backup as a new copy.")
                    enabled: dialog.service.canRestoreZone
                    onClicked: checked=!checked
                }
                DmeButton {
                    text: qsTranslate("Studio", "Restore PZ backup (Undo copy)")
                    enabled: dialog.service.canRestoreZone&&zoneRestoreConfirm.checked
                    onClicked: {
                        zoneRestoreConfirm.checked=false;zoneDialog.notice="";
                        if(!dialog.service.restoreZone(true))zoneDialog.notice=qsTranslate("Studio", "Restore not started. Verify last transaction and scratch root.");
                    }
                }
                Text {
                    visible: dialog.service.zoneRestoredMap.length>0
                    width: parent.width;wrapMode: Text.WrapAnywhere;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: qsTranslate("Studio", "Restored copy (NOT activated): ")+dialog.service.zoneRestoredMap
                }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Restore refers to the last verified PZ transaction in this session, not the current form. Starting another analysis clears the session reference, not files. Check scratch output after cancellation.")
                }
                Rectangle { width: parent.width;height: 1;color: "#50565e" }
                Text { text: qsTranslate("Studio", "Zone Library — reviewed candidates");color: FluentColors.c("text");font.bold: true }
                Text {
                    width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Load and inspect a prior JSON library, or leave blank to start a new one. Each add/remove returns a new file. Export No Landing alone, or explicitly opt into Arena NPC practice in the isolated game test. No PvP or publication.")
                }
                Row {
                    width: parent.width;spacing: 6
                    DmeTextField {
                        id: zoneLibraryFile;width: Math.max(1,parent.width-152);enabled: !dialog.service.busy
                        placeholderText: qsTranslate("Studio", "Existing Zone Library JSON (optional for new)")
                        onTextChanged: {zoneDialog.librarySha="";zoneLibraryConfirm.checked=false}
                    }
                    DmeButton { text: qsTranslate("Studio", "Browse");width: 70;enabled: !dialog.service.busy;onClicked: zoneLibraryPicker.open() }
                    DmeButton { text: qsTranslate("Studio", "New");width: 70;enabled: !dialog.service.busy;onClicked: {zoneLibraryFile.text="";zoneDialog.librarySha=""} }
                }
                Text {
                    width: parent.width;wrapMode: Text.WrapAnywhere;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: zoneDialog.librarySha?qsTranslate("Studio", "Inspected library SHA: ")+zoneDialog.librarySha:qsTranslate("Studio", "No prior library verified for these inputs.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Inspect saved library");enabled: !dialog.service.busy&&zoneLibraryFile.text.trim().length>0
                    onClicked: {
                        zoneDialog.inspectingLibrary=true;zoneDialog.librarySha="";
                        if(!dialog.service.startZoneLibraryJob(zoneDialog.configuration,"inspect",zoneLibraryFile.text,"","",false)){
                            zoneDialog.inspectingLibrary=false;zoneDialog.notice=qsTranslate("Studio", "Choose a valid saved library and map.")
                        }
                    }
                }
                DmeCheckBox {
                    id: zoneLibraryConfirm;text: qsTranslate("Studio", "Prepare a new candidate only (no activation).")
                    enabled: !dialog.service.busy;onClicked: checked=!checked
                }
                Flow {
                    width: parent.width;spacing: 6
                    DmeButton {
                        text: qsTranslate("Studio", "Add reviewed zone")
                        enabled: zoneDialog.canAddOverlay&&!dialog.service.busy&&zoneLibraryConfirm.checked
                            &&(!zoneLibraryFile.text.trim().length||zoneDialog.librarySha.length===64)
                        onClicked: {
                            zoneLibraryConfirm.checked=false;
                            if(!dialog.service.startZoneLibraryJob(zoneDialog.configuration,"add",zoneLibraryFile.text,zoneDialog.librarySha,"",true))
                                zoneDialog.notice=qsTranslate("Studio", "Review the overlay again; check the selected library and key.")
                        }
                    }
                    DmeTextField { id: zoneRemoveKey;width: 160;placeholderText: qsTranslate("Studio", "Key to remove");enabled: !dialog.service.busy }
                    DmeButton {
                        text: qsTranslate("Studio", "Remove key")
                        enabled: !dialog.service.busy&&zoneLibraryConfirm.checked&&zoneDialog.librarySha.length===64
                            &&/^[a-z0-9][a-z0-9-]{0,47}$/.test(zoneRemoveKey.text.trim())
                        onClicked: {
                            zoneLibraryConfirm.checked=false;
                            if(!dialog.service.startZoneLibraryJob(zoneDialog.configuration,"remove",zoneLibraryFile.text,zoneDialog.librarySha,zoneRemoveKey.text.trim(),true))
                                zoneDialog.notice=qsTranslate("Studio", "Removal refused; inspect the library and choose its exact key.")
                        }
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Export No Landing test")
                        enabled: !dialog.service.busy&&zoneLibraryConfirm.checked&&zoneDialog.librarySha.length===64
                        onClicked: {
                            zoneLibraryConfirm.checked=false;
                            if(!dialog.service.startZoneLibraryJob(zoneDialog.configuration,"export",zoneLibraryFile.text,zoneDialog.librarySha,"",true))
                                zoneDialog.notice=qsTranslate("Studio", "Export refused; inspect the library again and verify the matching world export.")
                        }
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Export Zone + Arena test")
                        enabled: !dialog.service.busy&&zoneLibraryConfirm.checked&&zoneDialog.librarySha.length===64
                        onClicked: {
                            zoneLibraryConfirm.checked=false;
                            if(!dialog.service.startZoneLibraryJob(zoneDialog.configuration,"export-arena",zoneLibraryFile.text,zoneDialog.librarySha,"",true))
                                zoneDialog.notice=qsTranslate("Studio", "Arena export refused; inspect library and matching world. NPC practice only.")
                        }
                    }
                }
                Text {
                    visible: dialog.service.hasZoneArtifact;width: parent.width;wrapMode: Text.WrapAnywhere;color: FluentColors.c("text");textFormat: Text.PlainText
                    text: qsTranslate("StudioMessage", dialog.service.summary)
                }
                Text {
                    visible: dialog.service.zoneArtifactIsLibrary;width: parent.width;wrapMode: Text.WordWrap;color: FluentColors.c("text")
                    text: dialog.service.zoneLibraryRows.length+qsTranslate("Studio", " zone(s) · showing up to 100")
                }
                Repeater {
                    model: dialog.service.zoneLibraryRows.slice(0,100)
                    delegate: Row {
                        required property var modelData
                        width: parent.width;spacing: 6
                        Text {
                            width: Math.max(1,parent.width-76);wrapMode: Text.WrapAnywhere;color: FluentColors.c("text");textFormat: Text.PlainText
                            text: modelData.key+" · "+modelData.kind+" · ["+modelData.rect.join(", ")+"] · Z "+modelData.floors.join(", ")+(modelData.brushRuns?qsTranslate("Studio", " · Brush ")+modelData.brushRuns.reduce((s,r)=>s+r[3]-r[2]+1,0)+" cells":"")
                        }
                        DmeButton {
                            text: qsTranslate("Studio", "Select");width: 70;enabled: !dialog.service.busy
                            onClicked: {zoneRemoveKey.text=modelData.key.substring("bbtk.zone.".length)}
                        }
                    }
                }
                Row {
                    width: parent.width;spacing: 6
                    DmeTextField { id: zoneLibraryScratch;width: Math.max(1,parent.width-76);placeholderText: qsTranslate("Studio", "Separate existing Zone scratch directory");enabled: !dialog.service.busy }
                    DmeButton { text: qsTranslate("Studio", "Browse");width: 70;enabled: !dialog.service.busy;onClicked: zoneLibraryScratchPicker.open() }
                }
                DmeButton {
                    text: dialog.service.zoneArtifactIsLibrary?qsTranslate("Studio", "Save new library JSON"):qsTranslate("Studio", "Save test candidate JSON")
                    enabled: dialog.service.hasZoneArtifact&&zoneLibraryScratch.text.trim().length>0
                    onClicked: {
                        const isLibrary=dialog.service.zoneArtifactIsLibrary,sha=dialog.service.zoneArtifactSha;
                        const file=dialog.service.saveZoneArtifact(zoneLibraryScratch.text);
                        if(!file){zoneDialog.notice=qsTranslate("Studio", "Not saved: choose a separate scratch folder; existing files are never overwritten.");return}
                        if(isLibrary){zoneLibraryFile.text=file;zoneDialog.librarySha=sha}
                        zoneDialog.notice=qsTranslate("Studio", "Saved (NOT activated): ")+file;
                    }
                }
                DmeButton { text: qsTranslate("Studio", "Close Zone Editor");onClicked: zoneDialog.close() }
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
        title: qsTranslate("Studio", "Quest Reference Manager")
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
                text: qsTranslate("Studio", "REFERENCE ONLY — no scripts executed or quests activated. AID/UID belong to source; destination coordinates are proposals.")
            }
            DmeTextField {
                id: questSearch; width: parent.width
                placeholderText: qsTranslate("Studio", "Search name, UID:55000, AID:20, SID:100, position or script...")
            }
            DmeComboBox {
                id: questFilter; width: parent.width
                model: [qsTranslate("Studio", "All references"),qsTranslate("Studio", "Has UID"),qsTranslate("Studio", "Has AID"),qsTranslate("Studio", "ID conflicts / reuse")]
            }
            Text {
                width: parent.width; color: FluentColors.c("text")
                text: questViewer.entries.length+" / "+dialog.service.questReferenceCount+qsTranslate("Studio", " references")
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
                        ? qsTranslate("StudioMessage", dialog.service.questDetail(questViewer.selectedId))
                        : qsTranslate("Studio", "Select a quest reference.")
                }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: qsTranslate("Studio", "Copy source XYZ"); enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyQuestPosition(questViewer.selectedId,false) ? qsTranslate("Studio", "Source X,Y,Z copied.") : qsTranslate("Studio", "No position copied.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Copy candidate XYZ"); enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyQuestPosition(questViewer.selectedId,true) ? qsTranslate("Studio", "Candidate X,Y,Z copied (not activated).") : qsTranslate("Studio", "No position copied.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Copy full JSON"); enabled: dialog.service.hasQuestReport
                    onClicked: dialog.notice=dialog.service.copyReport() ? qsTranslate("Studio", "Reference JSON copied.") : qsTranslate("Studio", "No report copied.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Draft a quest from reference")
                    enabled: questViewer.selectedId.length>0 && dialog.service.hasQuestReport
                    onClicked: {
                        const reference=questViewer.selectedId;
                        questViewer.close();
                        dialog.openQuestBuilder(reference);
                    }
                }
                DmeButton { text: qsTranslate("Studio", "Close"); onClicked: questViewer.close() }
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
                text: qsTranslate("Studio", "Source and target use separate explicit JSON profiles (legacy 854 RGB/16-bit). Scan and preview are read-only. Asset Sync may create a separately confirmed scratch candidate; it never changes the active map or client.")
            }
            Text { text: qsTranslate("Studio", "Trusted local BBTK checkout (contains tools/smart-region-scan.py)"); color: FluentColors.c("text"); width: parent.width; wrapMode: Text.WordWrap }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: repoField; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearReport(); dialog.service.clearPreview() } }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: repoPicker.open() }
            }
            Row {
                width: parent.width; spacing: 6
                Text { text: qsTranslate("Studio", "Python"); width: 65; color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeTextField { id: pythonField; width: parent.width-71; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearReport(); dialog.service.clearPreview() } }
            }
            Text { text: qsTranslate("Studio", "Saved source OT"); color: FluentColors.c("text") }
            DmeComboBox {
                id: sourceList; width: parent.width; enabled: !dialog.service.busy
                model: [qsTranslate("Studio", "New source...")].concat(dialog.sources.map(s=>s.name))
                onActivated: index => dialog.selectSource(index-1)
            }
            DmeTextField { id: sourceName; width: parent.width; placeholderText: qsTranslate("Studio", "Source name"); enabled: !dialog.service.busy }
            Text { text: qsTranslate("Studio", "Source map (.otbm)"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceMap; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearPreview(); dialog.service.clearReport() } }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=0;filePicker.open()} }
            }
            Text { text: qsTranslate("Studio", "Source catalogue profile (.json)"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: sourceProfile; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: { dialog.service.clearPreview(); dialog.service.clearReport() } }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=1;filePicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: qsTranslate("Studio", "Save source"); enabled: !dialog.service.busy; onClicked: dialog.storeSource() }
                DmeButton {
                    text: qsTranslate("Studio", "Remove saved reference"); enabled: !dialog.service.busy && dialog.selected >= 0
                    onClicked: {
                        dialog.sources = dialog.sources.filter((s,i)=>i!==dialog.selected);
                        dialog.selectSource(-1); dialog.remember();
                        dialog.notice=qsTranslate("Studio", "Reference removed. No source file deleted.");
                    }
                }
            }
            Text { text: qsTranslate("Studio", "BBTK target catalogue profile (.json)"); color: FluentColors.c("text") }
            Row {
                width: parent.width; spacing: 6
                DmeTextField { id: targetProfile; width: parent.width-76; enabled: !dialog.service.busy; onTextChanged: dialog.service.clearPlan() }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=2;filePicker.open()} }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Source rectangle (inclusive world coordinates; same X/Y on each floor).")
            }
            Flow {
                width: parent.width; spacing: 8
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "X1"); color: FluentColors.c("text") }
                    DmeSpinBox { id: x1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "Y1"); color: FluentColors.c("text") }
                    DmeSpinBox { id: y1; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "X2"); color: FluentColors.c("text") }
                    DmeSpinBox { id: x2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "Y2"); color: FluentColors.c("text") }
                    DmeSpinBox { id: y2; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                }
            }
            Row {
                spacing: 8
                Text { text: qsTranslate("Studio", "Z Start"); color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: topField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
                Text { text: qsTranslate("Studio", "Z End"); color: FluentColors.c("text"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: bottomField; from: 0; to: 15; value: 7; width: 70; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearReport() }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: qsTranslate("Studio", "View source map..."); enabled: !dialog.service.busy && sourceMap.text.length>0 && sourceProfile.text.length>0
                    onClicked: {
                        previewDialog.zoneTarget = false;
                        previewDialog.viewX = x1.value;
                        previewDialog.viewY = y1.value;
                        previewDialog.viewZ = topField.value;
                        previewDialog.open();
                    }
                }
                DmeButton {
                    text: qsTranslate("Studio", "Scan region"); enabled: !dialog.service.busy && topField.value <= bottomField.value
                    onClicked: {
                        dialog.remember();
                        dialog.notice = "";
                        dialog.service.start({repository:repoField.text, python:pythonField.text, map:sourceMap.text,
                            sourceProfile:sourceProfile.text, targetProfile:targetProfile.text,
                            rect:[x1.value,y1.value,x2.value,y2.value], top:topField.value, bottom:bottomField.value});
                    }
                }
                DmeButton {
                    text: qsTranslate("Studio", "Smart Copy — prepare package");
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
                    text: qsTranslate("Studio", "Copy package JSON");
                    enabled: dialog.service.hasPackage && !dialog.service.busy
                    onClicked: dialog.notice=dialog.service.copyPackage()
                        ? "Inert package copied to OS clipboard. No map pasted."
                        : "No package copied."
                }
                DmeButton { text: qsTranslate("Studio", "Cancel job"); enabled: dialog.service.busy; onClicked: dialog.service.cancel() }
                DmeButton {
                    text: dialog.service.hasPlan ? qsTranslate("Studio", "Copy paste plan JSON") : dialog.service.hasAssetPlan ? qsTranslate("Studio", "Copy asset plan JSON") : dialog.service.hasQuestReport ? qsTranslate("Studio", "Copy quest reference JSON") : qsTranslate("Studio", "Copy full JSON report"); enabled: dialog.service.hasReport && !dialog.service.busy
                    onClicked: dialog.notice = dialog.service.copyReport() ? qsTranslate("Studio", "Report copied.") : qsTranslate("Studio", "No report copied.")
                }
            }
            Rectangle {
                width: parent.width; height: 1; color: "#50565e"
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: qsTranslate("Studio", "Smart Paste Preview — saved destination only")
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Choose a separate saved copy of the BBTK map. The preview reads the disk version; unsaved editor changes are not included. No map or assets will be written.")
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: targetMap; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: qsTranslate("Studio", "Saved destination map (.otbm)")
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {filePicker.destination=3;filePicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 8
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "Target X"); color: FluentColors.c("text") }
                    DmeSpinBox { id: destX; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "Target Y"); color: FluentColors.c("text") }
                    DmeSpinBox { id: destY; width: 110; from: 0; to: 65535; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
                Column {
                    spacing: 3
                    Text { text: qsTranslate("Studio", "Target top Z"); color: FluentColors.c("text") }
                    DmeSpinBox { id: destZ; width: 110; from: 0; to: 15; value: 7; enabled: !dialog.service.busy; onValueChanged: dialog.service.clearPlan() }
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Policy: EMPTY_ONLY. Existing tiles are not overwritten. Prepare Smart Copy first. Adjust destination and run the plan again as needed.")
            }
            DmeButton {
                text: qsTranslate("Studio", "Smart Paste Preview — check destination")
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
                text: qsTranslate("Studio", "Quest Reference Manager")
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Optional local OT roots: only actions.xml, quests.xml and matched Lua hashes are read. Without roots, inspect map IDs and coordinates only. Source roots can be saved with the OT reference above.")
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: questSourceRoot; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: qsTranslate("Studio", "Optional source OT root")
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {questRootPicker.targetRoot=false;questRootPicker.open()} }
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: questTargetRoot; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: qsTranslate("Studio", "Optional target OT root")
                    onTextChanged: dialog.service.clearPlan()
                }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: {questRootPicker.targetRoot=true;questRootPicker.open()} }
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: qsTranslate("Studio", "Scan quest references")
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
                    text: qsTranslate("Studio", "Open reference viewer (")+dialog.service.questReferenceCount+")"
                    enabled: !dialog.service.busy && dialog.service.hasQuestReport
                    onClicked: {dialog.notice="";questViewer.open()}
                }
            }
            DmeButton {
                text: qsTranslate("Studio", "Open Quest Builder — draft authoring")
                enabled: !dialog.service.busy && targetMap.text.trim().length>0
                onClicked: dialog.openQuestBuilder("")
            }
            DmeButton {
                text: qsTranslate("Studio", "Open Zone Editor")
                enabled: !dialog.service.busy && targetMap.text.trim().length>0
                onClicked: {
                    zoneDialog.rect=[destX.value,destY.value,Math.min(65535,destX.value+15),Math.min(65535,destY.value+15)];
                    zoneDialog.floors=[destZ.value];zoneDialog.viewFloor=destZ.value;zoneDialog.notice="";
                    zoneDialog.open();
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: qsTranslate("Studio", "Smart Paste Transaction — disposable map")
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Requires a fresh destination plan without overlaps, missing assets or pending metadata. Static geometry only. Select a separate map scratch directory (not the asset candidate input directory). No live map editing.")
            }
            Row {
                width: parent.width; spacing: 6
                DmeTextField {
                    id: geometryScratchField; width: parent.width-76; enabled: !dialog.service.busy
                    placeholderText: qsTranslate("Studio", "Existing isolated MAP scratch directory")
                    onTextChanged: geometryConfirm.checked=false
                }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: geometryScratchPicker.open() }
            }
            DmeCheckBox {
                id: geometryConfirm
                text: qsTranslate("Studio", "Confirm rights and disposable geometry-only paste.")
                enabled: dialog.service.canStageGeometry
                onClicked: checked=!checked
            }
            DmeCheckBox {
                id: remapConfirm
                text: qsTranslate("Studio", "Allow verified equivalent cross-profile static IDs.")
                enabled: dialog.service.canStageGeometry
                onClicked: checked=!checked
            }
            DmeButton {
                text: qsTranslate("Studio", "Create map backup + candidate")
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
                text: qsTranslate("Studio", "Create a separate restored copy; keep candidate.")
                enabled: dialog.service.canRestoreGeometry
                onClicked: checked=!checked
            }
            DmeButton {
                text: qsTranslate("Studio", "Restore verified backup copy")
                enabled: dialog.service.canRestoreGeometry && restoreConfirm.checked
                onClicked: {
                    restoreConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.restoreGeometry(true);
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Restore applies to the last verified map transaction in this session. Changing inputs or starting another job clears its reference, not its files. Never activate interrupted or unverified output.")
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                font.bold: true
                text: qsTranslate("Studio", "Asset Sync Manager — disposable catalogue")
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Preview missing static assets using the current Smart Copy package and saved destination. Existing IDs stay unchanged. Stage only to a separate scratch directory, never Working-World.")
            }
            DmeButton {
                text: qsTranslate("Studio", "Preview asset sync")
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
                    placeholderText: qsTranslate("Studio", "Existing isolated scratch directory")
                    onTextChanged: assetConfirm.checked=false
                }
                DmeButton { text: qsTranslate("Studio", "Browse"); width: 70; enabled: !dialog.service.busy; onClicked: assetScratchPicker.open() }
            }
            DmeCheckBox {
                id: assetConfirm
                text: qsTranslate("Studio", "I confirm source rights and disposable output only.")
                enabled: dialog.service.canStageAssets
                onClicked: checked=!checked
            }
            DmeButton {
                text: qsTranslate("Studio", "Create asset backup + candidate")
                enabled: dialog.service.canStageAssets && assetConfirm.checked && scratchField.text.trim().length>0
                onClicked: {
                    const config=dialog.assetConfiguration();
                    assetConfirm.checked=false;
                    dialog.notice="";
                    dialog.service.stageAssets(config);
                }
            }
            DmeButton {
                text: qsTranslate("Studio", "Use candidate profile for next preview")
                enabled: !dialog.service.busy && dialog.service.candidateProfile.length>0
                onClicked: {
                    const candidate=dialog.service.candidateProfile;
                    targetProfile.text=candidate;
                    dialog.notice=qsTranslate("Studio", "Candidate selected for planning only. Run Smart Paste Preview again; do not activate the catalogue.");
                }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "No automatic activation. A stopped stage may leave isolated scratch output; inspect it before reuse.")
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: dialog.notice
                visible: text.length > 0
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("StudioMessage", dialog.service.status)
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("StudioMessage", dialog.service.summary)
            }
            DmeButton { text: qsTranslate("Studio", "Close"); enabled: !dialog.service.busy; onClicked: dialog.close() }
        }
    }
}
