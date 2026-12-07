#pragma once

static bool testCreatureBrushOwnership(OtbReader &otb, DatReader &dat, SprReader &spr, CreatureStore &creatures)
{
    OtbmReader map;
    if (!map.newMap(1024,1024,860,2,22)) return false;
    for (int x=99;x<=106;++x)
        if (!map.placeItem(x,100,7,1000,0,false,true)) return false;
    if (!map.setSpawnAt(100,100,7,3) || !map.setSpawnAt(102,100,7,3)) return false;
    class BrushView : public MapView {
    public:
        using MapView::mousePressEvent;
        using MapView::mouseReleaseEvent;
    } view;
    view.setOtb(&otb); view.setDat(&dat); view.setSpr(&spr); view.setCreatureStore(&creatures); view.setOtbm(&map);
    view.setSize({320,320}); view.setTileSize(32); view.centerOnPosition(102,100,7);
    view.selectCreatureBrush(QStringLiteral("Rat"),false); view.setSelectionMode(false);
    const auto click=[&](int x) {
        const QPointF point((x+0.5-view.renderOriginX())*view.tileSize(),(100.5-view.renderOriginY())*view.tileSize());
        QMouseEvent press(QEvent::MouseButtonPress,point,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        view.mousePressEvent(&press);
        QMouseEvent release(QEvent::MouseButtonRelease,point,point,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        view.mouseReleaseEvent(&release);
    };
    const auto owner=[](int x) { return ((quint64(7)<<48)|(quint64(100)<<24)|quint64(x))+1; };
    click(101);
    if (!require(map.tileAt(101,100,7)->creature_name.isEmpty(),"Ambiguous brush silently chose an overlapping parent")) return false;
    if (!view.setContextAt(100,100,7,0) || !view.useContextSpawnParent()) return false;
    click(101);
    if (!require(map.tileAt(101,100,7)->creature_name==QStringLiteral("Rat")
        && map.creatureSpawnOwnerAt(101,100,7)==owner(100)
        && map.tileAt(101,100,7)->items.size()==1,"Explicit brush parent was not retained")) return false;
    view.undo();
    if (!require(map.tileAt(101,100,7)->creature_name.isEmpty()
        && map.tileAt(100,100,7)->spawn_radius==3,"Brush undo changed the parent")) return false;
    click(105);
    if (!require(map.tileAt(105,100,7)->creature_name.isEmpty(),"Out-of-radius explicit parent silently changed ownership")) return false;
    view.clearPreferredSpawnParent(); click(105);
    if (!require(map.creatureSpawnOwnerAt(105,100,7)==owner(102),"Unique brush parent was not recorded")) return false;
    view.undo(); click(106);
    if (!require(map.creatureSpawnOwnerAt(106,100,7)==owner(106)
        && map.tileAt(106,100,7)->spawn_radius==1,"Isolated brush did not create an owned parent")) return false;
    view.undo();
    if (!require(map.tileAt(106,100,7)->creature_name.isEmpty() && map.tileAt(106,100,7)->spawn_radius==0
        && map.tileAt(106,100,7)->items.size()==1,"Brush actor/parent undo was not atomic")) return false;
    return true;
}
