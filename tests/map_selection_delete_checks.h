#pragma once

#include <QKeyEvent>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QDir>
#include <QFileInfo>

static bool testSelectionDelete(OtbReader &otb, DatReader &dat, SprReader &spr)
{
    OtbmReader map;
    if (!map.newMap(1024, 1024, 860, 2, 22)) return false;
    for (int x = 100; x <= 102; ++x) {
        if (!map.placeItem(x, 100, 7, 1000, 0, false, true)
            || !map.placeItem(x, 100, 7, 1001, 1, false, false)
            || !map.placeItem(x, 100, 7, 1002, 2, false, false)) return false;
    }
    if (!map.setCreatureAt(100, 100, 7, QStringLiteral("Rat"), 30, false)
        || !map.setSpawnAt(100, 100, 7, 4)
        || !map.placeItem(100, 100, 8, 1003, 0, false, true)) return false;

    class SelectionView : public MapView {
    public:
        using MapView::keyPressEvent;
        using MapView::mousePressEvent;
        using MapView::mouseReleaseEvent;
    } view;
    view.setOtb(&otb);
    view.setDat(&dat);
    view.setSpr(&spr);
    view.setOtbm(&map);
    view.setSize({320, 320});
    view.setTileSize(32);
    view.centerOnPosition(100, 100, 7);
    view.setSelectionMode(true);

    const auto pointer = [&](QEvent::Type type, int x, Qt::KeyboardModifiers modifiers) {
        const QPointF point((x + 0.5 - view.renderOriginX()) * view.tileSize(),
                            (100.5 - view.renderOriginY()) * view.tileSize());
        QMouseEvent event(type, point, point, Qt::LeftButton,
            type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, modifiers);
        if (type == QEvent::MouseButtonPress) view.mousePressEvent(&event);
        else view.mouseReleaseEvent(&event);
    };
    const auto pressDelete = [&] {
        QKeyEvent event(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        view.keyPressEvent(&event);
    };
    const auto outsideIntact = [&] {
        const auto *neighbor = map.tileAt(102, 100, 7);
        const auto *lowerFloor = map.tileAt(100, 100, 8);
        return neighbor && neighbor->items.size() == 3
            && lowerFloor && lowerFloor->items.size() == 1;
    };
    const auto areaEmpty = [&] {
        for (int x = 100; x <= 101; ++x) {
            const auto *tile = map.tileAt(x, 100, 7);
            if (tile && (!tile->items.empty() || !tile->creature_name.isEmpty()
                         || tile->spawn_radius != 0)) return false;
        }
        return true;
    };
    const auto areaRestored = [&] {
        for (int x = 100; x <= 101; ++x) {
            const auto *tile = map.tileAt(x, 100, 7);
            if (!tile || tile->items.size() != 3 || !tile->items[0].is_ground
                || tile->items[0].server_id != 1000 || tile->items[1].server_id != 1001
                || tile->items[2].server_id != 1002) return false;
        }
        const auto *tile = map.tileAt(100, 100, 7);
        return tile->creature_name == QStringLiteral("Rat")
            && tile->creature_spawntime == 30 && !tile->creature_is_npc
            && tile->spawn_radius == 4;
    };

    // Releasing at the far corner must finish the rectangle even if Shift is released first.
    pointer(QEvent::MouseButtonPress, 100, Qt::ShiftModifier);
    pointer(QEvent::MouseButtonRelease, 101, Qt::NoModifier);
    if (!require(view.selectionCount() == 2, "Shift-drag did not select both tiles")) return false;
    // Cut uses the same selection mode, proving this is a whole-stack selection.
    view.cutSelection();
    if (!require(areaEmpty(), "Shift-drag did not select complete tile stacks")) return false;
    view.undo();
    if (!require(areaRestored(), "Undo did not restore the whole-stack selection fixture")) return false;

    pressDelete();
    if (!require(areaEmpty() && outsideIntact(),
                 "Delete must clear selected stacks, ground, creatures and spawns only")) return false;
    view.undo();
    if (!require(areaRestored() && outsideIntact(),
                 "One undo must restore the entire deleted area")) return false;
    view.redo();
    if (!require(areaEmpty() && outsideIntact(),
                 "One redo must delete the entire selected area again")) return false;
    view.undo();

    // A normal click still selects only the top item rather than the entire tile.
    view.clearSelection();
    pointer(QEvent::MouseButtonPress, 101, Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease, 101, Qt::NoModifier);
    pressDelete();
    const auto *single = map.tileAt(101, 100, 7);
    if (!require(single && single->items.size() == 2 && single->items[0].is_ground
                 && single->items[1].server_id == 1001 && outsideIntact(),
                 "Single-item deletion must preserve the ground and lower items")) return false;
    view.undo();

    view.clearSelection();
    pointer(QEvent::MouseButtonPress, 100, Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease, 100, Qt::NoModifier);
    pressDelete();
    const auto *creatureTile = map.tileAt(100, 100, 7);
    if (!require(creatureTile && creatureTile->creature_name.isEmpty()
                 && creatureTile->spawn_radius == 4 && creatureTile->items.size() == 3,
                 "Single selection must delete a creature before the spawn and items")) return false;
    pressDelete();
    creatureTile = map.tileAt(100, 100, 7);
    if (!require(creatureTile && creatureTile->spawn_radius == 0
                   && creatureTile->items.size() == 3,
                   "Single selection must delete a spawn before the items")) return false;
    view.undo(); view.undo();
    for (int mode : {3, 5}) {
        view.setSelectionTargetMode(mode);
        pointer(QEvent::MouseButtonPress, 100, Qt::NoModifier);
        pointer(QEvent::MouseButtonRelease, 100, Qt::NoModifier);
        view.copySelection();
        view.moveSelection(1, 0, 0);
        const auto *source = map.tileAt(100, 100, 7);
        const auto *destination = map.tileAt(101, 100, 7);
        if (!require(source && destination && source->items.size() == 3
                     && destination->items.size() == 3,
                     "Typed selection moved terrain")) return false;
        if (!require(mode == 3 ? source->creature_name.isEmpty() && source->spawn_radius == 4
                               : source->spawn_radius == 0 && !source->creature_name.isEmpty(),
                     "Typed movement moved an unrelated entity")) return false;
        view.undo();
        view.clearSelection();
        pointer(QEvent::MouseButtonPress, 100, Qt::NoModifier);
        pointer(QEvent::MouseButtonRelease, 100, Qt::NoModifier);
        pressDelete();
        source = map.tileAt(100, 100, 7);
        if (!require(source && source->items.size() == 3,
                     "Typed deletion removed terrain")) return false;
        view.undo();
    }
    const auto owner = [](int x,int y,int z) { return ((quint64(z)<<48)|(quint64(y)<<24)|quint64(x))+1; };
    if (!map.setSpawnAt(102,100,7,3)
        || !map.setCreatureAt(101,100,7,QStringLiteral("Other"),90,false)
        || !map.setCreatureSpawnOwnerAt(100,100,7,owner(100,100,7))
        || !map.setCreatureSpawnOwnerAt(101,100,7,owner(102,100,7))) return false;
    const auto multiRows=view.findEntityLocations(QStringLiteral("pokemon"),QString{}).value("results").toList();
    if (!require(multiRows.size()==2 && view.selectEntityLocations(multiRows,QStringLiteral("pokemon"))
        && view.selectionCount()==2,"Search result selection did not include both exact actors")) return false;
    auto staleRows=multiRows;
    auto staleRow=staleRows.first().toMap(); staleRow.insert("name",QStringLiteral("stale replacement")); staleRows[0]=staleRow;
    if (!require(!view.selectEntityLocations(staleRows,QStringLiteral("pokemon")) && view.selectionCount()==2,
        "Stale search rows partially replaced the current selection")) return false;
    if (!require(view.setContextAt(100,100,7,0)
        && view.setContextSpawnCreatureSpawntime(123)
        && map.tileAt(100,100,7)->creature_spawntime == 123
        && map.tileAt(101,100,7)->creature_spawntime == 90
        && map.creatureSpawnOwnerAt(101,100,7) == owner(102,100,7),
        "Spawn respawn edit changed another overlapping owner's actor")) return false;
    view.undo();
    if (!require(map.tileAt(100,100,7)->creature_spawntime == 30
        && map.tileAt(101,100,7)->creature_spawntime == 90
        && map.tileAt(100,100,7)->items.size() == 3,
        "Spawn respawn undo did not restore the exact owned group")) return false;
    view.setSelectionTargetMode(6);
    pointer(QEvent::MouseButtonPress,100,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,100,Qt::NoModifier);
    if (!require(view.selectionCount()==1,"Spawn group selection included overlapping owner's creature")) return false;
    const auto selectOwnedGroup=[&] {
        pointer(QEvent::MouseButtonPress,100,Qt::NoModifier);
        pointer(QEvent::MouseButtonRelease,100,Qt::NoModifier);
    };
    const QVariantMap batchOptions{{"operation",QStringLiteral("respawn")},{"seconds",180}};
    auto batch=view.previewSelectedActorBatch(batchOptions);
    if (!require(batch.value("success").toBool() && batch.value("changes").toList().size()==1
        && map.tileAt(100,100,7)->creature_spawntime==30,
        "Batch preview mutated data or included foreign overlapping members")) return false;
    auto forged=batch; forged.insert("changes",QVariantList{});
    if (!require(!view.applySelectedActorBatch(forged) && view.applySelectedActorBatch(batch)
        && map.tileAt(100,100,7)->creature_spawntime==180
        && map.tileAt(101,100,7)->creature_spawntime==90
        && !view.applySelectedActorBatch(batch),"Batch confirmation was forged, replayable or crossed ownership")) return false;
    view.undo();
    if (!require(map.tileAt(100,100,7)->creature_spawntime==30
        && map.creatureSpawnOwnerAt(100,100,7)==owner(100,100,7)
        && map.tileAt(100,100,7)->items.size()==3,"Bulk edit was not a terrain-safe single Undo action")) return false;
    selectOwnedGroup();
    batch=view.previewSelectedActorBatch(batchOptions);
    map.setCreatureAt(101,100,7,QStringLiteral("Other"),91,false);
    if (!require(!view.applySelectedActorBatch(batch) && map.tileAt(100,100,7)->creature_spawntime==30,
        "Stale batch applied after a map edit")) return false;
    view.undo();
    selectOwnedGroup();
    batch=view.previewSelectedActorBatch({{"operation",QStringLiteral("radius")},{"radius",2}});
    if (!require(batch.value("success").toBool() && view.applySelectedActorBatch(batch)
        && map.tileAt(100,100,7)->spawn_radius==2 && map.tileAt(102,100,7)->spawn_radius==3,
        "Spawn radius batch crossed ownership")) return false;
    view.undo();
    selectOwnedGroup();
    view.moveSelection(0,1,0);
    if (!require(map.tileAt(100,101,7) && map.tileAt(100,101,7)->spawn_radius==4
        && map.tileAt(100,101,7)->creature_name==QStringLiteral("Rat")
        && map.tileAt(100,100,7)->items.size()==3
        && map.tileAt(101,100,7)->creature_name==QStringLiteral("Other")
        && map.creatureSpawnOwnerAt(101,100,7)==owner(102,100,7),
        "Group movement changed ground or stole an overlapping owner's creature")) return false;
    if (!require(map.creatureSpawnOwnerAt(100,101,7)==owner(100,101,7),"Group movement lost ownership")) return false;
    view.undo();
    if (!require(map.tileAt(100,100,7)->spawn_radius==4
        && map.tileAt(100,100,7)->creature_name==QStringLiteral("Rat")
        && map.creatureSpawnOwnerAt(100,100,7)==owner(100,100,7),"Group undo lost spawn membership")) return false;
    if (!map.placeItem(103,100,7,1000,0,false,true) || !map.setSpawnAt(103,100,7,2)
        || !map.placeItem(104,100,7,1000,0,false,true)) return false;
    view.setSelectionTargetMode(3);
    pointer(QEvent::MouseButtonPress,100,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,100,Qt::NoModifier);
    view.copySelection(); view.startPasting();
    pointer(QEvent::MouseButtonPress,103,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,103,Qt::NoModifier);
    if (!require(map.tileAt(103,100,7)->creature_name.isEmpty() && map.tileAt(103,100,7)->spawn_radius==2,
        "Standalone paste joined or changed an unrelated spawn center")) return false;
    view.startPasting();
    pointer(QEvent::MouseButtonPress,104,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,104,Qt::NoModifier);
    if (!require(map.tileAt(104,100,7)->creature_name==QStringLiteral("Rat")
        && map.tileAt(104,100,7)->spawn_radius==1
        && map.creatureSpawnOwnerAt(104,100,7)==owner(104,100,7)
        && map.tileAt(104,100,7)->items.size()==1,
        "Standalone actor paste did not create a live owned parent without terrain mutation")) return false;
    view.undo(); view.cancelPasting();
    if (!require(map.tileAt(104,100,7)->creature_name.isEmpty() && map.tileAt(104,100,7)->spawn_radius==0
        && map.tileAt(104,100,7)->items.size()==1,"Paste undo did not restore actor, spawn and ground atomically")) return false;
    if (!map.placeItem(105,100,7,1000,0,false,true)
        || !map.placeItem(106,100,7,1000,0,false,true) || !map.setSpawnAt(106,100,7,2)) return false;
    view.clearSelection();
    pointer(QEvent::MouseButtonPress,100,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,100,Qt::NoModifier);
    view.moveSelection(6,0,0);
    if (!require(map.tileAt(100,100,7)->creature_name==QStringLiteral("Rat")
        && map.tileAt(106,100,7)->creature_name.isEmpty() && map.tileAt(106,100,7)->spawn_radius==2,
        "Out-of-parent move overwrote an unrelated destination center")) return false;
    view.moveSelection(5,0,0);
    if (!require(map.tileAt(105,100,7)->creature_name==QStringLiteral("Rat")
        && map.tileAt(105,100,7)->spawn_radius==1
        && map.creatureSpawnOwnerAt(105,100,7)==owner(105,100,7)
        && map.tileAt(105,100,7)->items.size()==1 && map.tileAt(100,100,7)->spawn_radius==4,
        "Out-of-parent move did not create an independent center while preserving terrain/original parent")) return false;
    QTemporaryDir movedDirectory;
    OtbmReader movedReloaded;
    const QString movedPath=movedDirectory.filePath(QStringLiteral("moved.otbm"));
    if (!require(movedDirectory.isValid() && map.saveFile(movedPath) && movedReloaded.loadFile(movedPath)
        && movedReloaded.creatureSpawnOwnerAt(105,100,7)==owner(105,100,7),
        "Save/reload reattached moved actor to an overlapping parent")) return false;
    view.undo();
    if (!require(map.tileAt(100,100,7)->creature_name==QStringLiteral("Rat")
        && map.creatureSpawnOwnerAt(100,100,7)==owner(100,100,7)
        && map.tileAt(105,100,7)->creature_name.isEmpty() && map.tileAt(105,100,7)->spawn_radius==0
        && map.tileAt(105,100,7)->items.size()==1,
        "One undo did not restore actor movement and independent parent atomically")) return false;
    const auto ratResults = view.findEntityLocations(QStringLiteral("pokemon"),QStringLiteral("rAt"));
    const auto ratRows = ratResults.value(QStringLiteral("results")).toList();
    if (!require(ratResults.value(QStringLiteral("total")).toInt()==1 && ratRows.size()==1
        && ratRows.first().toMap().value(QStringLiteral("ownerX")).toInt()==100
        && ratRows.first().toMap().value(QStringLiteral("respawn")).toInt()==30,
        "Entity search did not preserve exact actor, parent and respawn")) return false;
    const auto spawnResults = view.findEntityLocations(QStringLiteral("spawn"),QStringLiteral("Other"));
    const auto spawnRows = spawnResults.value(QStringLiteral("results")).toList();
    if (!require(spawnRows.size()==1
        && spawnRows.first().toMap().value(QStringLiteral("x")).toInt()==102
        && spawnRows.first().toMap().value(QStringLiteral("memberCount")).toInt()==1,
        "Spawn search counted an overlapping area's member")) return false;
    if (!map.setCreatureAt(100,100,8,QStringLiteral("Nurse"),60,true)) return false;
    const auto npcRows = view.findEntityLocations(QStringLiteral("npc"),QStringLiteral("nurse")).value(QStringLiteral("results")).toList();
    if (!require(npcRows.size()==1 && npcRows.first().toMap().value(QStringLiteral("z")).toInt()==8
        && view.focusEntityAt(100,100,8,QStringLiteral("npc")) && view.floor()==8
        && view.selectionCount()==1 && view.selectionTargetMode()==4
        && !view.focusEntityAt(100,100,8,QStringLiteral("pokemon"))
        && map.tileAt(100,100,8)->items.size()==1,
        "Entity results failed all-floor lookup or selected terrain")) return false;
    return true;
}

// Test ordinary whole-stack Copy/Paste on a disposable same-profile map.
static bool testCustomFloorCopy(OtbReader &otb, DatReader &dat, SprReader &spr)
{
    OtbmReader map;
    if (!map.newMap(1024,1024,860,2,22)) return false;
    for (int z=5; z<=8; ++z) {
        if (!map.placeItem(100,100,z,1000,0,false,true)
            || !map.placeItem(100,100,z,1001+(z-5)%3,1,false,false)) return false;
    }
    if (!map.placeItem(101,100,7,1000,0,false,true)) return false;
    class RangeView : public MapView {
    public:
        using MapView::mousePressEvent;
        using MapView::mouseReleaseEvent;
    } view;
    view.setOtb(&otb);view.setDat(&dat);view.setSpr(&spr);view.setOtbm(&map);
    view.setSize({320,320});view.setTileSize(32);view.centerOnPosition(100,100,7);
    view.setSelectionMode(true);
    const auto pointer=[&](QEvent::Type type,int x,Qt::KeyboardModifiers mods) {
        const QPointF point((x+.5-view.renderOriginX())*view.tileSize(),
                            (100.5-view.renderOriginY())*view.tileSize());
        QMouseEvent event(type,point,point,Qt::LeftButton,
            type==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,mods);
        if(type==QEvent::MouseButtonPress)view.mousePressEvent(&event);
        else view.mouseReleaseEvent(&event);
    };
    if (!require(view.setCustomSelectionFloors(5,7), "Valid custom range rejected")) return false;
    pointer(QEvent::MouseButtonPress,100,Qt::ShiftModifier);
    pointer(QEvent::MouseButtonRelease,101,Qt::NoModifier);
    if (!require(view.selectionCount()==4, "Custom range included an unselected floor")) return false;
    view.copySelection();
    view.centerOnPosition(110,100,3);view.startPasting();
    pointer(QEvent::MouseButtonPress,110,Qt::NoModifier);
    pointer(QEvent::MouseButtonRelease,110,Qt::NoModifier);
    const auto empty=[&](int x,int z) {
        const auto *tile=map.tileAt(x,100,z);
        return !tile || tile->items.empty();
    };
    for (int z=3;z<=5;++z) {
        const auto *tile=map.tileAt(110,100,z);
        if (!require(tile && tile->items.size()==2 && tile->items[0].server_id==1000
                     && tile->items[1].server_id==1001+z-3,
                     "Paste did not preserve the custom top-Z anchor and item stack")) return false;
    }
    if (!require(!empty(111,5) && empty(111,3) && empty(110,6) && !empty(100,8),
                 "Paste copied outside the selected floor range")) return false;
    view.undo();
    if (!require(empty(110,3)&&empty(110,4)&&empty(110,5)&&empty(111,5),
                 "Custom range paste did not undo as one edit")) return false;
    view.redo();
    return require(!empty(110,3)&&!empty(110,4)&&!empty(110,5)&&!empty(111,5)
                   &&empty(110,6)&&!empty(100,8), "Custom range redo lost geometry");
}

// Click the visible head of a 2x2 actor above/left of its storage tile.
static bool testTypedActorSpriteHit(OtbReader &otb, DatReader &dat, SprReader &spr)
{
    auto *outfit = const_cast<ClientItem *>(dat.outfitByLookType(1));
    if (!outfit) return false;
    struct RestoreOutfit {
        ClientItem *target;
        ClientItem original;
        ~RestoreOutfit() { *target = original; }
    } restore{outfit,*outfit};
    outfit->width = 2; outfit->height = 2;
    outfit->layers = outfit->pattern_x = outfit->pattern_y = outfit->pattern_z = outfit->frames = 1;
    outfit->sprite_groups.clear();
    outfit->sprite_ids = {1,1,1,1};
    QDir().mkpath(dmeDataDir());
    QTemporaryDir profile(QDir(dmeDataDir()).filePath("typed-actor-hit-XXXXXX"));
    CreatureStore creatures;
    if (!profile.isValid()) return false;
    creatures.loadForDir(QFileInfo(profile.path()).fileName());
    if (!creatures.saveCreature({},"Large",false,1,0,0,0,0,0)
        || !creatures.saveCreature({},"Large NPC",true,1,0,0,0,0,0)) return false;
    OtbmReader map, canary;
    if (!map.newMap(1024,1024,860,2,22)
        || !map.placeItem(99,99,7,1000,0,false,true)
        || !map.placeItem(100,100,7,1000,0,false,true)
        || !map.setCreatureAt(100,100,7,"Large",60,false)) return false;
    class ActorHitView : public MapView {
    public:
        using MapView::mousePressEvent;
        using MapView::mouseReleaseEvent;
        using MapView::keyPressEvent;
    } view;
    view.setOtb(&otb); view.setDat(&dat); view.setSpr(&spr); view.setCreatureStore(&creatures); view.setOtbm(&map);
    view.setSize({320,320}); view.setTileSize(32); view.centerOnPosition(100,100,7);
    if (!require(waitUntil([&] {
        view.renderRequestChunk(7,(quint64(3)<<32)|3);
        return !view.atlasBuilding() && !view.renderAtlasUpload(0,0).image.isNull();
    }),"Large actor atlas did not load")) return false;
    const auto clickHead = [&] {
        const QPointF point((99.01-view.renderOriginX())*32,(99.01-view.renderOriginY())*32);
        QMouseEvent press(QEvent::MouseButtonPress,point,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,point,point,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        view.mousePressEvent(&press); view.mouseReleaseEvent(&release);
    };
    view.setSelectionTargetMode(3); clickHead();
    if (!require(view.selectionCount()==1,"Pokemon mode missed a visible head outside the storage tile")) return false;
    view.deleteSelectedTop();
    if (!require(map.tileAt(100,100,7)->creature_name.isEmpty()
        && map.tileAt(100,100,7)->items.size()==1 && map.tileAt(99,99,7)->items.size()==1,
        "Sprite hit selected or removed terrain")) return false;
    view.undo();
    if (!map.setCreatureAt(100,100,7,"Large NPC",60,true)) return false;
    view.clearSelection(); clickHead();
    if (!require(view.selectionCount()==0,"Pokemon mode selected an NPC sprite")) return false;
    view.setSelectionTargetMode(4); clickHead();
    if (!require(view.selectionCount()==1,"NPC mode missed the displaced actor sprite")) return false;
    view.deleteSelectedTop();
    if (!require(map.tileAt(100,100,7)->creature_name.isEmpty()
        && map.tileAt(99,99,7)->items.size()==1,"NPC sprite hit damaged terrain")) return false;
    const auto owner = [](int x,int y,int z) { return ((quint64(z)<<48)|(quint64(y)<<24)|quint64(x))+1; };
    if (!map.setSpawnAt(99,100,7,3) || !map.setSpawnAt(100,101,7,2)
        || !map.setCreatureAt(100,100,7,"Large",60,false)
        || !map.setCreatureSpawnOwnerAt(100,100,7,owner(99,100,7))) return false;
    view.setSelectionTargetMode(6); clickHead();
    if (!require(view.selectionCount()==2,"Clicking an owned actor did not select its exact parent group")) return false;
    view.moveSelection(0,1,0);
    if (!require(map.tileAt(99,101,7) && map.tileAt(99,101,7)->spawn_radius==3
        && map.tileAt(100,101,7)->creature_name==QStringLiteral("Large")
        && map.tileAt(100,101,7)->spawn_radius==2
        && map.creatureSpawnOwnerAt(100,101,7)==owner(99,101,7)
        && map.tileAt(99,99,7)->items.size()==1 && map.tileAt(100,100,7)->items.size()==1,
        "Actor-picked group movement stole an overlapping spawn or terrain")) return false;
    view.undo();
    if (!require(map.creatureSpawnOwnerAt(100,100,7)==owner(99,100,7),"Actor-picked group undo lost its parent")) return false;
    if (!canary.newMap(1024,1024,1511,3,57,1)
        || !canary.placeItem(100,100,7,1000,0,false,true)
        || !canary.placeItem(104,100,7,1000,0,false,true)
        || !canary.setCreatureAt(100,100,7,"Large NPC",60,true)
        || !canary.setNpcSpawnAt(100,100,7,3)
        || !canary.setNpcSpawnAt(103,100,7,2)
        || !canary.setSpawnAt(104,100,7,2)) return false;
    view.setOtbm(&canary); view.centerOnPosition(100,100,7); view.setSelectionTargetMode(4);
    // This case checks clipboard/sidecar semantics after a document switch.
    // Pixel-head picking is covered above; select the exact live NPC here so
    // an asynchronous atlas rebuild cannot turn this into an empty clipboard.
    if (!require(canary.property("canaryFormat").toBool() && view.setContextAt(100,100,7,0)
        && view.selectContextEntity(4) && view.selectionCount()==1,
        "Canary NPC fixture did not select its source actor")) return false;
    view.copySelection(); view.startPasting();
    const auto paste = [&](int x) {
        const QPointF point((x+.5-view.renderOriginX())*32,(100.5-view.renderOriginY())*32);
        QMouseEvent press(QEvent::MouseButtonPress,point,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        view.mousePressEvent(&press);
    };
    paste(103);
    if (!require(canary.npcSpawnRadiusAt(103,100,7)==2
        && (!canary.tileAt(103,100,7) || canary.tileAt(103,100,7)->creature_name.isEmpty()),
        "Canary actor paste overwrote an unrelated NPC area")) return false;
    view.startPasting(); paste(104); view.cancelPasting();
    if (!require(canary.tileAt(104,100,7)->creature_name==QStringLiteral("Large NPC")
        && canary.tileAt(104,100,7)->spawn_radius==2 && canary.npcSpawnRadiusAt(104,100,7)==1,
        "Canary NPC paste changed monster spawn instead of creating an NPC area")) return false;
    view.undo();
    return require(canary.tileAt(104,100,7)->creature_name.isEmpty()
        && canary.tileAt(104,100,7)->spawn_radius==2 && canary.npcSpawnRadiusAt(104,100,7)==0
        && canary.tileAt(104,100,7)->items.size()==1,"Canary NPC paste undo damaged separate spawn metadata or ground");
}
