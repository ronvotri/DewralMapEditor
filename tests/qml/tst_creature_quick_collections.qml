import QtQuick
import QtTest
import "../../editor/qml/controllers" as Controllers

Item {
    QtObject {
        id: preferences
        property string customPalettesJson: "{}"
        property string recentBrushesJson: "{}"
        property string favoriteBrushesJson: "{}"
        property string recentCreatureBrushesJson: "{}"
        property string favoriteCreatureBrushesJson: "{}"
        property int iconSize: 48
    }
    Controllers.PaletteController { id: controller; settings: preferences; profileKey: "bbtk854" }
    TestCase {
        name: "CreatureQuickCollections"
        function init() {
            preferences.recentBrushesJson='{"bbtk854":[100]}';preferences.favoriteBrushesJson='{"bbtk854":[200]}';
            preferences.recentCreatureBrushesJson="{}";preferences.favoriteCreatureBrushesJson="{}";
            controller.profileKey="bbtk854";controller.load();
        }
        function test_typed_favorites_are_persistent_and_profile_scoped() {
            controller.toggleCreatureFavorite("Abra",false);controller.toggleCreatureFavorite("Abra",true);
            compare(controller.favoriteCreatureKeys.length,2);
            verify(controller.isCreatureFavorite("ABRA",false));
            controller.load();verify(controller.isCreatureFavorite("Abra",true));
            controller.profileKey="other";compare(controller.favoriteCreatureKeys.length,0);
            controller.toggleCreatureFavorite("Mark",true);
            controller.profileKey="bbtk854";verify(!controller.isCreatureFavorite("Mark",true));
            controller.toggleCreatureFavorite("Abra",false);verify(!controller.isCreatureFavorite("Abra",false));
            verify(controller.isCreatureFavorite("Abra",true));
            compare(preferences.favoriteBrushesJson,'{"bbtk854":[200]}');
        }
        function test_recents_are_bounded_unique_and_remember_exact_variants() {
            for(let i=0;i<30;i++) controller.recordCreatureUse("Abra "+i+"-"+(i+1),false);
            compare(controller.recentCreatureKeys.length,20);compare(controller.recentCreatureKeys[0],"m:abra 29-30");
            controller.recordCreatureUse("Abra 20-21",false);
            compare(controller.recentCreatureKeys.length,20);compare(controller.recentCreatureKeys[0],"m:abra 20-21");
            controller.recordCreatureUse("Abra 20-21",true);compare(controller.recentCreatureKeys[0],"n:abra 20-21");
            controller.load();compare(controller.recentCreatureKeys.length,20);
            controller.profileKey="other";compare(controller.recentCreatureKeys.length,0);
            compare(preferences.recentBrushesJson,'{"bbtk854":[100]}');
        }
        function test_corrupt_settings_do_not_break_brush_selection() {
            preferences.favoriteCreatureBrushesJson="invalid";preferences.recentCreatureBrushesJson='{"bbtk854":42}';controller.load();
            compare(controller.favoriteCreatureKeys.length,0);compare(controller.recentCreatureKeys.length,0);
            controller.recordCreatureUse("Abra",false);compare(controller.recentCreatureKeys.length,1);
        }
    }
}
