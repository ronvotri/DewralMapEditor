pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Tibia 1.0
import "../style"

DmeDialog {
    id: studio
    parent: Overlay.overlay
    movable: false
    width: Math.min(920,parent.width-20)
    height: Math.min(730,parent.height-20)
    title: "BBTK • Nhân vật và hội thoại"
    property var reader
    property string original
    property var data
    property var npc
    property int slot: -1
    property int line: 0
    property var lines: []
    property var targets: []
    property int faceIndex: 0
    readonly property var moods: ["neutral","happy","sad"]
    readonly property var vars: ["","xu","doi","bong"]
    readonly property var actions: ["end","shop","practice"]
    function begin(ctx) {
        reader=Backend.otbmReader
        original=reader.studioNpcs()
        try {
            data=JSON.parse(original)
            if(data.schema!==1 || !Array.isArray(data.npcs)) throw Error("Tệp NPC không hợp lệ")
            slot=data.npcs.findIndex(n=>n.x===ctx.x && n.y===ctx.y && n.z===ctx.z)
            const template=Backend.creatureStore.creatureAt(Backend.creatureStore.rowForCreature(ctx.creatureName,true))
            if(!template.lookType) throw Error("Thiếu sprite NPC trong thư viện.")
            npc=slot>=0?data.npcs[slot]:{
                id:reader.studioId(),template:ctx.creatureName,look:template.lookType,
                x:ctx.x,y:ctx.y,z:ctx.z,name:"Iris",from:"00:00",to:"00:00",shop:false,quest:false,
                colors:[0,0,0,0],faces:{neutral:"",happy:"",sad:""},
                dialogue:[makeLine("start","Lời chào","Chào bạn!")]
            }
            if(npc.template!==ctx.creatureName)throw Error("Ô này còn hội thoại của NPC khác.")
            nameField.text=npc.name; starts.text=npc.from; ends.text=npc.to
            shop.checked=npc.shop; quest.checked=npc.quest
            for(let i=0;i<4;i++) colors.itemAt(i).value=npc.colors[i]
            status.text=""; edit(0); studio.open()
        } catch(e) { warning.text=String(e); warning.open() }
    }
    function makeLine(id,label,speech) {
        return {id:id,title:label,text:speech,mood:"neutral",when:"",count:1,choices:[{label:"Tạm biệt",to:"end"}]}
    }
    function collect() {
        const a=npc.dialogue[line]
        a.title=caption.text.trim(); a.text=speech.text.trim(); a.mood=moods[mood.currentIndex]
        a.when=vars[condition.currentIndex];a.count=amount.value
        a.choices=[]
        for(let i=0;i<options.count;i++){
            const row=options.itemAt(i)
            a.choices.push({label:row.labelText.trim(),to:targets[row.target]})
        }
    }
    function edit(i) {
        line=i
        const a=npc.dialogue[i]
        lines=npc.dialogue.map((n,j)=>(j+1)+". "+n.title)
        targets=actions.concat(npc.dialogue.map(n=>n.id))
        picker.currentIndex=i; caption.text=a.title; speech.text=a.text
        mood.currentIndex=moods.indexOf(a.mood); condition.currentIndex=vars.indexOf(a.when)
        amount.value=a.count||1
        portrait.source=npc.faces[a.mood]||"";options.model=0; options.model=a.choices.length
        for(let k=0;k<a.choices.length;k++){
            const row=options.itemAt(k)
            row.labelText=a.choices[k].label; row.target=targets.indexOf(a.choices[k].to)
        }
    }
    function check() {
        collect()
        if(!/^[A-Za-z][A-Za-z .'-]{0,43}$/.test(nameField.text.trim()))return "Kiểm tra tên tiếng Anh."
        for(const t of [starts.text,ends.text])if(!/^([01][0-9]|2[0-3]):[0-5][0-9]$/.test(t))return "Giờ phải theo dạng 08:00."
        const seen=new Set(["start"]),out=new Set(),titles=new Set(),thresholds={}
        for(const n of npc.dialogue){
            if(!n.title || titles.has(n.title)||!n.text||n.text.length>800||/[{}]/.test(n.text.replace(/\{(xu|doi|bong)\}/g,"")))return "Kiểm tra tên đoạn, lời thoại và biến: "+n.title
            titles.add(n.title)
            if(n.when){
                if((n.when==="doi"&&n.count>6)||n.count>=(thresholds[n.when]||10000000))return "Ngưỡng sai hoặc bị che: "+n.title
                thresholds[n.when]=n.count;seen.add(n.id)
            }
            const labels=new Set()
            for(const c of n.choices){
                if(!c.label||labels.has(c.label)||!targets.includes(c.to))return "Kiểm tra lựa chọn: "+n.title
                labels.add(c.label)
                if(c.to==="shop"&&!shop.checked)return "Hãy bật Cửa hàng."
                if(actions.includes(c.to))out.add(n.id)
            }
        }
        for(let i=0;i<npc.dialogue.length;i++)for(const n of npc.dialogue)for(const c of n.choices){
            if(seen.has(n.id))seen.add(c.to)
            if(out.has(c.to))out.add(n.id)
        }
        for(const n of npc.dialogue)if(!seen.has(n.id)||!out.has(n.id))return "Không tới được hoặc thiếu lối ra: "+n.title
        return ""
    }
    function save() {
        status.text=check()
        if(status.text)return
        if(reader!==Backend.otbmReader){status.text="Bản đồ đã thay đổi.";return}
        npc.name=nameField.text.trim(); npc.from=starts.text; npc.to=ends.text
        npc.quest=quest.checked;npc.shop=shop.checked
        npc.text=npc.dialogue[0].text;npc.mood=npc.dialogue[0].mood
        for(let i=0;i<4;i++)npc.colors[i]=colors.itemAt(i).value
        const next=data.npcs.slice()
        if(slot<0)next.push(npc);else next[slot]=npc
        status.text=reader.stageStudioNpcs(JSON.stringify({schema:1,npcs:next}),original)
        if(!status.text)studio.close()
    }
    MessageDialog {id:warning;title:"BBTK"}
    FileDialog {
        id:png
        nameFilters:["PNG (*.png)"]
        onAccepted:{
            const url=studio.reader.studioPortrait(selectedFile.toString())
            if(!url){status.text="Chọn PNG tối đa 300 KB.";return}
            const n=studio.npc;n.faces[studio.moods[studio.faceIndex]]=url
            portrait.source=url
        }
    }
    contentItem: Column {
        spacing:8
        Row {
            spacing:8
            Label {text:studio.npc?studio.npc.template+" • "+[studio.npc.x,studio.npc.y,studio.npc.z].join(", "):""}
            TextField {id:nameField;width:160;placeholderText:"Tên tiếng Anh";maximumLength:44}
            TextField {id:starts;width:82;placeholderText:"00:00"}
            TextField {id:ends;width:82;placeholderText:"00:00"}
            CheckBox {id:shop;text:"Cửa hàng"}
            CheckBox {id:quest;text:"Nhiệm vụ"}
        }
        Row {
            spacing:6
            Repeater {
                id:colors;model:["Tóc","Áo","Quần","Giày"]
                delegate: SpinBox {
                    required property string modelData
                    width:152;from:0;to:132
                    textFromValue:function(v){return modelData+" "+v}
                }
            }
        }
        Row {
            spacing:8
            ComboBox {id:picker;width:240;model:studio.lines;onActivated:i=>{studio.collect();studio.edit(i)}}
            DmeButton {text:"+ Đoạn";width:110;enabled:studio.lines.length<40;onClicked:{
                studio.collect();studio.npc.dialogue.push(studio.makeLine("node-"+studio.reader.studioId().slice(7),"Đoạn "+(studio.lines.length+1),""));studio.edit(studio.lines.length)
            }}
            DmeButton {text:"Xóa đoạn";width:112;enabled:studio.line>0;onClicked:{studio.npc.dialogue.splice(studio.line,1);studio.edit(0)}}
            TextField {id:caption;width:216;maximumLength:42}
        }
        Row {
            spacing:6
            ComboBox {id:condition;enabled:studio.line>0;width:208;model:["Không điều kiện","Xu ≥","Đội ≥","Pokéball ≥"]}
            SpinBox {id:amount;width:156;from:1;to:9999999;editable:true;enabled:condition.currentIndex>0}
            ComboBox {id:mood;width:165;model:["Bình thường","Vui","Buồn"];onCurrentIndexChanged:if(studio.npc)portrait.source=studio.npc.faces[studio.moods[currentIndex]]||""}
            DmeButton {text:"Ảnh PNG";width:108;onClicked:{studio.faceIndex=mood.currentIndex;png.open()}}
            DmeButton {text:"Bỏ ảnh";width:92;onClicked:{studio.npc.faces[studio.moods[mood.currentIndex]]="";portrait.source=""}}
        }
        Row {
            spacing:8
            ScrollView {width:610;height:100;TextArea {id:speech;wrapMode:TextEdit.Wrap;placeholderText:"Lời thoại • {xu}, {doi}, {bong}"}}
            Image {id:portrait;width:110;height:100;fillMode:Image.PreserveAspectFit}
        }
        Label {text:"Câu trả lời → Đi tới"}
        Repeater {
            id:options
            delegate:Row {
                id:choiceRow
                required property int index
                property alias labelText:answer.text
                property alias target:dest.currentIndex
                spacing:8
                TextField {id:answer;width:370;maximumLength:70}
                ComboBox {id:dest;width:280;model:["Kết thúc","Cửa hàng mẫu","Đấu tập"].concat(studio.lines)}
                DmeButton {width:60;text:"×";enabled:options.count>1;onClicked:{studio.collect();studio.npc.dialogue[studio.line].choices.splice(choiceRow.index,1);studio.edit(studio.line)}}
            }
        }
        Row {
            spacing:10
            DmeButton {text:"+ Lựa chọn";width:138;enabled:options.count<6;onClicked:{studio.collect();studio.npc.dialogue[studio.line].choices.push({label:"",to:"end"});studio.edit(studio.line)}}
            DmeButton {text:"Xem thử";width:118;onClicked:{status.text=studio.check();if(!status.text){preview.step=studio.line;preview.open()}}}
            DmeButton {text:"Áp dụng • Ctrl+S để lưu map";width:258;onClicked:studio.save()}
            DmeButton {text:"Hủy";width:86;onClicked:studio.close()}
        }
        Label {id:status;width:780;wrapMode:Text.Wrap;color:"#ed9146"}
    }
    DmeDialog {
        id:preview
        property int step:0
        property var current:visible?studio.npc.dialogue[step]:null
        title:"Xem thử • dữ liệu mẫu"
        width:560;height:470
        contentItem:Column {
            spacing:8
            Label {width:510;wrapMode:Text.Wrap;textFormat:Text.PlainText;text:preview.current?preview.current.text.replace(/\{xu\}/g,"100").replace(/\{doi\}/g,"1").replace(/\{bong\}/g,"5"):""}
            Repeater {model:preview.current?preview.current.choices:[]
                delegate:DmeButton {
                    required property var modelData
                    width:490;text:modelData.label
                    onClicked:{const to=modelData.to;if(studio.actions.includes(to))preview.close();else preview.step=studio.npc.dialogue.findIndex(n=>n.id===to)}
                }
            }
        }
    }
}
