import "../controllers/ContextBrushes.js" as ContextBrushes
import QtQuick
import "../themes/tibia" as TibiaSkin
import QtQuick.Controls
import Tibia 1.0
import "../style"
import "../controllers"
import "../dialogs"

Item {
    id: workspace
    readonly property bool tibiaUi: Backend.uiTheme.style === "tibia-ui"
    required property var app
    required property var settings
    required property var propertiesDialog
    required property var browseFieldDialog
    required property var paletteNavigator

    property var workTimerPopupHost
    property var proceduralBrushSession: null
    property Item previewDockHost: null
    property alias mapView: mapView
    property alias mapRenderer: mapRenderer
    property alias weatherRegions: weatherRegionLayer
    readonly property alias mapContextMenu: contextMenu
    property alias context: mapArea.ctx

    ComboBox {
        id: selectionTarget
        objectName: "bbtkSelectionTarget"
        z: 100
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 8
        width: 210
        model: [qsTranslate("Studio", "Normal Selection"), qsTranslate("Studio", "Terrain Only"), qsTranslate("Studio", "Item Only"), qsTranslate("Studio", "Pokémon Only"), qsTranslate("Studio", "NPC Only"), qsTranslate("Studio", "Spawn Only"), qsTranslate("Studio", "Spawn + Pokémon")]
        currentIndex: mapView.selectionTargetMode
        onActivated: mapView.selectionTargetMode = currentIndex
        ToolTip.visible: hovered
        ToolTip.text: qsTranslate("Studio", "Select objects without moving or deleting the terrain underneath")
    }

    CheckBox {
        z: 100
        anchors.top: parent.top
        anchors.left: selectionTarget.right
        anchors.topMargin: 8
        anchors.leftMargin: 8
        objectName: "bbtkTerrainLock"
        text: checked ? qsTranslate("Studio", "Terrain / items locked") : qsTranslate("Studio", "Lock terrain / items")
        checked: Backend.otbmReader.terrainLocked
        onClicked: {
            Backend.otbmReader.terrainLocked = checked;
            if (checked && mapView.selectionTargetMode < 3) mapView.selectionTargetMode = 3;
        }
        ToolTip.visible: hovered
        ToolTip.text: qsTranslate("Studio", "Protect tiles, items, house/zone painting, imports and cleanup. Pokémon, NPC and Spawn editing remain available.")
    }

    Text {
        z: 100
        anchors.top: selectionTarget.bottom
        anchors.left: selectionTarget.left
        anchors.topMargin: 3
        text: qsTranslate("Studio", "Brush parent: ") + mapView.preferredSpawnParent
        color: "white"
        style: Text.Outline
        styleColor: "black"
        font.pixelSize: 11
        visible: mapView.creatureBrush !== ""
    }

    Dialog {
        id: actorBatchDialog
        title: qsTranslate("Studio", "Batch edit selected Pokémon / spawn centers")
        parent: Overlay.overlay
        modal: true
        width: Math.min(740, parent.width - 24)
        height: Math.min(580, parent.height - 24)
        anchors.centerIn: parent
        property var preview: ({})
        onOpened: preview = ({})
        Column {
            anchors.fill: parent
            spacing: 8
            ComboBox {
                id: batchOperation
                width: parent.width
                model: ["Change respawn time", "Replace exact Pokémon definition / level variant", "Remove Pokémon only", "Change selected spawn radii"]
                onCurrentIndexChanged: actorBatchDialog.preview = ({})
            }
            DmeTextField {
                id: batchMatch
                width: parent.width
                placeholderText: qsTranslate("Studio", "Optional exact current Pokémon name (empty = all selected)")
                visible: batchOperation.currentIndex !== 3
                onTextChanged: actorBatchDialog.preview = ({})
            }
            DmeTextField {
                id: batchReplacement
                width: parent.width
                placeholderText: qsTranslate("Studio", "Exact existing definition, e.g. Abra40-50")
                visible: batchOperation.currentIndex === 1
                onTextChanged: actorBatchDialog.preview = ({})
            }
            DmeSpinBox {
                id: batchNumber
                width: parent.width
                visible: batchOperation.currentIndex === 0 || batchOperation.currentIndex === 3
                from: 1; to: batchOperation.currentIndex === 3 ? 65535 : 86400
                value: 60
                onValueModified: actorBatchDialog.preview = ({})
            }
            Row {
                spacing: 8
                DmeButton {
                    text: qsTranslate("Studio", "Preview changes")
                    onClicked: actorBatchDialog.preview = mapView.previewSelectedActorBatch({
                        operation: ["respawn", "replace", "delete", "radius"][batchOperation.currentIndex],
                        match: batchMatch.text, name: batchReplacement.text,
                        seconds: batchNumber.value, radius: batchNumber.value
                    })
                }
                DmeButton {
                    text: qsTranslate("Studio", "Confirm batch")
                    enabled: actorBatchDialog.preview.success === true
                    onClicked: {
                        if (mapView.applySelectedActorBatch(actorBatchDialog.preview)) actorBatchDialog.close();
                        else actorBatchDialog.preview = {error: "Map/selection changed or Undo could not be guaranteed. Review again."};
                    }
                }
                DmeButton { text: qsTranslate("Studio", "Cancel"); onClicked: actorBatchDialog.close() }
            }
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                text: actorBatchDialog.preview.success ? actorBatchDialog.preview.changes.length + " changes. Terrain, items and foreign spawn members stay intact. One Undo restores the batch."
                    : actorBatchDialog.preview.error || "Select Pokémon or spawn centers first. Preview does not change the map."
            }
            ListView {
                width: parent.width
                height: Math.max(40, actorBatchDialog.availableHeight - y)
                clip: true
                model: actorBatchDialog.preview.changes || []
                delegate: Label {
                    required property var modelData
                    width: ListView.view.width
                    text: modelData.x + ", " + modelData.y + ", " + modelData.z + " · " + (modelData.name || qsTranslate("Studio", "Spawn")) + " · " + modelData.before + " → " + modelData.after
                    elide: Text.ElideRight
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
    }

    MapViewSettings {
        settings: workspace.settings
        mapView: workspace.mapView
    }

    function positionText(format) {
        var x = mapArea.ctx.x;
        var y = mapArea.ctx.y;
        var z = mapArea.ctx.z;
        switch (format) {
        case "tuple":
            return "(" + x + ", " + y + ", " + z + ")";
        case "lua":
            return "{x = " + x + ", y = " + y + ", z = " + z + "}";
        case "position":
            return "Position(" + x + ", " + y + ", " + z + ")";
        case "json":
            return "{\"x\":" + x + ",\"y\":" + y + ",\"z\":" + z + "}";
        default:
            return x + ", " + y + ", " + z;
        }
    }

    function copyPosition(format) {
        Backend.fileTools.setClipboard(positionText(format));
    }



    Loader {
        objectName: "mapChatBackground"
        anchors.fill: parent
        active: workspace.tibiaUi
        sourceComponent: BorderImage {
            source: Qt.resolvedUrl("../themes/tibia/images/2pixel-up-frame-borderimage-upside-down.png")
            border { left: 2; top: 2; right: 2; bottom: 2 }
            horizontalTileMode: BorderImage.Repeat
            verticalTileMode: BorderImage.Repeat
            rotation: 180
            smooth: false
        }
    }
    TibiaSkin.TibiaMapScrollBar {
        objectName: "tibiaMapVerticalScroll"
        visible: workspace.tibiaUi && Backend.otbmReader.loaded
        mapView: workspace.mapView
        anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.margins: 4; anchors.bottomMargin: 16; width: 12
    }
    TibiaSkin.TibiaMapScrollBar {
        objectName: "tibiaMapHorizontalScroll"
        visible: workspace.tibiaUi && Backend.otbmReader.loaded
        mapView: workspace.mapView; horizontal: true
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 4; anchors.rightMargin: 16; height: 12
    }
    Loader {
        visible: workspace.tibiaUi && Backend.otbmReader.loaded
        active: visible; width: 12; height: 12
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 4
        sourceComponent: TibiaSkin.TibiaClassicFrame { kind: "button" }
    }
    Column {
        id: errorArea
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }
        anchors.leftMargin: 5
        anchors.rightMargin: 5
        spacing: 2
        topPadding: Backend.otbmReader.errorString ? 4 : 0

        Text {
            visible: Backend.sprReader.errorString.length > 0
            text: qsTranslate("Studio", "SPR: ") + Backend.sprReader.errorString
            color: "#ff6b6b"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            width: parent.width
        }
        Text {
            visible: Backend.datReader.errorString.length > 0
            text: qsTranslate("Studio", "DAT: ") + Backend.datReader.errorString
            color: "#ff6b6b"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            width: parent.width
        }
        Text {
            visible: Backend.otbReader.errorString.length > 0
            text: qsTranslate("Studio", "OTB: ") + Backend.otbReader.errorString
            color: "#ff6b6b"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            width: parent.width
        }
        Text {
            visible: Backend.otbmReader.errorString.length > 0
            text: qsTranslate("Studio", "OTBM: ") + Backend.otbmReader.errorString
            color: "#ff6b6b"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            width: parent.width
        }
    }

    Item {
        id: mapArea
        anchors {
            top: errorArea.bottom
            bottom: parent.bottom
            left: parent.left
            right: parent.right
            margins: 3
            rightMargin: workspace.tibiaUi ? 17 : 3
            bottomMargin: workspace.tibiaUi ? 17 : 3
        }
        visible: Backend.otbmReader.loaded
        clip: true

        property var brushOptions: ({})
        property var ctx: ({
                singleTile: false,
                hasSelectedItem: false,
                hasItem: false,
                serverId: 0,
                clientId: 0,
                name: "",
                groupName: "",
                x: 0,
                y: 0,
                z: 0,
                creatureName: "",
                creatureSpawntime: 0,
                spawnRadius: 0,
                actionId: 0,
                uniqueId: 0,
                text: "",
                writable: false,
                teleport: false,
                hasTeleportDest: false,
                teleportX: 0,
                teleportY: 0,
                teleportZ: 0,
                canRotate: false,
                door: false,
                doorOpen: false
            })

        MapView {
            id: mapView
            readonly property bool weatherEditing: weatherRegionLayer.editing
            readonly property var weatherDocument: weatherRegionLayer.document
            hotkeyBindings: Backend.hotkeys.activeBindings
            commandHotkeysEnabled: !Backend.hotkeys.capturing
            modernZones: true
            anchors.fill: parent
            focus: true
            otbm: Backend.docMgr.current
            otb: Backend.otbReader
            dat: Backend.datReader
            spr: Backend.sprReader
            floor: 7
            Component.onCompleted: {
                setBrushStore(Backend.brushStore);
                setCreatureStore(Backend.creatureStore);
            }
            onContextMenuRequested: (x, y) => {
                mapArea.ctx = mapView.contextInfo();
                mapArea.brushOptions = ContextBrushes.options(mapArea.ctx, mapView,
                    Backend.tilesetStore, Backend.brushStore);
                contextMenu.popup(x, y);
            }
            onPropertiesRequested: {
                mapArea.ctx = mapView.contextInfo();
                workspace.propertiesDialog.open();
            }
        }

        MapRhiView {
            id: mapRenderer
            anchors.fill: parent
            source: mapView
            lightingMinimumZoom: workspace.settings.lightingMinimumZoom
            Component.onCompleted: {
                if (!workspace.settings.renderMaxFpsConfigured) {
                    workspace.settings.renderMaxFps = 60;
                    workspace.settings.renderMaxFpsConfigured = true;
                }
                maxFps = workspace.settings.renderMaxFps;
            }
        }

        WeatherRegionLayer {
            id: weatherRegionLayer
            anchors.fill: parent
            mapView: workspace.mapView
            mapSettings: workspace.settings
            z: 6
        }

        GenerationMaskOverlay { anchors.fill: parent; mapView: workspace.mapView; session: workspace.proceduralBrushSession; z: 4 }

        WeatherLayer {
            visible: weatherRegionLayer.testingMap || !weatherRegionLayer.previewEnabled
            anchors.fill: parent
            z: 0.5
            mapView: workspace.mapView
            settings: workspace.settings
        }

        ZoneLabels {
            z: 2
            anchors.fill: parent
            visible: true
            mapView: workspace.mapView
        }

        MapOverlay {
            anchors.fill: parent
            z: 5
            mapCtrl: mapView
            settings: workspace.settings
        }

        IngamePreviewPanel {
            dockHost:workspace.previewDockHost
            mapView: mapView
            settings: workspace.settings
        }

        DmeMenu {
            id: contextMenu
            objectName: "mapContextMenu"
            Action {
                text: qsTranslate("Studio", "Cut")
                enabled: mapView.selectionCount > 0
                onTriggered: mapView.cutSelection()
            }
            Action {
                text: qsTranslate("Studio", "Copy")
                enabled: mapView.selectionCount > 0
                onTriggered: mapView.copySelection()
            }
            Action {
                text: qsTranslate("Studio", "Paste")
                enabled: mapView.hasClipboard
                onTriggered: mapView.startPasting()
            }
            Action {
                text: qsTranslate("Studio", "Delete")
                enabled: mapView.selectionCount > 0
                onTriggered: mapView.deleteSelectedTop()
            }
            MenuSeparator {}
            Action {
                objectName: "createCollectionAction"
                text: qsTranslate("Studio", "Create Collection...")
                enabled: mapView.selectionCount > 0
                onTriggered: collectionDialog.openForSelection()
            }
            Action {
                text: qsTranslate("Studio", "Add Prefab...")
                enabled: mapView.selectionCount > 0
                onTriggered: prefabDialog.openForSelection()
            }
            DmeMenu {
                title: qsTranslate("Studio", "Rotate Selection")
                enabled: mapView.selectionCount > 0
                Action {
                    text: qsTranslate("Studio", "90° clockwise")
                    onTriggered: mapView.rotateSelection(1)
                }
                Action {
                    text: "180°"
                    onTriggered: mapView.rotateSelection(2)
                }
                Action {
                    text: qsTranslate("Studio", "90° counterclockwise")
                    onTriggered: mapView.rotateSelection(3)
                }
            }
            Action {
                text: qsTranslate("Studio", "Generate Path from Prefabs...")
                enabled: Backend.otbmReader.loaded
                onTriggered: pathBuilderDialog.openForMap()
            }
            Action {
                text: qsTranslate("Studio", "Batch edit selected Pokémon / spawns...")
                enabled: mapView.selectionCount > 0
                onTriggered: actorBatchDialog.open()
            }
            Action {
                text: qsTranslate("Studio", "Copy Position")
                onTriggered: workspace.copyPosition("plain")
            }
            DmeMenu {
                title: qsTranslate("Studio", "Copy Position As")
                DmeMenuItem {
                    text: qsTranslate("Studio", "Plain: x, y, z")
                    onTriggered: workspace.copyPosition("plain")
                }
                DmeMenuItem {
                    text: qsTranslate("Studio", "Tuple: (x, y, z)")
                    onTriggered: workspace.copyPosition("tuple")
                }
                DmeMenuItem {
                    text: qsTranslate("Studio", "OTClient: Position(x, y, z)")
                    onTriggered: workspace.copyPosition("position")
                }
                DmeMenuItem {
                    text: qsTranslate("Studio", "Lua table: {x = ..., y = ..., z = ...}")
                    onTriggered: workspace.copyPosition("lua")
                }
                DmeMenuItem {
                    text: "JSON: {\"x\":...,\"y\":...,\"z\":...}"
                    onTriggered: workspace.copyPosition("json")
                }
            }
            Action {
                text: qsTranslate("Studio", "Browse Field")
                enabled: mapArea.ctx.hasItem
                onTriggered: workspace.browseFieldDialog.open()
            }
            MenuSeparator {}
            Action {
                text: qsTranslate("Studio", "Copy Item Server Id")
                enabled: mapArea.ctx.hasItem
                onTriggered: Backend.fileTools.setClipboard("" + mapArea.ctx.serverId)
            }
            Action {
                text: qsTranslate("Studio", "Copy Item Client Id")
                enabled: mapArea.ctx.hasItem
                onTriggered: Backend.fileTools.setClipboard("" + mapArea.ctx.clientId)
            }
            Action {
                text: qsTranslate("Studio", "Copy Item Name")
                enabled: mapArea.ctx.hasItem
                onTriggered: Backend.fileTools.setClipboard(mapArea.ctx.name)
            }
            MenuSeparator {}
            DmeMenuItem {
                text: qsTranslate("Studio", "Go To Destination")
                visible: mapArea.ctx.teleport === true && mapArea.ctx.hasTeleportDest === true
                height: visible ? implicitHeight : 0
                onTriggered: mapView.centerOnPosition(mapArea.ctx.teleportX, mapArea.ctx.teleportY, mapArea.ctx.teleportZ)
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Rotate Item")
                visible: mapArea.ctx.canRotate === true
                height: visible ? implicitHeight : 0
                onTriggered: mapView.rotateContextItem()
            }
            DmeMenuItem {
                text: mapArea.ctx.doorOpen === true ? qsTranslate("Studio", "Close Door") : qsTranslate("Studio", "Open Door")
                visible: mapArea.ctx.door === true
                height: visible ? implicitHeight : 0
                onTriggered: mapView.switchContextDoor()
            }
            DmeMenuItem {
                text: mapArea.ctx.creatureIsNpc ? qsTranslate("Studio", "Move NPC") : qsTranslate("Studio", "Move Pokémon")
                visible: mapArea.ctx.singleTile && mapArea.ctx.creatureName !== ""
                height: visible ? implicitHeight : 0
                onTriggered: mapView.selectContextEntity(mapArea.ctx.creatureIsNpc ? 4 : 3)
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Move Spawn + Pokémon")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: mapView.selectContextEntity(6)
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Move Spawn")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: mapView.selectContextEntity(5)
            }
            DmeMenuItem {
                text: mapArea.ctx.creatureIsNpc ? qsTranslate("Studio", "Duplicate NPC") : qsTranslate("Studio", "Duplicate Pokémon")
                visible: mapArea.ctx.singleTile && mapArea.ctx.creatureName !== ""
                height: visible ? implicitHeight : 0
                onTriggered: {
                    if (mapView.selectContextEntity(mapArea.ctx.creatureIsNpc ? 4 : 3)) {
                        mapView.copySelection(); mapView.startPasting()
                    }
                }
            }
            DmeMenuItem {
                text: mapArea.ctx.creatureIsNpc ? qsTranslate("Studio", "Delete NPC Only") : qsTranslate("Studio", "Delete Pokémon Only")
                visible: mapArea.ctx.singleTile && mapArea.ctx.creatureName !== ""
                height: visible ? implicitHeight : 0
                onTriggered: {
                    if (mapView.selectContextEntity(mapArea.ctx.creatureIsNpc ? 4 : 3)) mapView.deleteSelectedTop()
                }
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Duplicate Spawn")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: {
                    if (mapView.selectContextEntity(5)) { mapView.copySelection(); mapView.startPasting() }
                }
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Duplicate Spawn + Pokémon")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: {
                    if (mapView.selectContextEntity(6)) { mapView.copySelection(); mapView.startPasting() }
                }
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Delete Spawn + Pokémon")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: { if (mapView.selectContextEntity(6)) mapView.deleteSelectedTop() }
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Delete Spawn Only")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: { if (mapView.selectContextEntity(5)) mapView.deleteSelectedTop() }
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Use as brush parent")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: mapView.useContextSpawnParent()
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Reset brush parent (automatic)")
                onTriggered: mapView.clearPreferredSpawnParent()
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Select Creature Brush")
                visible: mapArea.ctx.singleTile && mapArea.ctx.creatureName !== ""
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectCreature(
                                 mapArea.ctx.creatureName,
                                 mapArea.ctx.creatureIsNpc === true)
            }
            DmeMenuItem {
                objectName: "selectSpawnBrush"
                text: qsTranslate("Studio", "Select Spawn Brush")
                visible: mapArea.ctx.singleTile && mapArea.ctx.spawnRadius > 0
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectSpawn()
            }
            DmeMenuItem {
                objectName: "selectRawBrush"
                text: qsTranslate("Studio", "Select RAW")
                visible: mapArea.ctx.singleTile && mapArea.ctx.hasSelectedItem
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectRaw(mapArea.ctx.serverId)
            }
            DmeMenuItem {
                objectName: "selectWallBrush"
                text: qsTranslate("Studio", "Select Wallbrush")
                visible: !!mapArea.brushOptions.wall
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.wall)
            }
            DmeMenuItem {
                objectName: "selectCarpetBrush"
                text: qsTranslate("Studio", "Select Carpetbrush")
                visible: !!mapArea.brushOptions.carpet
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.carpet)
            }
            DmeMenuItem {
                objectName: "selectTableBrush"
                text: qsTranslate("Studio", "Select Tablebrush")
                visible: !!mapArea.brushOptions.table
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.table)
            }
            DmeMenuItem {
                objectName: "selectDoodadBrush"
                text: qsTranslate("Studio", "Select Doodadbrush")
                visible: !!mapArea.brushOptions.doodad
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.doodad)
            }
            DmeMenuItem {
                objectName: "selectDoorBrush"
                text: qsTranslate("Studio", "Select Doorbrush")
                visible: !!mapArea.brushOptions.door
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.door)
            }
            DmeMenuItem {
                objectName: "selectGroundBrush"
                text: qsTranslate("Studio", "Select Groundbrush")
                visible: !!mapArea.brushOptions.ground
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.ground)
            }
            DmeMenuItem {
                objectName: "selectCollectionBrush"
                text: qsTranslate("Studio", "Select Collection")
                visible: !!mapArea.brushOptions.collection
                height: visible ? implicitHeight : 0
                onTriggered: workspace.paletteNavigator.selectContextBrush(mapArea.brushOptions.collection)
            }
            DmeMenuItem {
                text: qsTranslate("Studio", "Select House")
                visible: mapArea.ctx.singleTile && mapArea.ctx.houseId > 0
                height: visible ? implicitHeight : 0
                onTriggered: {
                    mapView.clearSelection();
                    workspace.paletteNavigator.selectHouse(mapArea.ctx.houseId);
                }
            }
            MenuSeparator {}
            Action {
                text: mapArea.ctx.creatureName !== ""
                      ? qsTranslate("Studio", "Creature properties - ") + mapArea.ctx.creatureSpawntime + " s"
                      : (mapArea.ctx.spawnRadius > 0
                         ? qsTranslate("Studio", "Spawn properties")
                         : qsTranslate("Studio", "Properties"))
                enabled: mapArea.ctx.hasItem || mapArea.ctx.creatureName !== "" || mapArea.ctx.spawnRadius > 0 || mapArea.ctx.npcSpawnRadius > 0
                onTriggered: workspace.propertiesDialog.open()
            }
        }

        CreateCollectionDialog {
            id: collectionDialog
            mapCtrl: mapView
            tilesetStore: Backend.tilesetStore
            onCollectionCreated: (name, firstServerId) =>
                workspace.paletteNavigator.showItemLocation("collection", name, firstServerId)
        }

        DmeDialog {
            id: prefabDialog
            title: qsTranslate("Studio", "Add Prefab")
            property var paletteNames: {
                const revision = Backend.tilesetStore.revision;
                return Backend.tilesetStore.namesFor("doodad");
            }

            function openForSelection() {
                prefabName.text = "";
                newPrefabPalette.text = "";
                prefabError.text = "";
                prefabPalette.currentIndex = paletteNames.length > 0 ? 0 : paletteNames.length;
                open();
                Qt.callLater(function() { prefabName.forceActiveFocus(); });
            }

            function commit() {
                const creatingPalette = prefabPalette.currentIndex >= paletteNames.length;
                const palette = creatingPalette ? newPrefabPalette.text.trim()
                                                : prefabPalette.currentText;
                if (prefabName.text.trim() === "") {
                    prefabError.text = "Enter a prefab name.";
                    return;
                }
                if (palette === "") {
                    prefabError.text = "Select or enter a doodad category.";
                    return;
                }
                if (creatingPalette && !Backend.tilesetStore.newTileset("doodad", palette)) {
                    prefabError.text = Backend.tilesetStore.errorString || "Could not create the doodad category.";
                    return;
                }
                const result = mapView.saveSelectionAsPrefab(prefabName.text.trim(), palette);
                if (!result.success) {
                    if (creatingPalette)
                        Backend.tilesetStore.deleteTileset("doodad", palette);
                    prefabError.text = result.error || "Could not save the prefab.";
                    return;
                }
                close();
                workspace.paletteNavigator.selectPrefabPalette(palette, prefabName.text.trim());
            }

            contentItem: Column {
                width: 300
                spacing: 8

                Text {
                    text: qsTranslate("Studio", "Name")
                    color: (("#D0D0D0"))
                    font.pixelSize: 11
                }
                DmeTextField {
                    id: prefabName
                    width: parent.width
                    placeholderText: qsTranslate("Studio", "Prefab name")
                    onAccepted: prefabDialog.commit()
                }
                Text {
                    text: qsTranslate("Studio", "Doodad category")
                    color: (("#D0D0D0"))
                    font.pixelSize: 11
                }
                DmeComboBox {
                    id: prefabPalette
                    width: parent.width
                    model: prefabDialog.paletteNames.concat(["New category..."])
                }
                DmeTextField {
                    id: newPrefabPalette
                    width: parent.width
                    visible: prefabPalette.currentIndex >= prefabDialog.paletteNames.length
                    height: visible ? implicitHeight : 0
                    placeholderText: qsTranslate("Studio", "New doodad category")
                    onAccepted: prefabDialog.commit()
                }
                Text {
                    id: prefabError
                    width: parent.width
                    color: "#F85149"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    text: qsTranslate("Studio", "All item stacks in the selected tiles will be stored. Creatures and spawns are not included.")
                    color: (("#A0A0A0"))
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
                Row {
                    spacing: 8
                    anchors.horizontalCenter: parent.horizontalCenter
                    DmeButton {
                        text: qsTranslate("Studio", "Add")
                        width: 90
                        onClicked: prefabDialog.commit()
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Cancel")
                        width: 90
                        onClicked: prefabDialog.close()
                    }
                }
            }
        }

        DmeDialog {
            id: pathBuilderDialog
            title: qsTranslate("Studio", "Prefab Path Generator")
            property var paletteNames: []
            property var prefabNames: []

            function loadPrefabs() {
                const rows = pathPalette.currentIndex >= 0
                           ? Backend.brushStore.prefabsForPalette(pathPalette.currentText) : [];
                const names = [];
                for (let i = 0; i < rows.length; ++i)
                    names.push(rows[i].name);
                prefabNames = names;
                straightPrefab.currentIndex = names.length > 0 ? 0 : -1;
                cornerPrefab.currentIndex = names.length > 1 ? 1 : (names.length > 0 ? 0 : -1);
                endPrefab.currentIndex = 0;
            }

            function openForMap() {
                pathError.text = "";
                const revision = Backend.brushStore.revision;
                paletteNames = Backend.brushStore.prefabPaletteNames();
                pathPalette.currentIndex = paletteNames.length > 0 ? 0 : -1;
                loadPrefabs();
                open();
            }

            function start() {
                if (prefabNames.length === 0) {
                    pathError.text = "This category does not contain any prefabs.";
                    return;
                }
                const ending = endPrefab.currentIndex > 0
                             ? prefabNames[endPrefab.currentIndex - 1] : "";
                mapView.pathPreserveGround = preservePathGround.checked;
                const result = mapView.startPathBuilder(straightPrefab.currentText,
                                                        cornerPrefab.currentText,
                                                        ending,
                                                        pathSpacing.value);
                if (!result.success) {
                    pathError.text = result.error || "Could not start the path generator.";
                    return;
                }
                close();
            }

            contentItem: Column {
                width: 360
                spacing: 8

                Text {
                    width: parent.width
                    text: qsTranslate("Studio", "Choose base prefabs in their canonical orientation. The generator rotates the tile layout and rotatable items automatically.")
                    color: (("#A0A0A0"))
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
                Text { text: qsTranslate("Studio", "Doodad category"); color: "#D0D0D0"; font.pixelSize: 11 }
                DmeCheckBox {
                    id: preservePathGround
                    text: qsTranslate("Studio", "Preserve existing ground (borders and objects only)")
                    checked: true
                    width: parent.width
                }
                DmeComboBox {
                    id: pathPalette
                    width: parent.width
                    model: pathBuilderDialog.paletteNames
                    onActivated: pathBuilderDialog.loadPrefabs()
                }
                Text { text: qsTranslate("Studio", "Straight prefab (west - east)"); color: "#D0D0D0"; font.pixelSize: 11 }
                DmeComboBox { id: straightPrefab; width: parent.width; model: pathBuilderDialog.prefabNames }
                Text { text: qsTranslate("Studio", "Corner prefab (west - north)"); color: "#D0D0D0"; font.pixelSize: 11 }
                DmeComboBox { id: cornerPrefab; width: parent.width; model: pathBuilderDialog.prefabNames }
                Text { text: qsTranslate("Studio", "Optional end prefab (opening to west)"); color: "#D0D0D0"; font.pixelSize: 11 }
                DmeComboBox {
                    id: endPrefab
                    width: parent.width
                    model: ["No separate ending"].concat(pathBuilderDialog.prefabNames)
                }
                Row {
                    spacing: 8
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTranslate("Studio", "Segment spacing (tiles)")
                        color: "#D0D0D0"
                        font.pixelSize: 11
                    }
                    DmeSpinBox { id: pathSpacing; from: 1; to: 64; value: 4; width: 90 }
                }
                Text {
                    id: pathError
                    width: parent.width
                    color: "#F85149"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
                Row {
                    spacing: 8
                    anchors.horizontalCenter: parent.horizontalCenter
                    DmeButton { text: qsTranslate("Studio", "Start drawing"); width: 120; onClicked: pathBuilderDialog.start() }
                    DmeButton { text: qsTranslate("Studio", "Cancel"); width: 90; onClicked: pathBuilderDialog.close() }
                }
            }
        }

        Item {
            z: 30
            visible: mapView.pathBuilderActive
            width: 430
            height: 72
            anchors {
                top: parent.top
                horizontalCenter: parent.horizontalCenter
                topMargin: 12
            }

            DmePanel { anchors.fill: parent }
            Column {
                anchors.centerIn: parent
                spacing: 6
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: mapView.pathPreviewCount > 0
                          ? "Path preview: " + mapView.pathPreviewCount + " segments"
                          : "Drag on the map to draw a path"
                    color: "#E0E0E0"
                    font.pixelSize: 11
                }
                Row {
                    spacing: 8
                    DmeButton {
                        text: qsTranslate("Studio", "Apply")
                        width: 90
                        enabled: mapView.pathPreviewCount > 0 && !mapView.pathBuilderDrawing
                        onClicked: mapView.commitPathPreview()
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Redraw")
                        width: 90
                        enabled: mapView.pathPreviewCount > 0
                        onClicked: mapView.clearPathPreview()
                    }
                    DmeButton { text: qsTranslate("Studio", "Close"); width: 90; onClicked: mapView.cancelPathBuilder() }
                }
            }
        }

        Item {
            z: 20
            visible: mapView.minimapOn
            width: 236
            height: 262
            anchors {
                right: parent.right
                top: parent.top
                margins: 10
            }

            DmePanel {
                anchors.fill: parent
            }
            Text {
                id: minimapTitle
                anchors {
                    left: parent.left
                    top: parent.top
                    leftMargin: 8
                    topMargin: 5
                }
                text: qsTranslate("Studio", "Minimap  -  floor ") + mapView.floor
                color: "#ddd"
                font.pixelSize: 12
                font.bold: true
            }
            Text {
                anchors {
                    right: parent.right
                    top: parent.top
                    rightMargin: 8
                    topMargin: 4
                }
                text: "x"
                color: closeMinimapArea.containsMouse ? "#fff" : "#999"
                font.pixelSize: 13
                font.bold: true
                MouseArea {
                    id: closeMinimapArea
                    anchors.fill: parent
                    anchors.margins: -4
                    hoverEnabled: true
                    onClicked: mapView.minimapOn = false
                }
            }
            MinimapView {
                source: mapView
                anchors {
                    left: parent.left
                    right: parent.right
                    bottom: parent.bottom
                    top: minimapTitle.bottom
                    margins: 6
                    topMargin: 4
                }
            }
        }


        Rectangle {
            anchors {
                horizontalCenter: parent.horizontalCenter
                top: parent.top
                topMargin: 8
            }
            visible: workspace.app.savedToast.length > 0
            width: toastLabel.implicitWidth + 20
            height: 26
            radius: 5
            color: "#E622432f"
            Text {
                id: toastLabel
                anchors.centerIn: parent
                text: workspace.app.savedToast
                color: "#eaffea"
                font.pixelSize: 12
            }
        }

    }



    Rectangle {
        id: loadingOverlay
        visible: Backend.otbmReader.loading
        anchors.centerIn: parent
        width: Math.min(420, parent.width - 40)
        height: 112
        z: 100
        radius: 2
        color: (("#F02A2A2A"))
        border.width: 1
        border.color: (("#777"))

        Column {
            anchors { fill: parent; margins: 16 }
            spacing: 10

            Text {
                text: qsTranslate("Studio", "Loading map in background")
                color: (("#E0E0E0"))
                font.pixelSize: 13
                font.bold: true
            }
            Text {
                width: parent.width
                text: Backend.otbmReader.loadingStage
                color: (("#C0C0C0"))
                font.pixelSize: 11
                elide: Text.ElideRight
            }
            Rectangle {
                width: parent.width
                height: 7
                radius: 4
                color: (("#151515"))
                Rectangle {
                    width: parent.width * Backend.otbmReader.loadingProgress / 100
                    height: parent.height
                    radius: parent.radius
                    color: (("#4FAE62"))

                    Behavior on width {
                        NumberAnimation { duration: 25; easing.type: Easing.OutCubic }
                    }
                }
            }
        }
    }
}
