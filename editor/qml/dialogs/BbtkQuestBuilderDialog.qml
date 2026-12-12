pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "../style"
import "../themes/fluent/Colors.js" as FluentColors

DmeDialog {
    id: root
    title: qsTranslate("Studio", "Quest Builder — draft only")
    movable: false
    required property var service
    required property real viewportWidth
    required property real viewportHeight
    width: Math.min(880, Math.max(1, viewportWidth-24))
    height: Math.min(820, Math.max(1, viewportHeight-24))
    property var configuration: ({})
    property var pasteAnchor: [0,0,7]
    property string referenceId: ""
    property var startNpc: null
    property var returnNpc: null
    property var objectives: []
    property var rewardItems: []
    property var bossTeam: []
    property int nextStep: 1
    property string notice: ""
    readonly property bool ready: service.hasBuilderChoices && !service.busy
    readonly property var choices: service.hasBuilderChoices ? service.builderChoices : ({})
    readonly property var catalogue: choices.catalogue || ({})
    readonly property var speciesRows: {
        const rows=catalogue.species || {};
        const term=speciesSearch.text.trim().toLowerCase();
        return Object.keys(rows).map(key=>({key:key,name:rows[key]}))
            .filter(row=>(row.name+" "+row.key).toLowerCase().includes(term))
            .sort((a,b)=>a.name.localeCompare(b.name));
    }
    readonly property var itemRows: {
        const rows=catalogue.items || {};
        const term=itemSearch.text.trim().toLowerCase();
        return Object.keys(rows).map(key=>({id:Number(key),name:rows[key].name}))
            .filter(row=>(row.name+" "+row.id).toLowerCase().includes(term))
            .sort((a,b)=>a.name.localeCompare(b.name)||a.id-b.id);
    }
    readonly property var npcRows: {
        const term=npcSearch.text.trim().toLowerCase();
        return (choices.npc || []).filter(row=>(row.npcName+" "+row.position.join(",")).toLowerCase().includes(term));
    }
    readonly property var shownSpecies: speciesRows.slice(0,300)
    readonly property var shownItems: itemRows.slice(0,300)
    readonly property var shownNpcs: npcRows.slice(0,300)
    readonly property bool boss: goalKind.currentIndex===3
    readonly property bool collect: goalKind.currentIndex===2
    readonly property bool wild: goalKind.currentIndex===0 || goalKind.currentIndex===1
    readonly property string draftJson: JSON.stringify({
        schema:"bbtk-quest-drafts-v1",activation:"NONE",quests:[{
            key:"bbtk.custom."+slug.text.trim(),title:questTitle.text,
            referenceId:referenceId.length ? referenceId : null,
            minimumPartnerLevel:minimumLevel.value,prerequisites:[],repeatPolicy:"once",
            start:startNpc,turnIn:returnNpc,
            dialogue:{offer:offerText.text,progress:progressText.text,complete:completeText.text},
            objectives:objectives,reward:{trainerXp:xp.value,coins:coins.value,items:rewardItems}
        }]
    })
    readonly property bool reviewed: service.hasBuilderReview && service.currentBuilderDraft(draftJson)
    readonly property bool exported: service.hasBuilderCandidate && service.currentBuilderCandidate(draftJson)
    onShownNpcsChanged: npcPicker.currentIndex=-1
    onShownSpeciesChanged: speciesPicker.currentIndex=-1
    onShownItemsChanged: itemPicker.currentIndex=-1
    onOpened: {
        notice="";
        service.startBuilderChoices(configuration);
    }
    onClosed: { if (service.busy) service.cancel() }
    function npcText(row) {
        return row ? row.npcName+" · "+row.position.join(", ") : "Not selected";
    }
    function goalText(row) {
        if (row.type==="collect") return "Collect item "+row.itemId+" × "+row.count;
        if (row.type==="boss") return "Boss: "+row.team.map(member=>member.species+" Lv"+member.level).join(", ")+" · "+row.durationSeconds+"s";
        return row.type+" "+row.species+" × "+row.count+" · min Lv"+row.minimumWildLevel+(row.region ? " · Z"+row.region.floor : "");
    }
    function chosenNpc() {
        const row=shownNpcs[npcPicker.currentIndex];
        return row ? {npcName:row.npcName,position:Array.from(row.position)} : null;
    }
    function selectedSpecies() { return shownSpecies[speciesPicker.currentIndex] || null; }
    function selectedItem() { return shownItems[itemPicker.currentIndex] || null; }
    function region() { return {rect:[rx1.value,ry1.value,rx2.value,ry2.value],floor:rz.value}; }
    function setRegionFromAnchor() {
        rx1.value=pasteAnchor[0]; ry1.value=pasteAnchor[1];
        rx2.value=Math.min(65535,pasteAnchor[0]+8); ry2.value=Math.min(65535,pasteAnchor[1]+8);
        rz.value=pasteAnchor[2]; ex.value=pasteAnchor[0]; ey.value=pasteAnchor[1]; ez.value=pasteAnchor[2];
    }
    function appendGoal() {
        if (objectives.length>=16) return;
        let row={key:"objective-"+nextStep,type:["hunt","catch","collect","boss"][goalKind.currentIndex]};
        if (wild) {
            const species=selectedSpecies();
            if (!species) {notice=qsTranslate("Studio", "Select a species.");return;}
            row.species=species.key;row.count=goalCount.value;row.minimumWildLevel=wildLevel.value;
            row.region=regionEnabled.checked ? region() : null;
        } else if (collect) {
            const item=selectedItem();
            if (!item) {notice=qsTranslate("Studio", "Select an item.");return;}
            if (objectives.some(o=>o.type==="collect"&&o.itemId===item.id)) {notice=qsTranslate("Studio", "Combine duplicate collect item IDs.");return;}
            row.itemId=item.id;row.count=goalCount.value;
        } else if (boss) {
            if (!bossTeam.length) {notice=qsTranslate("Studio", "Add at least one boss opponent.");return;}
            row.team=bossTeam.slice();row.arena=region();row.entry=[ex.value,ey.value,ez.value];row.durationSeconds=seconds.value;
        } else return;
        objectives=objectives.concat([row]);nextStep++;notice="";
        if (boss) bossTeam=[];
    }
    function shiftGoal(index,delta) {
        const other=index+delta;
        if (other<0 || other>=objectives.length) return;
        const copy=objectives.slice(); const value=copy[index];
        copy[index]=copy[other]; copy[other]=value; objectives=copy;
    }
    function appendReward() {
        const item=selectedItem();
        if (!item || rewardItems.length>=32) return;
        if (rewardItems.some(row=>row.itemId===item.id)) {notice=qsTranslate("Studio", "Combine duplicate reward item IDs.");return;}
        rewardItems=rewardItems.concat([{itemId:item.id,count:rewardCount.value}]);notice="";
    }
    function newDraft() {
        slug.text="";questTitle.text="";referenceId="";minimumLevel.value=1;
        startNpc=null;returnNpc=null;objectives=[];rewardItems=[];bossTeam=[];nextStep=1;
        offerText.text="";progressText.text="";completeText.text="";xp.value=0;coins.value=0;
        notice=qsTranslate("Studio", "New draft form. No file deleted.");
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
                width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Create an inert one-time quest draft from the saved destination. NPC placement and base catalogue choices are evidence only. No runtime, map or save changes. One quest per form; chained bundles remain a later UI feature.")
            }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: qsTranslate("Studio", "Reload saved-map choices"); enabled: !root.service.busy; onClicked: root.service.startBuilderChoices(root.configuration) }
                DmeButton { text: qsTranslate("Studio", "Cancel job"); enabled: root.service.busy; onClicked: root.service.cancel() }
                DmeButton { text: qsTranslate("Studio", "Close"); enabled: !root.service.busy; onClicked: root.close() }
            }
            Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: qsTranslate("StudioMessage", root.service.status) }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text")
                text: root.service.hasBuilderChoices ? qsTranslate("Studio", "Saved map: ")+(root.choices.map.map.name || "")+" · "+root.npcRows.length+qsTranslate("Studio", " matching NPCs") : qsTranslate("Studio", "Load a saved map before authoring.")
            }
            Text { width: parent.width; color: FluentColors.c("text"); font.bold: true; text: qsTranslate("Studio", "1. Quest identity") }
            DmeTextField { id: slug; width: parent.width; enabled: !root.service.busy; placeholderText: qsTranslate("Studio", "Custom key suffix (e.g. danger-room-1)") }
            DmeTextField { id: questTitle; width: parent.width; enabled: !root.service.busy; placeholderText: qsTranslate("Studio", "Quest title") }
            Row {
                spacing: 8
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Minimum partner level"); anchors.verticalCenter: parent.verticalCenter }
                DmeSpinBox { id: minimumLevel; from: 1; to: 100; value: 1; width: 100; enabled: !root.service.busy }
            }
            Text { width: parent.width; color: FluentColors.c("text"); wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: qsTranslate("Studio", "Source reference: ")+(root.referenceId || "None") }
            DmeButton { text: qsTranslate("Studio", "Clear source reference"); enabled: !root.service.busy && root.referenceId.length>0; onClicked: root.referenceId="" }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text { color: FluentColors.c("text"); font.bold: true; text: qsTranslate("Studio", "2. NPC anchors and dialogue") }
            DmeTextField { id: npcSearch; width: parent.width; enabled: root.ready; placeholderText: qsTranslate("Studio", "Search saved NPC name or X,Y,Z") }
            DmeComboBox { id: npcPicker; width: parent.width; enabled: root.ready; model: root.shownNpcs.map(row=>root.npcText(row)) }
            Text { width: parent.width; color: FluentColors.c("text"); text: root.shownNpcs.length+" / "+root.npcRows.length+" matching anchors (refine search if needed)" }
            Flow {
                width: parent.width; spacing: 6
                DmeButton { text: qsTranslate("Studio", "Set start NPC"); enabled: root.ready && npcPicker.currentIndex>=0; onClicked: root.startNpc=root.chosenNpc() }
                DmeButton { text: qsTranslate("Studio", "Set return NPC"); enabled: root.ready && npcPicker.currentIndex>=0; onClicked: root.returnNpc=root.chosenNpc() }
                DmeButton { text: qsTranslate("Studio", "Return to start NPC"); enabled: !root.service.busy && root.startNpc!==null; onClicked: root.returnNpc=root.startNpc }
            }
            Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: qsTranslate("Studio", "Start: ")+root.npcText(root.startNpc)+qsTranslate("Studio", "\nReturn: ")+root.npcText(root.returnNpc) }
            DmeTextField { id: offerText; width: parent.width; enabled: !root.service.busy; placeholderText: qsTranslate("Studio", "Offer dialogue") }
            DmeTextField { id: progressText; width: parent.width; enabled: !root.service.busy; placeholderText: qsTranslate("Studio", "In-progress dialogue") }
            DmeTextField { id: completeText; width: parent.width; enabled: !root.service.busy; placeholderText: qsTranslate("Studio", "Completion dialogue") }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text { color: FluentColors.c("text"); font.bold: true; text: qsTranslate("Studio", "3. Ordered objectives (")+root.objectives.length+"/16)" }
            DmeComboBox { id: goalKind; width: parent.width; enabled: root.ready; currentIndex: 0; model: ["Hunt Pokémon","Catch Pokémon","Collect item","Boss encounter"] }
            DmeTextField { id: speciesSearch; width: parent.width; visible: root.wild||root.boss; enabled: root.ready; placeholderText: qsTranslate("Studio", "Find a base Pokémon") }
            DmeComboBox { id: speciesPicker; width: parent.width; visible: root.wild||root.boss; enabled: root.ready; model: root.shownSpecies.map(row=>row.name+" ("+row.key+")") }
            Text { visible: root.wild||root.boss; color: FluentColors.c("text"); text: root.shownSpecies.length+" / "+root.speciesRows.length+" species" }
            // Shared item picker also used for rewards; always visible.
            DmeTextField { id: itemSearch; width: parent.width; enabled: root.ready; placeholderText: qsTranslate("Studio", "Find objective/reward item by name or ID") }
            DmeComboBox { id: itemPicker; width: parent.width; enabled: root.ready; model: root.shownItems.map(row=>row.name+" · "+row.id) }
            Text { color: FluentColors.c("text"); text: root.shownItems.length+" / "+root.itemRows.length+" items (refine search if needed)" }
            Flow {
                width: parent.width; spacing: 8; visible: root.wild||root.collect
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Quantity") }
                DmeSpinBox { id: goalCount; from: 1; to: 100000; value: 5; width: 110; enabled: root.ready }
                Text { visible: root.wild; color: FluentColors.c("text"); text: qsTranslate("Studio", "Minimum wild level") }
                DmeSpinBox { id: wildLevel; visible: root.wild; from: 1; to: 100; value: 1; width: 90; enabled: root.ready }
            }
            DmeCheckBox { id: regionEnabled; visible: root.wild; checked: false; enabled: root.ready; text: qsTranslate("Studio", "Restrict hunt/catch to rectangle"); onClicked: checked=!checked }
            Column {
                width: parent.width; spacing: 5; visible: root.boss || (root.wild && regionEnabled.checked)
                Text { width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text"); text: qsTranslate("Studio", "Single-floor objective rectangle (inclusive). Choose coordinates from your saved map.") }
                DmeButton { text: qsTranslate("Studio", "Use paste anchor + 8 tiles as starting bounds"); enabled: root.ready; onClicked: root.setRegionFromAnchor() }
                Flow {
                    width: parent.width; spacing: 6
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "X1") }
                    DmeSpinBox { id: rx1; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Y1") }
                    DmeSpinBox { id: ry1; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "X2") }
                    DmeSpinBox { id: rx2; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Y2") }
                    DmeSpinBox { id: ry2; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: "Z" }
                    DmeSpinBox { id: rz; from: 0; to: 15; value: 7; width: 60; enabled: root.ready }
                }
            }
            Column {
                width: parent.width; spacing: 6; visible: root.boss
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Boss team (")+root.bossTeam.length+"/6)" }
                Flow {
                    width: parent.width; spacing: 6
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Opponent level") }
                    DmeSpinBox { id: bossLevel; from: 1; to: 100; value: 50; width: 90; enabled: root.ready }
                    DmeButton {
                        text: qsTranslate("Studio", "Add selected Pokémon"); enabled: root.ready && speciesPicker.currentIndex>=0 && root.bossTeam.length<6
                        onClicked: {
                            const sp=root.selectedSpecies();
                            if (sp) root.bossTeam=root.bossTeam.concat([{species:sp.key,level:bossLevel.value}]);
                        }
                    }
                    DmeButton { text: qsTranslate("Studio", "Remove last"); enabled: root.ready && root.bossTeam.length>0; onClicked: root.bossTeam=root.bossTeam.slice(0,-1) }
                }
                Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: root.bossTeam.map(row=>row.species+" Lv"+row.level).join(", ") }
                Flow {
                    width: parent.width; spacing: 6
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Entry X") }
                    DmeSpinBox { id: ex; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: "Y" }
                    DmeSpinBox { id: ey; from: 0; to: 65535; width: 95; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: "Z" }
                    DmeSpinBox { id: ez; from: 0; to: 15; value: 7; width: 60; enabled: root.ready }
                    Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Time (seconds)") }
                    DmeSpinBox { id: seconds; from: 60; to: 3600; value: 300; width: 95; enabled: root.ready }
                }
            }
            DmeButton { text: qsTranslate("Studio", "Add objective"); enabled: root.ready && root.objectives.length<16; onClicked: root.appendGoal() }
            Repeater {
                model: root.objectives
                delegate: Column {
                    id: goalRow
                    required property int index
                    required property var modelData
                    width: form.width; spacing: 3
                    Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: (goalRow.index+1)+". "+root.goalText(goalRow.modelData) }
                    Flow {
                        width: parent.width; spacing: 6
                        DmeButton { text: "↑"; enabled: !root.service.busy && goalRow.index>0; onClicked: root.shiftGoal(goalRow.index,-1) }
                        DmeButton { text: "↓"; enabled: !root.service.busy && goalRow.index<root.objectives.length-1; onClicked: root.shiftGoal(goalRow.index,1) }
                        DmeButton { text: qsTranslate("Studio", "Remove"); enabled: !root.service.busy; onClicked: root.objectives=root.objectives.filter((row,i)=>i!==goalRow.index) }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text { color: FluentColors.c("text"); font.bold: true; text: qsTranslate("Studio", "4. One-time reward") }
            Flow {
                width: parent.width; spacing: 8
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Trainer EXP") }
                DmeSpinBox { id: xp; from: 0; to: 100000000; width: 140; enabled: !root.service.busy }
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Wallet coins") }
                DmeSpinBox { id: coins; from: 0; to: 999999; width: 120; enabled: !root.service.busy }
            }
            Flow {
                width: parent.width; spacing: 6
                Text { color: FluentColors.c("text"); text: qsTranslate("Studio", "Reward item quantity") }
                DmeSpinBox { id: rewardCount; from: 1; to: 999999; value: 1; width: 110; enabled: root.ready }
                DmeButton { text: qsTranslate("Studio", "Add selected item from picker above"); enabled: root.ready && itemPicker.currentIndex>=0 && root.rewardItems.length<32; onClicked: root.appendReward() }
            }
            Repeater {
                model: root.rewardItems
                delegate: Flow {
                    id: rewardRow
                    required property int index
                    required property var modelData
                    width: form.width; spacing: 8
                    Text { color: FluentColors.c("text"); textFormat: Text.PlainText; text: qsTranslate("Studio", "Item ")+rewardRow.modelData.itemId+" × "+rewardRow.modelData.count }
                    DmeButton { text: qsTranslate("Studio", "Remove"); enabled: !root.service.busy; onClicked: root.rewardItems=root.rewardItems.filter((row,i)=>i!==rewardRow.index) }
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#50565e" }
            Text { width: parent.width; color: FluentColors.c("text"); text: qsTranslate("Studio", "5. Review and export test-only package"); font.bold: true }
            Flow {
                width: parent.width; spacing: 6
                DmeButton {
                    text: qsTranslate("Studio", "Review quest draft")
                    enabled: root.ready && root.startNpc!==null && root.returnNpc!==null && root.objectives.length>0
                        && slug.text.trim().length>0 && questTitle.text.trim().length>0
                    onClicked: {root.notice="";root.service.startBuilderReview(root.configuration,root.draftJson)}
                }
                DmeButton {
                    text: qsTranslate("Studio", "Copy reviewed draft JSON")
                    enabled: root.reviewed && !root.service.busy
                    onClicked: root.notice=root.service.copyBuilderDraft(root.draftJson) ? qsTranslate("Studio", "Inert draft copied. Save it locally; not a playable quest.") : qsTranslate("Studio", "Draft changed; validate again.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Copy review JSON")
                    enabled: root.reviewed && !root.service.busy
                    onClicked: root.notice=root.service.copyReport() ? qsTranslate("Studio", "Review copied.") : qsTranslate("Studio", "No review copied.")
                }
                DmeButton {
                    text: qsTranslate("Studio", "Export test-only quest package…")
                    enabled: root.reviewed && !root.service.busy
                    onClicked: exportConfirm.open()
                }
                DmeButton { text: qsTranslate("Studio", "New draft…"); enabled: !root.service.busy; onClicked: resetDialog.open() }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text")
                text: root.reviewed ? qsTranslate("StudioMessage", root.service.builderReviewText) : root.exported ? qsTranslate("Studio", "Test-only package prepared. No quest activated.") : qsTranslate("Studio", "Review will appear here. Changing the form requires revalidation.")
            }
            Column {
                width: parent.width; spacing: 6; visible: root.exported
                Text {
                    width: parent.width; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText; color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Payload SHA-256: ")+root.service.builderCandidateSha
                }
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                    text: qsTranslate("Studio", "Save in a separate scratch folder, outside the checkout and map folder. Build admission will recheck the world and package. Existing files are never overwritten.")
                }
                Flow {
                    width: parent.width; spacing: 6
                    DmeButton {
                        text: qsTranslate("Studio", "Save quest package…"); enabled: root.exported
                        onClicked: packageFolder.open()
                    }
                    DmeButton {
                        text: qsTranslate("Studio", "Copy test package JSON"); enabled: root.exported
                        onClicked: root.notice=root.service.copyBuilderCandidate(root.draftJson)?qsTranslate("Studio", "Test-only package copied."):qsTranslate("Studio", "Package changed; review again.")
                    }
                }
            }
            Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: root.notice }
            Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: FluentColors.c("text"); text: qsTranslate("StudioMessage", root.service.status) }
            DmeButton { text: qsTranslate("Studio", "Close"); enabled: !root.service.busy; onClicked: root.close() }
        }
    }
    FolderDialog {
        id: packageFolder
        title: qsTranslate("Studio", "Choose a separate quest package scratch folder")
        onAccepted: {
            const saved=root.service.saveBuilderCandidate(root.draftJson,selectedFolder.toString());
            root.notice=saved.length?qsTranslate("Studio", "Saved test-only package: ")+saved:
                qsTranslate("Studio", "Package not saved. Choose a separate existing folder, with no existing package of this hash; review again if form changed.");
        }
    }
    DmeDialog {
        id: exportConfirm
        title: qsTranslate("Studio", "Export reviewed quest for local testing?")
        movable: false
        width: Math.min(500,root.width-20)
        height: 235
        contentItem: Column {
            spacing: 10
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text")
                text: qsTranslate("Studio", "Export checks the saved map and current certified world again. This package is TEST ONLY. It does not start a build, install quests or change any save. Native map, combat, reward and device QA are still required.")
            }
            Flow {
                width: parent.width; spacing: 8
                DmeButton {
                    text: qsTranslate("Studio", "Confirm test-only export"); enabled: root.reviewed && !root.service.busy
                    onClicked: {
                        exportConfirm.close();root.notice="";
                        if (!root.service.startBuilderExport(root.configuration,root.draftJson,true))
                            root.notice=qsTranslate("Studio", "Export not started. Review the current form and saved map again.");
                    }
                }
                DmeButton { text: qsTranslate("Studio", "Cancel"); onClicked: exportConfirm.close() }
            }
        }
    }
    DmeDialog {
        id: resetDialog
        title: qsTranslate("Studio", "Clear current draft?")
        movable: false
        width: Math.min(380,root.width-20)
        height: 180
        contentItem: Column {
            spacing: 10
            Text { width: parent.width; wrapMode: Text.WordWrap; color: FluentColors.c("text"); text: qsTranslate("Studio", "The form will be cleared. Copy a reviewed draft first if you want to keep it.") }
            Row {
                spacing: 8
                DmeButton { text: qsTranslate("Studio", "Clear"); onClicked: {root.newDraft();resetDialog.close()} }
                DmeButton { text: qsTranslate("Studio", "Keep draft"); onClicked: resetDialog.close() }
            }
        }
    }
}
