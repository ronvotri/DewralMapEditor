pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQml.Models
import Tibia 1.0
import "../style"

DmeMenuBar {
    id: menuBar
    required property var appController
    required property var mapView
    required property var mapRenderer
    required property var settings
    required property var titleBarItem
    required property var startupWindow
    required property var saveDialog
    required property var newMapDialog
    required property var importMapDialog
    required property var exportMinimapDialog
    required property var cleanupDialog
    required property var selectionItemDialog
    required property var findItemDialog
    required property var searchResultsDialog
    required property var goToDialog
    required property var townsDialog
    required property var waypointsDialog
    property var customFloorRangeDialog: null
    required property var creatureManagerDialog
    property var mapSyncDialog: null
    property var regionScanDialog: null
    readonly property alias bbtkRegionScanAction: bbtkRegionScanActionItem
    readonly property alias bbtkMapSyncAction: hotkeyAction_bbtkMapSync
    property var weatherDialog
    property var animationPreviewDialog
    property var numberedZonesDialog
    required property var mapPropertiesDialog
    required property var statsDialog
    required property var brushEditorDialog
    required property var aiMapAssistantDialog
    required property var luaGeneratorDialog
    property var generationLibraryDialog
    required property var tileMapGenDialog
    required property var customMapGeneratorDialog
    required property var terrainGeneratorDialog
    required property var dungeonGeneratorDialog
    required property var groundClusterGeneratorDialog
    required property var themeDialog
    required property var borderizeConfirm
    required property var randomizeConfirm
    required property var aboutDialog
    signal activityRequested()
    property int menuLeftInset: 4
    property int menuVerticalOffset: -4

    function commandShortcut(id) {
        const binding = Backend.hotkeys.activeBindings[id] || "";
        if (id === "borderize_selection" && !menuBar.mapView.selectionCount) return "";
        if (id === "show_palette" && menuBar.mapView.selectionCount > 0
            && binding === Backend.hotkeys.bindings.borderize_selection) return "";
        return binding;
    }

    anchors.verticalCenter: menuBar.titleBarItem.verticalCenter
    anchors.verticalCenterOffset: menuBar.menuVerticalOffset
    anchors.left: menuBar.titleBarItem.left
    anchors.leftMargin: menuBar.menuLeftInset

    DmeMenu {
        title: qsTranslate("Studio", "File")
        focus: false
        Action {
            id: hotkeyAction_new
            text: qsTranslate("Studio", "New...")
            shortcut: menuBar.commandShortcut("new")
            onTriggered: menuBar.newMapDialog.open()
        }
        Action {
            id: hotkeyAction_open
            text: qsTranslate("Studio", "Open...")
            shortcut: menuBar.commandShortcut("open")
            onTriggered: menuBar.startupWindow.openMapDialog()
        }
        DmeMenu {
            id: recentMapsMenu
            title: qsTranslate("Studio", "Open recent")
            enabled: menuBar.appController.recentMaps.length > 0
                     && !Backend.otbmReader.loading

            Instantiator {
                model: menuBar.appController.recentMaps
                delegate: DmeMenuItem {
                    required property string modelData
                    text: Backend.fileTools.fileName(modelData)
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: modelData
                    onTriggered: {
                        if (!Backend.fileTools.exists(modelData)) {
                            menuBar.appController.showToast("Map not found: " + modelData);
                            return;
                        }
                        menuBar.startupWindow.beginLoadMap(modelData);
                    }
                }
                onObjectAdded: (index, object) => recentMapsMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => recentMapsMenu.removeItem(object)
            }
        }
        Action {
            id: hotkeyAction_import_map
            shortcut: menuBar.commandShortcut("import_map")
            text: qsTranslate("Studio", "Import Map...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.importMapDialog.open()
        }
        Action {
            id: hotkeyAction_export_minimap
            shortcut: menuBar.commandShortcut("export_minimap")
            text: qsTranslate("Studio", "Export Minimap...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.exportMinimapDialog.open()
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_save
            text: qsTranslate("Studio", "Save")
            shortcut: menuBar.commandShortcut("save")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.appController.saveMap()
        }

        Action {
            id: hotkeyAction_save_as
            text: qsTranslate("Studio", "Save As...")
            shortcut: menuBar.commandShortcut("save_as")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.saveDialog.open()
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_preferences
            shortcut: menuBar.commandShortcut("preferences")
            text: qsTranslate("Studio", "Preferences...")
            onTriggered: menuBar.themeDialog.open()
        }
        MenuSeparator {}

        Action {
            id: hotkeyAction_close_map
            text: qsTranslate("Studio", "Close map")
            shortcut: menuBar.commandShortcut("close_map")
            onTriggered: menuBar.appController.closeTab(Backend.docMgr.currentIndex)
        }
        Action {
            id: hotkeyAction_exit
            shortcut: menuBar.commandShortcut("exit")
            text: qsTranslate("Studio", "Exit")
            onTriggered: menuBar.appController.requestAppClose()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Edit")
        focus: false
        Action {
            id: hotkeyAction_undo
            text: qsTranslate("Studio", "Undo")
            shortcut: menuBar.commandShortcut("undo")
            enabled: menuBar.mapView.weatherEditing ? menuBar.mapView.weatherDocument.canUndoGeometry : Backend.otbmReader.undoCount > 0
            onTriggered: { if(menuBar.mapView.weatherEditing)menuBar.mapView.weatherDocument.undoGeometry();else menuBar.mapView.undo(); }
        }
        Action {
            id: hotkeyAction_redo

            text: qsTranslate("Studio", "Redo")
            shortcut: menuBar.commandShortcut("redo")
            enabled: menuBar.mapView.weatherEditing ? menuBar.mapView.weatherDocument.canRedoGeometry : Backend.otbmReader.redoCount > 0
            onTriggered: { if(menuBar.mapView.weatherEditing)menuBar.mapView.weatherDocument.redoGeometry();else menuBar.mapView.redo(); }
        }
        MenuSeparator {}

        Action {
            id: hotkeyAction_find_item
            shortcut: menuBar.commandShortcut("find_item")
            text: qsTranslate("Studio", "Find Item...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.findItemDialog.open()
        }
        Action {
            id: hotkeyAction_replace_items
            text: qsTranslate("Studio", "Replace Items...")
            shortcut: menuBar.commandShortcut("replace_items")
            enabled: Backend.otbmReader.loaded
            onTriggered: {
                menuBar.selectionItemDialog.mode = "replace";
                menuBar.selectionItemDialog.scope = "map";
                menuBar.selectionItemDialog.open();
            }
        }
        MenuSeparator {}

        DmeMenu {
            title: qsTranslate("Studio", "Border Options")
            Action {
            id: hotkeyAction_border_automagic
                text: qsTranslate("Studio", "Border Automagic")
                shortcut: menuBar.commandShortcut("border_automagic")
                checkable: true
                checked: menuBar.mapView.automagic
                onTriggered: menuBar.mapView.automagic = !menuBar.mapView.automagic
            }
            MenuSeparator {}
            Action {
            id: hotkeyAction_borderize_selection
                text: qsTranslate("Studio", "Borderize Selection")
                shortcut: menuBar.commandShortcut("borderize_selection")
                enabled: menuBar.mapView.selectionCount > 0
                onTriggered: menuBar.mapView.borderizeSelection()
            }
            Action {
            id: hotkeyAction_borderize_map
                text: qsTranslate("Studio", "Borderize Map")
                enabled: Backend.otbmReader.loaded
                onTriggered: menuBar.borderizeConfirm.open()
            }
            Action {
            id: hotkeyAction_randomize_selection
                text: qsTranslate("Studio", "Randomize Selection")
                enabled: menuBar.mapView.selectionCount > 0
                onTriggered: menuBar.mapView.randomizeSelection()
            }
            Action {
            id: hotkeyAction_randomize_map
                text: qsTranslate("Studio", "Randomize Map")
                enabled: Backend.otbmReader.loaded
                onTriggered: menuBar.randomizeConfirm.open()
            }
        }

        DmeMenu {
            title: qsTranslate("Studio", "Other Options")
            Action {
            id: hotkeyAction_remove_items_by_id
                text: qsTranslate("Studio", "Remove Items by ID...")
                enabled: Backend.otbmReader.loaded
                onTriggered: {
                    menuBar.selectionItemDialog.mode = "remove";
                    menuBar.selectionItemDialog.scope = "map";
                    menuBar.selectionItemDialog.open();
                }
            }
        }
        MenuSeparator {}

        Action {
            id: hotkeyAction_go_to_previous_position
            text: qsTranslate("Studio", "Go to Previous Position")
            shortcut: menuBar.commandShortcut("go_to_previous_position")
            enabled: menuBar.mapView.hasPreviousPosition()
            onTriggered: menuBar.mapView.goToPreviousPosition()
        }
        Action {
            id: hotkeyAction_go_to_position
            text: qsTranslate("Studio", "Go to Position...")
            shortcut: menuBar.commandShortcut("go_to_position")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.goToDialog.open()
        }
        MenuSeparator {}

        Action {
            id: hotkeyAction_cut
            text: qsTranslate("Studio", "Cut")
            shortcut: menuBar.commandShortcut("cut")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.mapView.cutSelection()
        }
        Action {
            id: hotkeyAction_copy
            text: qsTranslate("Studio", "Copy")
            shortcut: menuBar.commandShortcut("copy")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.mapView.copySelection()
        }
        Action {
            id: hotkeyAction_paste
            text: qsTranslate("Studio", "Paste")
            shortcut: menuBar.commandShortcut("paste")
            enabled: menuBar.mapView.hasClipboard
            onTriggered: menuBar.mapView.startPasting()
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_ai_map_assistant
            shortcut: menuBar.commandShortcut("ai_map_assistant")
            text: qsTranslate("Studio", "AI Map Assistant...")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.aiMapAssistantDialog.open()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Search")
        focus: false

        DmeMenuItem { action: hotkeyAction_find_item }
        Action {
            id: hotkeyAction_jump_to_item
            shortcut: menuBar.commandShortcut("jump_to_item")
            text: qsTranslate("Studio", "Jump to Item...")
            enabled: Backend.otbReader.loaded
            onTriggered: menuBar.findItemDialog.open("Jump to Item")
        }
        MenuSeparator {}
        DmeMenuItem {
            text: qsTranslate("Studio", "Find Pokémon...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("pokemon", false)
        }
        DmeMenuItem {
            text: qsTranslate("Studio", "Find NPC...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("npc", false)
        }
        DmeMenuItem {
            text: qsTranslate("Studio", "Find Spawn...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("spawn", false)
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_find_unique_ids
            shortcut: menuBar.commandShortcut("find_unique_ids")
            text: qsTranslate("Studio", "Find Unique IDs")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("unique", false)
        }
        Action {
            id: hotkeyAction_find_action_ids
            shortcut: menuBar.commandShortcut("find_action_ids")
            text: qsTranslate("Studio", "Find Action IDs")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("action", false)
        }
        Action {
            id: hotkeyAction_find_containers
            shortcut: menuBar.commandShortcut("find_containers")
            text: qsTranslate("Studio", "Find Containers")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("container", false)
        }
        Action {
            id: hotkeyAction_find_writable_items
            shortcut: menuBar.commandShortcut("find_writable_items")
            text: qsTranslate("Studio", "Find Writable Items")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("writable", false)
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_find_everything
            shortcut: menuBar.commandShortcut("find_everything")
            text: qsTranslate("Studio", "Find Everything")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.searchResultsDialog.openSearch("everything", false)
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Map")
        focus: false
        Action {
            id: hotkeyAction_edit_towns
            text: qsTranslate("Studio", "Edit Towns")
            shortcut: menuBar.commandShortcut("edit_towns")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.townsDialog.open()
        }
        Action {
            id: hotkeyAction_edit_waypoints
            shortcut: menuBar.commandShortcut("edit_waypoints")
            text: qsTranslate("Studio", "Edit Waypoints")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.waypointsDialog.open()
        }

        DmeMenu {
            id: mapProfileMenu
            title: qsTranslate("Studio", "Client profile")
            DmeMenuItem {text:qsTranslate("Studio", "Manage clients…");onTriggered:menuBar.appController.startupWindow.openClientProfiles()}
            MenuSeparator {}
            Instantiator {
                model: menuBar.appController.configuredProfileKeys()
                delegate: DmeMenuItem {
                    required property string modelData
                    text: menuBar.appController.profileLabel(modelData)
                    checkable: true
                    checked: menuBar.appController.loadedClientKey === modelData
                    onTriggered: menuBar.appController.switchMapProfile(modelData)
                }
                onObjectAdded: (index, object) => mapProfileMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => mapProfileMenu.removeItem(object)
            }
        }
        Action {
            text: qsTranslate("Studio", "Edit Items")
            enabled: false
        }
        Action {
            id: hotkeyAction_edit_monsters
            shortcut: menuBar.commandShortcut("edit_monsters")
            text: qsTranslate("Studio", "Edit Monsters")
            enabled: Backend.otbReader.loaded
            onTriggered: menuBar.creatureManagerDialog.open()
        }
        MenuSeparator {}
        DmeMenuItem { action: hotkeyAction_go_to_position }
        MenuSeparator {}
        Action {
            id: hotkeyAction_cleanup
            shortcut: menuBar.commandShortcut("cleanup")
            text: qsTranslate("Studio", "Cleanup...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.cleanupDialog.open()
        }
        Action {
            id: hotkeyAction_map_properties
            text: qsTranslate("Studio", "Map properties...")
            shortcut: menuBar.commandShortcut("map_properties")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.mapPropertiesDialog.open()
        }
        Action {
            id: hotkeyAction_map_analyzer
            text: qsTranslate("Studio", "Map Analyzer...")
            shortcut: menuBar.commandShortcut("map_analyzer")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.statsDialog.open()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Select")
        focus: false
        Action {
            id: hotkeyAction_replace_items_on_selection
            shortcut: menuBar.commandShortcut("replace_items_on_selection")
            text: qsTranslate("Studio", "Replace Items on Selection...")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: {
                menuBar.selectionItemDialog.mode = "replace";
                menuBar.selectionItemDialog.scope = "selection";
                menuBar.selectionItemDialog.open();
            }
        }
        Action {
            id: hotkeyAction_find_item_on_selection
            shortcut: menuBar.commandShortcut("find_item_on_selection")
            text: qsTranslate("Studio", "Find Item on Selection...")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: {
                menuBar.selectionItemDialog.mode = "find";
                menuBar.selectionItemDialog.scope = "selection";
                menuBar.selectionItemDialog.open();
            }
        }
        Action {
            id: hotkeyAction_remove_item_on_selection
            shortcut: menuBar.commandShortcut("remove_item_on_selection")
            text: qsTranslate("Studio", "Remove Item on Selection...")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: {
                menuBar.selectionItemDialog.mode = "remove";
                menuBar.selectionItemDialog.scope = "selection";
                menuBar.selectionItemDialog.open();
            }
        }
        Action {
            id: hotkeyAction_find_everything_on_selection
            shortcut: menuBar.commandShortcut("find_everything_on_selection")
            text: qsTranslate("Studio", "Find Everything on Selection")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.searchResultsDialog.openSearch("everything", true)
        }
        MenuSeparator {}

        DmeMenu {
            title: qsTranslate("Studio", "Selection Mode")
            Action {
            id: hotkeyAction_compensate_selection
                text: qsTranslate("Studio", "Compensate Selection")
                checkable: true
                checked: menuBar.mapView.selectionFloors !== 3 && menuBar.mapView.compensatedSelect
                enabled: menuBar.mapView.selectionFloors !== 3
                onTriggered: menuBar.mapView.compensatedSelect = !menuBar.mapView.compensatedSelect
            }
            MenuSeparator {}
            Action {
            id: hotkeyAction_current_floor
                text: qsTranslate("Studio", "Current Floor")
                checkable: true
                checked: menuBar.mapView.selectionFloors === 0
                onTriggered: menuBar.mapView.selectionFloors = 0
            }
            Action {
            id: hotkeyAction_lower_floors
                text: qsTranslate("Studio", "Lower Floors")
                checkable: true
                checked: menuBar.mapView.selectionFloors === 1
                onTriggered: menuBar.mapView.selectionFloors = 1
            }
            Action {
            id: hotkeyAction_visible_floors
                text: qsTranslate("Studio", "Visible Floors")
                checkable: true
                checked: menuBar.mapView.selectionFloors === 2
                onTriggered: menuBar.mapView.selectionFloors = 2
            }
            Action {
                text: menuBar.mapView.selectionFloors === 3
                    ? qsTranslate("Studio", "Custom Floor Range (Z ") + menuBar.mapView.customSelectionTop
                      + "–" + menuBar.mapView.customSelectionBottom + ")..."
                    : qsTranslate("Studio", "Custom Floor Range...")
                enabled: Backend.otbmReader.loaded && !!menuBar.customFloorRangeDialog
                onTriggered: menuBar.customFloorRangeDialog.open()
            }
        }
        MenuSeparator {}
        DmeMenu {
            title: qsTranslate("Studio", "Selection Method")
            ActionGroup { id: selectionMethodGroup; exclusive: true }
            Action {
                text: qsTranslate("Studio", "Standard Selection")
                checkable: true
                checked: !menuBar.mapView.pixelPerfectSelection
                ActionGroup.group: selectionMethodGroup
                onTriggered: menuBar.mapView.pixelPerfectSelection = false
            }
            Action {
                text: qsTranslate("Studio", "Pixel Perfect Selection")
                checkable: true
                checked: menuBar.mapView.pixelPerfectSelection
                ActionGroup.group: selectionMethodGroup
                onTriggered: menuBar.mapView.pixelPerfectSelection = true
            }
        }
        DmeMenuItem { action: hotkeyAction_borderize_selection }
        DmeMenuItem { action: hotkeyAction_randomize_selection }
        MenuSeparator {}
        Action {
            id: hotkeyAction_clear_selection
            shortcut: menuBar.commandShortcut("clear_selection")
            text: qsTranslate("Studio", "Clear Selection")
            enabled: menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.mapView.clearSelection()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Tools")
        Action {
            text: qsTranslate("Studio", "Effects & Missiles...")
            enabled: Backend.datReader.loaded && Backend.sprReader.loaded && !!menuBar.animationPreviewDialog
            onTriggered: menuBar.animationPreviewDialog.open()
        }
        Action {
            text: qsTranslate("Studio", "Numbered zones...")
            enabled: Backend.otbmReader.loaded && !!menuBar.numberedZonesDialog
            onTriggered: menuBar.numberedZonesDialog.open()
        }
        Action {
            text: qsTranslate("Studio", "Pędzel proceduralny…")
            enabled: Backend.otbReader.loaded && Backend.otbmReader.loaded && !!menuBar.generationLibraryDialog
            onTriggered: menuBar.generationLibraryDialog.open()
        }
        DmeMenuItem {
            text: qsTranslate("Studio", "Tile Map Generator...")
            visible: Backend.tileMapGen.available
            enabled: Backend.otbReader.loaded && Backend.otbmReader.loaded
            onTriggered: menuBar.tileMapGenDialog.open()
        }
        Action {
            text: qsTranslate("Studio", "Custom Map Generator...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.customMapGeneratorDialog.open()
        }
        Action {
            text: qsTranslate("Studio", "Lua Scripts & otMapGen...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.luaGeneratorDialog.open()
        }
        focus: false

        Action {
            id: hotkeyAction_dungeon_generator
            shortcut: menuBar.commandShortcut("dungeon_generator")
            text: qsTranslate("Studio", "Dungeon Generator...")
            enabled: Backend.otbmReader.loaded && menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.dungeonGeneratorDialog.open()
        }
        Action {
            id: hotkeyAction_terrain_generator
            shortcut: menuBar.commandShortcut("terrain_generator")
            text: qsTranslate("Studio", "Terrain Generator...")
            enabled: Backend.otbmReader.loaded && menuBar.mapView.selectionCount > 0
            onTriggered: menuBar.terrainGeneratorDialog.open()
        }
        Action {
            id: hotkeyAction_ground_prefab_generator
            shortcut: menuBar.commandShortcut("ground_prefab_generator")
            text: qsTranslate("Studio", "Ground Prefab Generator...")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.groundClusterGeneratorDialog.open()
        }
        MenuSeparator {}


        Action {
            id: hotkeyAction_tileset_brush_manager
            shortcut: menuBar.commandShortcut("tileset_brush_manager")
            text: qsTranslate("Studio", "Tileset & Brush Manager...")
            enabled: Backend.otbReader.loaded
            onTriggered: menuBar.brushEditorDialog.open()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "View")
        Action {
            text: qsTranslate("Studio", "Weather preview")
            checkable: true
            checked: !!menuBar.settings.weatherEnabled
            onTriggered: menuBar.settings.weatherEnabled = !menuBar.settings.weatherEnabled
        }
        Action {
            text: qsTranslate("Studio", "Weather settings...")
            enabled: !!menuBar.weatherDialog
            onTriggered: menuBar.weatherDialog.open()
        }
        Action {
            text: qsTranslate("Studio", "Weather regions...")
            enabled: Backend.otbmReader.loaded && !!menuBar.weatherDialog
            onTriggered: menuBar.weatherDialog.openRegions()
        }
        Action { text: qsTranslate("Studio", "DME Activity…"); onTriggered: menuBar.activityRequested() }
        Action {
            id: hotkeyAction_show_palette
            shortcut: menuBar.commandShortcut("show_palette")
            text: qsTranslate("Studio", "Show palette")
            checkable: true
            checked: !menuBar.settings.paletteCollapsed
            onTriggered: menuBar.settings.paletteCollapsed = !checked
        }
        Action {
            id: hotkeyAction_show_fps
            shortcut: menuBar.commandShortcut("show_fps")
            text: qsTranslate("Studio", "Show FPS")
            checkable: true
            checked: menuBar.settings.showFps
            onTriggered: menuBar.settings.showFps = checked
        }
        focus: false
        Action {
            id: hotkeyAction_show_work_timer
            shortcut: menuBar.commandShortcut("show_work_timer")
            text: qsTranslate("Studio", "Show Work Timer")
            checkable: true
            checked: menuBar.settings.showWorkTimer
            onTriggered: menuBar.settings.showWorkTimer = checked
        }
        Action {
            id: hotkeyAction_zoom_in
            text: qsTranslate("Studio", "Zoom In")
            shortcut: menuBar.commandShortcut("zoom_in")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.mapView.zoomSteps(1)
        }
        Action {
            id: hotkeyAction_zoom_out
            text: qsTranslate("Studio", "Zoom Out")
            shortcut: menuBar.commandShortcut("zoom_out")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.mapView.zoomSteps(-1)
        }
        Action {
            id: hotkeyAction_zoom_normal
            text: qsTranslate("Studio", "Zoom Normal")
            shortcut: menuBar.commandShortcut("zoom_normal")
            enabled: Backend.otbmReader.loaded
            onTriggered: menuBar.mapView.tileSize = 32
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_show_animation
            text: qsTranslate("Studio", "Show animation")
            shortcut: menuBar.commandShortcut("show_animation")
            checkable: true
            checked: menuBar.mapView.showAnimations
            onTriggered: menuBar.mapView.showAnimations =
                         !menuBar.mapView.showAnimations
        }
        Action {
            id: hotkeyAction_show_light
            text: qsTranslate("Studio", "Show light")
            shortcut: menuBar.commandShortcut("show_light")
            checkable: true
            checked: menuBar.mapView.torchOn
            onTriggered: menuBar.mapView.torchOn = !menuBar.mapView.torchOn
        }
        Action {
            id: hotkeyAction_show_light_sources
            text: qsTranslate("Studio", "Show light sources")
            shortcut: menuBar.commandShortcut("show_light_sources")
            checkable: true
            checked: menuBar.settings.showLightSources
            onTriggered: menuBar.settings.showLightSources =
                         !menuBar.settings.showLightSources
        }
        Action {
            id: hotkeyAction_show_minimap
            text: qsTranslate("Studio", "Show minimap")
            shortcut: menuBar.commandShortcut("show_minimap")
            checkable: true
            checked: menuBar.mapView.minimapOn
            onTriggered: menuBar.mapView.minimapOn = !menuBar.mapView.minimapOn
        }
        Action {
            id: hotkeyAction_in_game_preview_window
            text: qsTranslate("Studio", "In-game preview window")
            shortcut: menuBar.commandShortcut("in_game_preview_window")
            checkable: true
            checked: menuBar.settings.showIngamePreviewWindow
            onTriggered: menuBar.settings.showIngamePreviewWindow =
                         !menuBar.settings.showIngamePreviewWindow
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_show_shade
            text: qsTranslate("Studio", "Show shade")
            shortcut: menuBar.commandShortcut("show_shade")
            checkable: true
            checked: menuBar.mapView.showShade
            onTriggered: menuBar.mapView.showShade = !menuBar.mapView.showShade
        }
        Action {
            id: hotkeyAction_show_lower_floors
            text: qsTranslate("Studio", "Show lower floors")
            shortcut: menuBar.commandShortcut("show_lower_floors")
            checkable: true
            checked: menuBar.mapView.showLowerFloors
            onTriggered: menuBar.mapView.showLowerFloors = !menuBar.mapView.showLowerFloors
        }
        Action {
            id: hotkeyAction_placement_effect
            shortcut: menuBar.commandShortcut("placement_effect")
            text: qsTranslate("Studio", "Placement effect")
            checkable: true
            checked: menuBar.mapView.placeEffect
            onTriggered: menuBar.mapView.placeEffect = !menuBar.mapView.placeEffect
        }
        MenuSeparator {}

        Action {
            id: hotkeyAction_show_grid
            text: qsTranslate("Studio", "Show grid")
            shortcut: menuBar.commandShortcut("show_grid")
            checkable: true
            checked: menuBar.mapView.showGrid
            onTriggered: menuBar.mapView.showGrid = !menuBar.mapView.showGrid
        }
        Action {
            id: hotkeyAction_show_client_box
            text: qsTranslate("Studio", "Show client box")
            shortcut: menuBar.commandShortcut("show_client_box")
            checkable: true
            checked: menuBar.settings.showClientBox
            onTriggered: menuBar.settings.showClientBox =
                         !menuBar.settings.showClientBox
        }
        Action {
            id: hotkeyAction_show_tooltips
            text: qsTranslate("Studio", "Show tooltips")
            shortcut: menuBar.commandShortcut("show_tooltips")
            checkable: true
            checked: menuBar.settings.showTooltips
            onTriggered: menuBar.settings.showTooltips =
                         !menuBar.settings.showTooltips
        }
        Action {
            id: hotkeyAction_show_waypoints
            text: qsTranslate("Studio", "Show waypoints")
            shortcut: menuBar.commandShortcut("show_waypoints")
            checkable: true
            checked: menuBar.settings.showWaypoints
            onTriggered: menuBar.settings.showWaypoints =
                         !menuBar.settings.showWaypoints
        }
        Action {
            id: hotkeyAction_show_wall_outlines
            shortcut: menuBar.commandShortcut("show_wall_outlines")
            text: qsTranslate("Studio", "Show wall outlines")
            checkable: true
            checked: menuBar.mapView.showWallOutlines
            onTriggered: menuBar.mapView.showWallOutlines = !menuBar.mapView.showWallOutlines
        }
        Action {
            id: hotkeyAction_show_pathing
            text: qsTranslate("Studio", "Show pathing")
            shortcut: menuBar.commandShortcut("show_pathing")
            checkable: true
            checked: menuBar.mapView.showPathing
            onTriggered: menuBar.mapView.showPathing = !menuBar.mapView.showPathing
        }

        Action {
            id: hotkeyAction_show_creatures
            shortcut: menuBar.commandShortcut("show_creatures")
            text: qsTranslate("Studio", "Show creatures")
            checkable: true
            checked: menuBar.mapView.showCreatures
            onTriggered: menuBar.mapView.showCreatures = !menuBar.mapView.showCreatures
        }
        Action {
            id: hotkeyAction_show_spawns
            shortcut: menuBar.commandShortcut("show_spawns")
            text: qsTranslate("Studio", "Show spawns")
            checkable: true
            checked: menuBar.mapView.showSpawns
            onTriggered: menuBar.mapView.showSpawns = !menuBar.mapView.showSpawns
        }
        Action {
            id: hotkeyAction_show_houses
            text: qsTranslate("Studio", "Show houses")
            shortcut: menuBar.commandShortcut("show_houses")
            checkable: true
            checked: menuBar.mapView.showHouses
            onTriggered: menuBar.mapView.showHouses = !menuBar.mapView.showHouses
        }
        Action {
            text: qsTranslate("Studio", "Show numbered zones")
            checkable: true
            checked: menuBar.mapView.showNumberedZones
            onTriggered: menuBar.mapView.showNumberedZones = !menuBar.mapView.showNumberedZones
        }
        Action {
            id: hotkeyAction_show_special_zones
            shortcut: menuBar.commandShortcut("show_special_zones")
            text: qsTranslate("Studio", "Show special zones")
            checkable: true
            checked: menuBar.mapView.showZones
            onTriggered: menuBar.mapView.showZones = !menuBar.mapView.showZones
        }
        Action {
            id: hotkeyAction_always_show_zones
            shortcut: menuBar.commandShortcut("always_show_zones")
            text: qsTranslate("Studio", "Always show zones")
            checkable: true
            checked: menuBar.mapView.showZonesAlways
            onTriggered: menuBar.mapView.showZonesAlways = !menuBar.mapView.showZonesAlways
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "BBTK")
        focus: false
        Action {
            property bool failed: false
            text: failed ? "Không khởi động được bộ nhập PokeDash"
                : Backend.otbmReader.dirty ? "Nhập PokeDash • cần lưu bản sao trước"
                : "PokeDash → BBTK • sao chép khung chọn nhiều tầng…"
            enabled: !!menuBar.mapView && menuBar.mapView.dashImportAvailable()
                && menuBar.mapView.selectionCount > 0 && !Backend.otbmReader.dirty
            onTriggered: failed = !menuBar.mapView.importDashRectangle(Backend.otbmReader.filePath)
        }
        Action {
            id: bbtkRegionScanActionItem
            text: qsTranslate("Studio", "Source OT Manager / Region Scan...")
            enabled: menuBar.regionScanDialog !== null
            onTriggered: menuBar.regionScanDialog.open()
        }
        MenuSeparator {}
        Action {
            id: hotkeyAction_bbtkMapSync
            text: qsTranslate("Studio", "Sync Map...")
            shortcut: "Ctrl+Shift+M"
            enabled: menuBar.mapSyncDialog !== null
            onTriggered: menuBar.mapSyncDialog.open()
        }
    }

    DmeMenu {
        title: qsTranslate("Studio", "Help")
        focus: false

        Action {
            id: hotkeyAction_about
            shortcut: menuBar.commandShortcut("about")
            text: qsTranslate("Studio", "About")
            onTriggered: menuBar.aboutDialog.open()
        }
    }

}
