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
        function test_services() {
            Backend.creatureStore={rowForCreature:()=>0,creatureAt:()=>({lookType:177})}
            const ctx={x:1021,y:1023,z:7,creatureName:"Professor Oak"}
            d.begin(ctx)
            const e=d.serviceEditor
            e.open()
            tryCompare(e,"visible",true)
            e.enableQuest=true
            e.enableShop=true
            e.missionName.text="Thử sức"
            e.objective.currentIndex=4
            e.page=4
            e.repeatDaily=true
            e.district="Thung lũng"
            e.page=1
            e.gifts=[{id:2147,count:2}]
            e.page=2
            e.stock=[{id:2274,buy:30,sell:5,lock:true}]
            e.page=3
            e.team=[{name:"pikachu",level:9},{name:"onix",level:20}]
            e.close()
            verify(d.check().length>0)
            d.npc.dialogue[0].choices=[{label:"Đấu",to:"practice"},{label:"Mua",to:"shop"},{label:"Giao",to:"mission"}]
            d.edit(0)
            compare(d.check(),"")
            const expected=JSON.stringify(e.config())
            d.save()
            tryCompare(d,"visible",false)
            d.begin(ctx)
            compare(JSON.stringify(e.config()),expected)
            compare(d.npc.dialogue[0].choices[2].to,"mission")
            d.close()
        }
        function test_twoSteps(){
            Backend.creatureStore={rowForCreature:()=>0,creatureAt:()=>({lookType:177})}
            const a={x:1040,y:1012,z:7,creatureName:"Professor Oak"}
            const b={x:1044,y:1012,z:7,creatureName:"Professor Oak"}
            const e=d.serviceEditor
            d.begin(a)
            e.enableQuest=true
            e.missionName.text="Thư mời"
            d.npc.dialogue[0].choices[0].to="mission"
            d.edit(0)
            const id=d.npc.id
            d.save()
            tryCompare(d,"visible",false)
            d.begin(b)
            e.enableQuest=true
            d.npc.dialogue[0].choices[0].to="mission"
            d.edit(0)
            const cfg=e.config()
            cfg.after=id;cfg.outfit=106;cfg.daily=true;cfg.title="Tìm đường"
            cfg.area={name:"Thung lũng",x1:1040,y1:1012,x2:1042,y2:1013,z:7}
            e.loadConfig(cfg)
            verify(d.check().includes("NPC cần gặp"))
            cfg.area.x1=1041
            e.loadConfig(cfg)
            compare(d.check(),"")
            d.save()
            tryCompare(d,"visible",false)
            d.begin(b)
            compare(e.config().after,id)
            compare(e.config().area.x1,1041)
            compare(e.config().outfit,106)
            compare(e.config().daily,true)
            d.close()
        }
        function test_dialogue() {
            Backend.uiTheme.style="fluent-dark"
            d.npc={faces:{neutral:"",happy:"",sad:""},dialogue:[d.makeLine("start","Xin chào","Chào {doi}")]}
            d.edit(0)
            d.open()
            tryCompare(d,"visible",true)
            compare(d.targets.length,5)
            d.collect()
            compare(d.npc.dialogue[0].choices[0].label,"Tạm biệt")
            d.close()
        }
    }
}
