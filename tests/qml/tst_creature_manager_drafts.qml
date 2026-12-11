import QtQuick
import QtTest
import Tibia 1.0
import "../../editor/qml/dialogs" as Dialogs

Item {
    width: 900; height: 900
    Dialogs.CreatureManagerDialog { id: dialog }
    TestCase {
        name: "CreatureManagerDrafts"
        when: windowShown
        property var previousStore
        property var source
        function init() {
            previousStore = Backend.creatureStore;
            source = [{name:"Abra 40–50",isNpc:false,lookType:25,lookItem:0,lookHead:1,lookBody:2,lookLegs:3,lookFeet:4},
                      {name:"Mark",isNpc:true,lookType:159,lookItem:0,lookHead:0,lookBody:0,lookLegs:0,lookFeet:0}];
            source.monsterCount=1;source.npcCount=1;source.errorString="";
            source.creatureAt=function(row) { return row >= 0 ? this[row] : {}; };
            Backend.creatureStore=source;
            dialog.category="monster";dialog.open();tryCompare(dialog,"opened",true);
        }
        function cleanup() {
            dialog.close();tryCompare(dialog,"opened",false);
            Backend.creatureStore=previousStore;
        }
        function field(name) { return findChild(dialog,name); }
        function test_duplicate_is_reviewable_draft_only() {
            compare(dialog.originalName,"Abra 40–50");
            dialog.duplicateDraft(false);
            compare(dialog.originalName,"");compare(dialog.selectedRow,-1);
            compare(field("creatureDefinitionName").text,"Abra 40–50 copy");
            compare(source[0].name,"Abra 40–50");compare(source.length,2);
            verify(dialog.statusText.includes("gameplay definitions are unchanged"));
        }
        function test_level_range_keeps_species_name_and_source_definition() {
            compare(field("creatureLevelMinimum").value,40);
            compare(field("creatureLevelMaximum").value,50);
            field("creatureLevelMinimum").value=60;field("creatureLevelMaximum").value=65;
            dialog.duplicateDraft(true);
            compare(field("creatureDefinitionName").text,"Abra 60-65");
            compare(dialog.originalName,"");compare(source[0].lookType,25);compare(source.length,2);
        }
        function test_invalid_range_and_npc_do_not_create_drafts() {
            field("creatureLevelMinimum").value=70;field("creatureLevelMaximum").value=60;
            dialog.duplicateDraft(true);verify(dialog.statusError);compare(dialog.originalName,"Abra 40–50");
            dialog.selectCategory("npc");compare(dialog.originalName,"Mark");
            dialog.duplicateDraft(true);verify(dialog.statusError);compare(dialog.originalName,"Mark");
        }
    }
}
