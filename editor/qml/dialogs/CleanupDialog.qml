import QtQuick
import Tibia 1.0
import "../style"

DmeDialog {
    id: dialog

    required property var mapCtrl
    property string resultText: ""
    property bool resultError: false

    title: qsTranslate("Studio", "Cleanup Map")
    width: 410

    onOpened: {
        resultText = "";
        resultError = false;
    }

    contentItem: Column {
        spacing: 10

        Text {
            width: parent.width
            text: qsTranslate("Studio", "Choose the data that should be removed or repaired.")
            color: "#c0c0c0"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        DmeCheckBox {
            id: invalidItems
            text: qsTranslate("Studio", "Remove items missing from the loaded OTB")
            checked: true
            onClicked: checked = !checked
        }

        DmeCheckBox {
            id: emptyTiles
            text: qsTranslate("Studio", "Remove empty tiles")
            checked: true
            onClicked: checked = !checked
        }

        DmeCheckBox {
            id: invalidHouses
            text: qsTranslate("Studio", "Clear tiles assigned to missing houses")
            checked: true
            onClicked: checked = !checked
        }

        DmeCheckBox {
            id: duplicateUniqueIds
            text: qsTranslate("Studio", "Clear duplicate unique IDs (keep the first)")
            checked: true
            onClicked: checked = !checked
        }

        DmeCheckBox {
            id: unusedHouses
            text: qsTranslate("Studio", "Remove house definitions without tiles")
            checked: false
            onClicked: checked = !checked
        }

        Text {
            width: parent.width
            visible: dialog.resultText.length > 0
            text: dialog.resultText
            color: dialog.resultError ? "#f85149" : "#7ee787"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }

        Row {
            spacing: 6
            anchors.horizontalCenter: parent.horizontalCenter

            DmeButton {
                text: qsTranslate("Studio", "Run Cleanup")
                width: 110
                variant: "danger"
                enabled: invalidItems.checked || emptyTiles.checked
                         || invalidHouses.checked || duplicateUniqueIds.checked
                         || unusedHouses.checked
                onClicked: {
                    const result = dialog.mapCtrl.cleanupMap(
                                     invalidItems.checked,
                                     emptyTiles.checked,
                                     invalidHouses.checked,
                                     duplicateUniqueIds.checked,
                                     unusedHouses.checked);
                    dialog.resultError = result.success !== true;
                    dialog.resultText = dialog.resultError
                            ? (result.error || "Cleanup failed")
                            : "Removed " + result.removedItems + " invalid item(s), "
                              + result.removedTiles + " empty tile(s), and cleared "
                              + result.clearedHouseTiles + " invalid house tile(s). "
                              + "Cleared " + result.clearedUniqueIds
                              + " duplicate unique ID(s) and removed "
                              + result.removedHouses + " unused house(s).";
                }
            }

            DmeButton {
                text: qsTranslate("Studio", "Close")
                width: 90
                onClicked: dialog.close()
            }
        }
    }
}
