pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import Tibia 1.0
import "../style"
import "../themes/fluent/Colors.js" as FluentColors

FocusScope {
    id: panel
    objectName: "searchResultsPanel"
    required property var mapCtrl
    property string searchType: "everything"
    property bool selectionOnly: false
    readonly property bool entitySearch: ["pokemon", "npc", "spawn"].indexOf(searchType) >= 0
    property var markedEntities: ({})
    property var results: []
    property var expanded: ({})
    readonly property int visibleRowCount: rowModel.count
    readonly property bool hasContents: results.some(item => item.contents && item.contents.length > 0)
    property int total: 0
    property bool truncated: false
    property bool loading: false
    property bool pendingSearch: false
    property string status: ""
    readonly property color foreground: ((FluentColors.c("text")))
    readonly property color secondary: ((FluentColors.c("muted")))
    readonly property color accent: ((FluentColors.c("accent")))
    readonly property color surface: ((FluentColors.c("surface")))
    readonly property color line: ((FluentColors.c("border")))
    readonly property var selectedRow: rowAt(resultList.currentIndex)
    signal closed()
    ListModel { id: rowModel }

    function entityKey(item) { return item.entityType + ":" + item.x + "," + item.y + "," + item.z; }
    function markEntity(item, checked) {
        const next=Object.assign({},markedEntities),key=entityKey(item);
        if (checked) next[key]=item; else delete next[key];
        markedEntities=next;
    }
    function selectMarkedEntities() {
        if (!mapCtrl.selectEntityLocations(Object.values(markedEntities),searchType)) {
            status=qsTranslate("Studio", "Some marked objects changed. Refresh and review the selection.");
            return false;
        }
        status=Object.keys(markedEntities).length + " objects selected on map; right-click the map for Batch edit.";
        return true;
    }

    function typeLabel() {
        switch (searchType) {
        case "pokemon": return "Pokémon";
        case "npc": return "NPCs";
        case "spawn": return "Spawns (filter by member name)";
        case "unique": return "Unique IDs";
        case "action": return "Action IDs";
        case "container": return "Containers";
        case "writable": return "Writable items";
        default: return "Everything";
        }
    }
    function openSearch(type, selectedOnly) {
        searchType = type;
        selectionOnly = selectedOnly;
        filter.text = "";
        clearResults();
        runSearch();
        resultList.forceActiveFocus();
    }
    function clearResults() {
        questMenu.close();
        questExport.close();
        rowModel.clear();
        markedEntities = ({});
        results = [];
        total = 0;
        truncated = false;
        expanded = ({});
        rebuildRows();
    }
    function runSearch() {
        questMenu.close();
        questExport.close();
        pendingSearch = true;
        status = "";
        if (loading) mapCtrl.cancelMapQuery();
        else startPendingSearch();
    }
    function startPendingSearch() {
        if (!pendingSearch || mapCtrl.queryBusy) return;
        pendingSearch = false;
        loading = entitySearch ? mapCtrl.startEntitySearch(searchType, filter.text)
                               : mapCtrl.startItemSearch(searchType, selectionOnly);
        if (!loading) status = qsTranslate("Studio", "Search unavailable. Open a map and try again.");
    }
    function applyResponse(response) {
        if (!loading) return;
        questMenu.close();
        questExport.close();
        loading = false;
        if (pendingSearch) {
            Qt.callLater(startPendingSearch);
            return;
        }
        if (response.cancelled === true) { status = qsTranslate("Studio", "Search cancelled."); return; }
        rowModel.clear();
        markedEntities = ({});
        results = response.results || [];
        total = response.total || 0;
        truncated = response.truncated === true;
        expanded = ({});
        rebuildRows();
        status = total ? "" : "No matches found.";
    }
    function close() {
        questMenu.close();
        questExport.close();
        pendingSearch = false;
        if (loading) mapCtrl.cancelMapQuery();
        loading = false;
        closed();
    }
    function cancel() {
        pendingSearch = false;
        if (loading) mapCtrl.cancelMapQuery();
    }
    function invalidateResults() {
        cancel();
        loading = false;
        clearResults();
        status = qsTranslate("Studio", "Map or client changed. Refresh to search again.");
    }
    function itemForKey(key) {
        const path = key.split("/");
        let item = results[Number(path[0])];
        for (let i = 1; item && i < path.length; ++i)
            item = item.contents ? item.contents[Number(path[i])] : null;
        // Removed delegates can outlive a model reset until the next frame.
        return item || ({});
    }
    function rowAt(index) {
        if (index < 0 || index >= rowModel.count) return null;
        const row = rowModel.get(index);
        return {key: row.key, level: row.level, item: itemForKey(row.key)};
    }
    function rowIndex(key) {
        for (let i = 0; i < rowModel.count; ++i)
            if (rowModel.get(i).key === key) return i;
        return -1;
    }
    function buildRows() {
        const next = [];
        const query = filter.text.trim().toLowerCase();
        function append(item, key, level) {
            next.push({key: key, level: level});
            if (expanded[key] && item.contents) {
                for (let i = 0; i < item.contents.length; ++i)
                    append(item.contents[i], key + "/" + i, level + 1);
            }
        }
        for (let i = 0; i < results.length; ++i) {
            const item = results[i];
            const text = [item.name, item.serverId, item.actionId || "", item.uniqueId || "", item.containerPath, item.entityType === "spawn" ? item.memberNames : ""].join(" ").toLowerCase();
            if (!query || text.indexOf(query) >= 0) append(item, String(i), 0);
        }
        return next;
    }
    function rebuildRows() {
        rowModel.clear();
        const next = buildRows();
        if (next.length) rowModel.append(next);
        resultList.currentIndex = -1;
    }
    function viewportAnchor(preferredKey) {
        let index = preferredKey === undefined ? -1 : rowIndex(preferredKey);
        // indexAt uses content coordinates; also check beyond the row spacing.
        for (let offset = 0; index < 0 && offset <= resultList.spacing + 1; ++offset)
            index = resultList.indexAt(1, resultList.contentY + offset);
        const item = resultList.itemAtIndex(index);
        return item ? {key: rowModel.get(index).key, y: item.mapToItem(resultList, 0, 0).y} : null;
    }
    function restoreViewport(anchor) {
        if (!anchor) return;
        let index = rowIndex(anchor.key);
        while (index < 0 && anchor.key.indexOf("/") >= 0) {
            anchor.key = anchor.key.slice(0, anchor.key.lastIndexOf("/"));
            index = rowIndex(anchor.key);
        }
        if (index < 0) return;
        resultList.forceLayout();
        if (!resultList.itemAtIndex(index)) {
            resultList.positionViewAtIndex(index, ListView.Beginning);
            resultList.forceLayout();
        }
        const item = resultList.itemAtIndex(index);
        if (item) {
            const target = resultList.contentY + item.mapToItem(resultList, 0, 0).y - anchor.y;
            resultList.contentY = Math.max(resultList.originY, Math.min(
                resultList.originY + Math.max(0, resultList.contentHeight - resultList.height), target));
        }
    }
    function updateExpandedRows(preferredKey) {
        resultList.cancelFlick();
        const anchor = viewportAnchor(preferredKey);
        let selectedKey = preferredKey === undefined ? (selectedRow ? selectedRow.key : "") : preferredKey;
        const next = buildRows();
        const keys = new Set(next.map(row => row.key));
        // Keep surviving delegates instead of resetting the view's model.
        for (let i = rowModel.count - 1; i >= 0; --i)
            if (!keys.has(rowModel.get(i).key)) rowModel.remove(i);
        for (let i = 0; i < next.length; ++i)
            if (i >= rowModel.count || rowModel.get(i).key !== next[i].key)
                rowModel.insert(i, next[i]);
        while (selectedKey && !keys.has(selectedKey))
            selectedKey = selectedKey.slice(0, Math.max(0, selectedKey.lastIndexOf("/")));
        resultList.currentIndex = selectedKey ? rowIndex(selectedKey) : -1;
        restoreViewport(anchor);
    }
    function toggle(row) {
        const next = Object.assign({}, expanded);
        next[row.key] = !next[row.key];
        expanded = next;
        updateExpandedRows(row.key);
    }
    function setAllExpanded(open) {
        const next = ({});
        function visit(item, key) {
            if (!item.contents || !item.contents.length) return;
            next[key] = true;
            for (let i = 0; i < item.contents.length; ++i)
                visit(item.contents[i], key + "/" + i);
        }
        if (open)
            for (let i = 0; i < results.length; ++i) visit(results[i], String(i));
        expanded = next;
        updateExpandedRows();
    }
    function navigate(index) {
        if (!rowModel.count) return;
        resultList.currentIndex = Math.max(0, Math.min(rowModel.count - 1, index));
        resultList.positionViewAtIndex(resultList.currentIndex, ListView.Contain);
    }
    function goToSelected() {
        if (!selectedRow) return;
        const item = selectedRow.item;
        if (item.entityType) {
            if (!mapCtrl.focusEntityAt(item.x, item.y, item.z, item.entityType))
                status = qsTranslate("Studio", "This object changed. Refresh to search again.");
        } else mapCtrl.centerOnPosition(item.x, item.y, item.z);
    }
    function copyQuest(item, metadata) {
        if (!item || !item.uniqueId) return;
        const details = metadata || {};
        const quest = {
            name: details.name || "",
            position: {x: item.x, y: item.y, z: item.z},
            uniqueId: item.uniqueId,
            actionId: item.actionId || 0,
            storageId: details.storageId === undefined ? item.uniqueId : details.storageId,
            storageValue: details.storageValue === undefined ? 1 : details.storageValue,
            rewards: (item.contents || []).map(content => ({id: content.serverId, name: content.name || ""}))
        };
        Backend.fileTools.setClipboard(JSON.stringify(quest, null, 4));
    }
    function storageNumber(text, signed) {
        const input = text.trim();
        const value = Number(input);
        return (signed ? /^-?\d+$/ : /^\d+$/).test(input) && Number.isSafeInteger(value) ? value : null;
    }
    function prepareQuestExport(item) {
        if (!item || !item.uniqueId) return;
        questExport.questItem = item;
        questName.text = "";
        questStorageId.text = String(item.uniqueId);
        questStorageValue.text = "1";
        questExport.open();
    }
    function openQuestMenu(index, x, y) {
        const row = rowAt(index);
        if (!row || !row.item.uniqueId) return;
        resultList.currentIndex = index;
        resultList.forceActiveFocus();
        questMenu.questItem = row.item;
        questMenu.popup(x, y);
    }
    Connections {
        target: panel.mapCtrl
        function onItemSearchFinished(response) { panel.applyResponse(response); }
        function onQueryBusyChanged() {
            if (!panel.mapCtrl.queryBusy) Qt.callLater(panel.startPendingSearch);
        }
        function onReadersChanged() { panel.invalidateResults(); }
    }
    Connections {
        target: panel.mapCtrl.otbm || null
        function onLoadedChanged() { panel.invalidateResults(); }
    }
    Connections {
        target: panel.mapCtrl.otb || null
        function onModelReset() { panel.invalidateResults(); }
    }
    Connections {
        target: panel.mapCtrl.dat || null
        function onModelReset() { panel.invalidateResults(); }
    }
    Keys.onEscapePressed: event => { close(); event.accepted = true; }
    onVisibleChanged: { if (!visible) { questMenu.close(); questExport.close(); } }

    DmeMenu {
        id: questMenu; objectName: "searchResultsQuestMenu"
        parent: panel
        property var questItem: null
        onClosed: questItem = null
        DmeMenuItem {
            objectName: "searchResultsCopyQuest"
            text: qsTranslate("Studio", "Copy quest…")
            enabled: !!questMenu.questItem && !!questMenu.questItem.uniqueId
            onTriggered: panel.prepareQuestExport(questMenu.questItem)
        }
    }

    DmeDialog {
        id: questExport; objectName: "searchResultsQuestExport"
        parent: Overlay.overlay
        movable: false
        title: qsTranslate("Studio", "Copy quest as JSON")
        width: Math.min(440, parent ? parent.width - 20 : 440)
        height: Math.min(implicitHeight, parent ? parent.height - 20 : implicitHeight)
        property var questItem: null
        readonly property var storageId: panel.storageNumber(questStorageId.text, false)
        readonly property var storageValue: panel.storageNumber(questStorageValue.text, true)
        readonly property bool canCopy: !!questItem && questName.text.trim().length > 0
            && storageId !== null && storageValue !== null
        function copy() {
            if (!canCopy) return;
            panel.copyQuest(questItem, {name: questName.text.trim(), storageId: storageId, storageValue: storageValue});
            accept();
        }
        onOpened: questName.focusEditor()
        onClosed: questItem = null
        contentItem: Flickable {
            objectName: "questExportFormScroll"
            implicitHeight: questForm.implicitHeight
            contentHeight: questForm.implicitHeight
            clip: true; boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            Column {
                id: questForm
                width: parent.width; spacing: 8
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: questExport.questItem ? "UID: " + questExport.questItem.uniqueId
                        + "   AID: " + (questExport.questItem.actionId || 0)
                        + "\nPosition: [" + questExport.questItem.x + ", " + questExport.questItem.y + ", " + questExport.questItem.z + "]" : ""
                    color: panel.secondary; font.pixelSize: 11
                }
                Text { text: qsTranslate("Studio", "Quest name"); color: panel.foreground; font.pixelSize: 12 }
                DmeTextField {
                    id: questName; objectName: "questExportName"
                    width: parent.width; placeholderText: qsTranslate("Studio", "Quest display name (required)")
                    onAccepted: questExport.copy()
                }
                Text { text: qsTranslate("Studio", "Storage ID"); color: panel.foreground; font.pixelSize: 12 }
                DmeTextField {
                    id: questStorageId; objectName: "questExportStorageId"
                    width: parent.width; placeholderText: qsTranslate("Studio", "Player storage checked by the server")
                    onAccepted: questExport.copy()
                }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: qsTranslate("Studio", "Starts with the chest UID. Verify it against your server script: player storage may use a different ID.")
                    color: panel.secondary; font.pixelSize: 11
                }
                Text { text: qsTranslate("Studio", "Completion value"); color: panel.foreground; font.pixelSize: 12 }
                DmeTextField {
                    id: questStorageValue; objectName: "questExportStorageValue"
                    width: parent.width; placeholderText: qsTranslate("Studio", "Usually 1 for a simple chest quest")
                    onAccepted: questExport.copy()
                }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    visible: questExport.storageId === null || questExport.storageValue === null
                    text: qsTranslate("Studio", "Enter a non-negative whole storage ID and a whole completion value.")
                    color: panel.secondary; font.pixelSize: 11
                }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: qsTranslate("Studio", "Rewards include this item's immediate contents. Multi-stage quests and reward choices need additional server metadata.")
                    color: panel.secondary; font.pixelSize: 11
                }
            }
        }
        footer: Item {
            implicitHeight: exportButtons.implicitHeight + 16
            Row {
                id: exportButtons
                anchors { right: parent.right; bottom: parent.bottom; rightMargin: questExport.rightPadding; bottomMargin: 8 }
                spacing: 8
                DmeButton {
                    objectName: "questExportCopy"
                    text: qsTranslate("Studio", "Copy JSON"); width: Math.min(100, (questExport.availableWidth - 8) / 2)
                    enabled: questExport.canCopy
                    onClicked: questExport.copy()
                }
                DmeButton {
                    objectName: "questExportCancel"
                    text: qsTranslate("Studio", "Cancel"); width: Math.min(100, (questExport.availableWidth - 8) / 2)
                    onClicked: questExport.reject()
                }
            }
        }
    }

    DmePanel { anchors.fill: parent }
    MouseArea { anchors.fill: parent }
    Column {
        id: heading
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
        spacing: 7
        Item {
            width: parent.width; height: 26
            Text {
                anchors { left: parent.left; right: closeButton.left; verticalCenter: parent.verticalCenter }
                text: qsTranslate("Studio", "Search Results"); color: panel.foreground; font.pixelSize: 13; font.bold: true
            }
            DmeButton {
                id: closeButton; objectName: "searchResultsClose"
                anchors.right: parent.right; width: 28; text: "×"
                onClicked: panel.close()
            }
        }
        Text {
            width: parent.width; wrapMode: Text.Wrap
            text: panel.typeLabel() + (panel.selectionOnly ? " on selection" : " on map")
            color: panel.foreground; font.pixelSize: 12; font.bold: true
        }
        DmeTextField {
            id: filter; objectName: "searchResultsFilter"
            width: parent.width
            placeholderText: panel.entitySearch ? "Name / level variant (Enter searches all)…" : "Filter name, item ID, AID or UID…"
            onAccepted: { if (panel.entitySearch) panel.runSearch(); }
            onTextChanged: { questMenu.close(); questExport.close(); panel.rebuildRows(); }
        }
        Row {
            id: summaryRow
            width: parent.width; spacing: 6
            readonly property real buttonWidth: Math.min(85, (width - 55 - 12) / 2)
            Text {
                objectName: "searchResultsSummary"
                width: parent.width - 2 * summaryRow.buttonWidth - 12; wrapMode: Text.Wrap
                anchors.verticalCenter: parent.verticalCenter
                text: panel.pendingSearch ? "Waiting for current map query…"
                    : panel.loading ? "Searching… " + panel.mapCtrl.queryProgress + "%"
                    : panel.status || (panel.truncated ? "Showing " + panel.results.length + " of " + panel.total + " matches"
                                                      : panel.total + " match(es)")
                color: panel.secondary; font.pixelSize: 11
            }
            DmeButton {
                objectName: "searchResultsExpandAll"
                width: summaryRow.buttonWidth; text: qsTranslate("Studio", "Expand All"); enabled: panel.hasContents
                onClicked: panel.setAllExpanded(true)
            }
            DmeButton {
                objectName: "searchResultsCollapseAll"
                width: summaryRow.buttonWidth; text: qsTranslate("Studio", "Collapse All"); enabled: panel.hasContents
                onClicked: panel.setAllExpanded(false)
            }
        }
        Row {
            visible: panel.entitySearch
            width: parent.width
            spacing: 6
            DmeButton {
                objectName: "searchResultsMarkAll"
                width: (parent.width-6)/2
                text: qsTranslate("Studio", "Mark all shown")
                onClicked: { for (const item of panel.results) if (item.entityType) panel.markEntity(item,true); }
            }
            DmeButton {
                objectName: "searchResultsSelectMarked"
                width: (parent.width-6)/2
                text: qsTranslate("Studio", "Select (") + Object.keys(panel.markedEntities).length + ")"
                enabled: Object.keys(panel.markedEntities).length > 0
                onClicked: panel.selectMarkedEntities()
            }
        }
    }
    ListView {
        id: resultList; objectName: "searchResultsList"
        anchors { left: parent.left; right: parent.right; top: heading.bottom; bottom: footer.top; margins: 6; rightMargin: 16 }
        clip: true; model: rowModel; spacing: 3
        highlightMoveDuration: 0
        // Expansion must not scroll a selected row into view. Keyboard
        // navigation explicitly reveals its destination instead.
        highlightFollowsCurrentItem: false
        Keys.onUpPressed: panel.navigate(currentIndex - 1)
        Keys.onDownPressed: panel.navigate(currentIndex + 1)
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Home) panel.navigate(0);
            else if (event.key === Qt.Key_End) panel.navigate(count - 1);
            else event.accepted = false;
        }
        Keys.onReturnPressed: panel.goToSelected()
        Keys.onEnterPressed: panel.goToSelected()
        Keys.onRightPressed: { if (panel.selectedRow && panel.selectedRow.item.isContainer && !panel.expanded[panel.selectedRow.key]) panel.toggle(panel.selectedRow); }
        Keys.onLeftPressed: { if (panel.selectedRow && panel.expanded[panel.selectedRow.key]) panel.toggle(panel.selectedRow); }
        delegate: Item {
            id: row
            required property string key
            required property int level
            required property int index
            CheckBox {
                z: 3
                visible: !!row.item.entityType
                anchors.top: parent.top; anchors.right: parent.right
                width: 28; height: 28
                checked: !!panel.markedEntities[panel.entityKey(row.item)]
                onClicked: panel.markEntity(row.item,checked)
                Accessible.name: "Mark " + (row.item.name || "Spawn") + " at " + row.item.x + ", " + row.item.y + ", " + row.item.z
            }
            readonly property var item: panel.itemForKey(key)
            readonly property real indent: Math.min(level, 4) * 20
            readonly property bool inGroup: level > 0 || !!panel.expanded[key]
            objectName: "searchResultRow_" + key
            width: resultList.width
            height: details.implicitHeight + 12
            Rectangle {
                objectName: "searchResultCard_" + row.key
                x: row.indent; width: parent.width - x; height: parent.height
                color: resultList.currentIndex === row.index ? Qt.tint(panel.surface, Qt.rgba(panel.accent.r, panel.accent.g, panel.accent.b, 0.22))
                    : mouse.containsMouse ? Qt.tint(panel.surface, "#16808080")
                    : row.inGroup ? Qt.tint(panel.surface, Qt.rgba(panel.accent.r, panel.accent.g, panel.accent.b, 0.07)) : panel.surface
                border.color: resultList.currentIndex === row.index ? panel.accent : panel.line
            }
            Rectangle {
                objectName: "searchResultGroupRail_" + row.key
                visible: row.inGroup
                x: 0; y: row.level > 0 ? -resultList.spacing : 0
                width: 3; height: row.height - y
                color: panel.accent
            }
            Rectangle {
                visible: row.level > 0
                x: 3; y: 22; width: Math.max(0, row.indent - x); height: 1
                color: panel.accent
            }
            MouseArea {
                id: mouse; anchors.fill: parent; hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: event => {
                    if (event.button === Qt.RightButton) {
                        const point = mapToItem(panel, event.x, event.y);
                        panel.openQuestMenu(row.index, point.x, point.y);
                    } else {
                        resultList.currentIndex = row.index;
                        resultList.forceActiveFocus();
                    }
                }
                onDoubleClicked: event => {
                    if (event.button !== Qt.LeftButton) return;
                    resultList.currentIndex = row.index;
                    panel.goToSelected();
                }
            }
            Image {
                id: icon
                x: 6 + row.indent; y: 8; width: 28; height: 28
                fillMode: Image.PreserveAspectFit; smooth: false
                source: {
                    if (!row.item.entityType)
                        return row.item.clientId > 0 ? "image://paletteitem/" + row.item.clientId + "/" + Backend.sprReader.itemImagesRevision : "";
                    const preview = row.item.lookType > 0 ? Backend.datReader.outfitPreview(row.item.lookType)
                        : row.item.lookItem > 0 ? Backend.datReader.itemPreview(Backend.otbReader.clientIdForServerId(row.item.lookItem)) : ({});
                    return preview.ids && preview.ids.length ? Backend.sprReader.itemImageSource(preview.ids, preview.width, preview.height, 1) : "";
                }
            }
            Column {
                id: details
                anchors { left: icon.right; right: parent.right; top: parent.top; leftMargin: 6; rightMargin: 6; topMargin: 6 }
                spacing: 3
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: (row.item.name || "Item") + (row.item.stackable && row.item.count > 1 ? " ×" + row.item.count : "")
                    color: panel.foreground; font.pixelSize: 12; font.bold: true
                }
                Text {
                    objectName: "searchResultIds_" + row.key
                    width: parent.width; wrapMode: Text.Wrap
                    text: row.item.entityType ? (row.item.entityType === "spawn"
                        ? "Radius: " + row.item.radius + " · Members: " + row.item.memberCount
                        : "Respawn: " + row.item.respawn + "s"
                            + (row.item.levelMin ? " · Level: " + row.item.levelMin + "–" + row.item.levelMax : "")
                            + (row.item.hasOwner ? " · Spawn: [" + row.item.ownerX + ", " + row.item.ownerY + ", " + row.item.ownerZ + "] · Radius: " + row.item.radius : " · No recorded spawn owner"))
                        : "Item ID: " + row.item.serverId
                            + (row.item.actionId ? "   AID: " + row.item.actionId : "")
                            + (row.item.uniqueId ? "   UID: " + row.item.uniqueId : "")
                    color: panel.accent; font.pixelSize: 11
                }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: qsTranslate("Studio", "Position: [") + row.item.x + ", " + row.item.y + ", " + row.item.z + "]"
                    color: panel.secondary; font.pixelSize: 11
                }
                Text {
                    width: parent.width; visible: !!row.item.containerPath; wrapMode: Text.Wrap
                    text: qsTranslate("Studio", "Inside: ") + (row.item.containerPath || "")
                    color: panel.secondary; font.pixelSize: 10
                }
                DmeButton {
                    objectName: "searchResultContents_" + row.key
                    visible: !!row.item.isContainer
                    width: parent.width
                    text: row.item.childCount ? (panel.expanded[row.key] ? "▾ " : "▸ ") + qsTranslate("Studio", "Contents (") + row.item.childCount + ")" : qsTranslate("Studio", "Empty container")
                    enabled: row.item.childCount > 0
                    onClicked: panel.toggle(panel.rowAt(row.index))
                }
            }
        }
    }
    DmeScrollBar {
        anchors { right: parent.right; top: resultList.top; bottom: resultList.bottom; rightMargin: 3 }
        flickable: resultList
    }
    Row {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 }
        spacing: 6; height: 28
        DmeButton {
            objectName: "searchResultsGoTo"
            width: (parent.width - 6) / 2; text: qsTranslate("Studio", "Go To"); enabled: panel.selectedRow !== null
            onClicked: panel.goToSelected()
        }
        DmeButton {
            objectName: "searchResultsRefresh"
            width: (parent.width - 6) / 2; text: panel.loading || panel.pendingSearch ? "Cancel" : "Refresh"
            onClicked: panel.loading || panel.pendingSearch ? panel.cancel() : panel.runSearch()
        }
    }
}
