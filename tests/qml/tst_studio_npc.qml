import QtQuick
import QtTest
import Tibia 1.0
import "../../editor/qml/dialogs" as Dialogs
Item {
    width: 1024; height: 800
    Dialogs.StudioNpcDialog { id: d }
    TestCase {
        name: "StudioNpc"
        when: windowShown
        function test_openSaveReload() {
            Backend.creatureStore={rowForCreature:()=>0,creatureAt:()=>({lookType:177})}
            const ctx={x:1020,y:1023,z:7,creatureName:"Professor Oak"}
            d.begin(ctx)
            tryCompare(d,"visible",true)
            d.collect()
            const id=d.npc.id
            d.npc.dialogue.push(d.makeLine("node-12345678-1234-1234-1234-123456789abc","Nhánh","Cảm ơn!"))
            d.npc.dialogue[0].choices[0].to=d.npc.dialogue[1].id
            d.edit(0)
            compare(d.check(),"")
            d.save()
            tryCompare(d,"visible",false)
            d.begin(ctx)
            tryCompare(d,"visible",true)
            compare(d.npc.id,id)
            compare(d.npc.dialogue[1].text,"Cảm ơn!")
            d.npc.dialogue[1].choices[0].to="start"
            d.edit(1)
            verify(d.check().length>0)
            d.close()
        }
        function test_dialogue() {
            Backend.uiTheme.style="fluent-dark"
            d.npc={faces:{neutral:"",happy:"",sad:""},dialogue:[d.makeLine("start","Xin chào","Chào {doi}")]}
            d.edit(0)
            d.open()
            tryCompare(d,"visible",true)
            compare(d.targets.length,4)
            d.collect()
            compare(d.npc.dialogue[0].choices[0].label,"Tạm biệt")
            d.close()
        }
    }
}
