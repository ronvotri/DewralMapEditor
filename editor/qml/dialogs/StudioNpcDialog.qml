pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Tibia 1.0
import "../style"
import "../themes/fluent/Colors.js" as FluentColors

DmeDialog {
    id: studio
    parent: Overlay.overlay
    movable: false
    width: Math.min(920,parent.width-20)
    height: Math.min(805,parent.height-20)
    title: "BBTK • Nhân vật và hội thoại"
    readonly property color ink: tibiaTheme ? "#efefef" : FluentColors.c("text")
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
    readonly property var actions: ["end","shop","practice","mission"]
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
            services.loadConfig(npc.services); nameField.text=npc.name; starts.text=npc.from; ends.text=npc.to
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
                if(c.to==="mission"&&!quest.checked)return "Hãy bật Nhiệm vụ."
                if(actions.includes(c.to))out.add(n.id)
            }
        }
        for(let i=0;i<npc.dialogue.length;i++)for(const n of npc.dialogue)for(const c of n.choices){
            if(seen.has(n.id))seen.add(c.to)
            if(out.has(c.to))out.add(n.id)
        }
        for(const n of npc.dialogue)if(!seen.has(n.id)||!out.has(n.id))return "Không tới được hoặc thiếu lối ra: "+n.title
        const linked=k=>npc.dialogue.some(d=>d.choices.some(c=>c.to===k))
        return services.validate(linked)
    }
    function save() {
        status.text=check()
        if(status.text)return
        if(reader!==Backend.otbmReader){status.text="Bản đồ đã thay đổi.";return}
        npc.name=nameField.text.trim(); npc.from=starts.text; npc.to=ends.text
        npc.services=services.config();npc.quest=quest.checked;npc.shop=shop.checked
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
            Label {color:studio.ink;text:studio.npc?studio.npc.template+" • "+[studio.npc.x,studio.npc.y,studio.npc.z].join(", "):""}
            TextField {id:nameField;width:160;placeholderText:"Tên tiếng Anh";maximumLength:44}
            TextField {id:starts;width:82;placeholderText:"00:00"}
            TextField {id:ends;width:82;placeholderText:"00:00"}
            CheckBox {palette.windowText:studio.ink;id:shop;text:"Cửa hàng"}
            CheckBox {palette.windowText:studio.ink;id:quest;text:"Nhiệm vụ"}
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
            ScrollView {width:610;height:100;TextArea {id:speech;color:studio.ink;placeholderTextColor:studio.ink;background:Rectangle {color:"transparent";border.color:"#888888";radius:3} wrapMode:TextEdit.Wrap;placeholderText:"Lời thoại • {xu}, {doi}, {bong}"}}
            Image {id:portrait;width:110;height:100;fillMode:Image.PreserveAspectFit}
        }
        Row {
            spacing:16
            Label {color:studio.ink;text:"Câu trả lời → Đi tới";anchors.verticalCenter:parent.verticalCenter}
            DmeButton {text:"Nhiệm vụ • Thưởng • Cửa hàng • Đội hình";width:425;onClicked:services.open()}
        }
        Repeater {
            id:options
            delegate:Row {
                id:choiceRow
                required property int index
                property alias labelText:answer.text
                property alias target:dest.currentIndex
                spacing:8
                TextField {id:answer;width:370;maximumLength:70}
                ComboBox {id:dest;width:280;model:["Kết thúc","Cửa hàng","Đối chiến","Nhiệm vụ / trả thưởng"].concat(studio.lines)}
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
    property alias serviceEditor: services
    DmeDialog {
        id:services
        parent:Overlay.overlay
        width:Math.min(860,parent.width-20);height:Math.min(620,parent.height-20)
        title:"Thiết lập NPC • Thay đổi chỉ lưu khi áp dụng ở cửa sổ chính"
        readonly property var items: [[2147, "Pokéball"], [2361, "Boost Stone"], [2283, "Fire Stone"], [2270, "Full Restore"], [2642, "Great Ball"], [2273, "Great Potion"], [2271, "Hyper Potion"], [2276, "Leaf Stone"], [12646, "Master Ball"], [2275, "Medicine"], [12645, "Mega Ball"], [2280, "Moon Stone"], [65001, "Mồi câu"], [2274, "Potion"], [6569, "Rare Candy"], [2269, "Revive"], [2644, "Safari Ball"], [2645, "Super Ball"], [2279, "Thunder Stone"], [13156, "Trade Item"], [2146, "Ultra Ball"], [2272, "Ultra Potion"], [2277, "Water Stone"]]
        readonly property var species: [["bulbasaur", "Bulbasaur"], ["ivysaur", "Ivysaur"], ["venusaur", "Venusaur"], ["charmander", "Charmander"], ["charmeleon", "Charmeleon"], ["charizard", "Charizard"], ["squirtle", "Squirtle"], ["wartortle", "Wartortle"], ["blastoise", "Blastoise"], ["caterpie", "Caterpie"], ["metapod", "Metapod"], ["butterfree", "Butterfree"], ["weedle", "Weedle"], ["kakuna", "Kakuna"], ["beedrill", "Beedrill"], ["pidgey", "Pidgey"], ["pidgeotto", "Pidgeotto"], ["pidgeot", "Pidgeot"], ["rattata", "Rattata"], ["raticate", "Raticate"], ["spearow", "Spearow"], ["fearow", "Fearow"], ["ekans", "Ekans"], ["arbok", "Arbok"], ["pikachu", "Pikachu"], ["raichu", "Raichu"], ["sandshrew", "Sandshrew"], ["sandslash", "Sandslash"], ["nidoranfe", "Nidoranfe"], ["nidorina", "Nidorina"], ["nidoqueen", "Nidoqueen"], ["nidoranma", "Nidoranma"], ["nidorino", "Nidorino"], ["nidoking", "Nidoking"], ["clefairy", "Clefairy"], ["clefable", "Clefable"], ["vulpix", "Vulpix"], ["ninetales", "Ninetales"], ["jigglypuff", "Jigglypuff"], ["wigglytuff", "Wigglytuff"], ["zubat", "Zubat"], ["golbat", "Golbat"], ["oddish", "Oddish"], ["gloom", "Gloom"], ["vileplume", "Vileplume"], ["paras", "Paras"], ["parasect", "Parasect"], ["venonat", "Venonat"], ["venomoth", "Venomoth"], ["diglett", "Diglett"], ["dugtrio", "Dugtrio"], ["meowth", "Meowth"], ["persian", "Persian"], ["psyduck", "Psyduck"], ["golduck", "Golduck"], ["mankey", "Mankey"], ["primeape", "Primeape"], ["growlithe", "Growlithe"], ["arcanine", "Arcanine"], ["poliwag", "Poliwag"], ["poliwhirl", "Poliwhirl"], ["poliwrath", "Poliwrath"], ["abra", "Abra"], ["kadabra", "Kadabra"], ["alakazam", "Alakazam"], ["machop", "Machop"], ["machoke", "Machoke"], ["machamp", "Machamp"], ["bellsprout", "Bellsprout"], ["weepinbell", "Weepinbell"], ["victreebel", "Victreebel"], ["tentacool", "Tentacool"], ["tentacruel", "Tentacruel"], ["geodude", "Geodude"], ["graveler", "Graveler"], ["golem", "Golem"], ["ponyta", "Ponyta"], ["rapidash", "Rapidash"], ["slowpoke", "Slowpoke"], ["slowbro", "Slowbro"], ["magnemite", "Magnemite"], ["magneton", "Magneton"], ["farfetch'd", "Farfetch'D"], ["doduo", "Doduo"], ["dodrio", "Dodrio"], ["seel", "Seel"], ["dewgong", "Dewgong"], ["grimer", "Grimer"], ["muk", "Muk"], ["shellder", "Shellder"], ["cloyster", "Cloyster"], ["gastly", "Gastly"], ["haunter", "Haunter"], ["gengar", "Gengar"], ["onix", "Onix"], ["drowzee", "Drowzee"], ["hypno", "Hypno"], ["krabby", "Krabby"], ["kingler", "Kingler"], ["voltorb", "Voltorb"], ["electrode", "Electrode"], ["exeggcute", "Exeggcute"], ["exeggutor", "Exeggutor"], ["cubone", "Cubone"], ["marowak", "Marowak"], ["hitmonlee", "Hitmonlee"], ["hitmonchan", "Hitmonchan"], ["lickitung", "Lickitung"], ["koffing", "Koffing"], ["weezing", "Weezing"], ["rhyhorn", "Rhyhorn"], ["rhydon", "Rhydon"], ["chansey", "Chansey"], ["tangela", "Tangela"], ["kangaskhan", "Kangaskhan"], ["horsea", "Horsea"], ["seadra", "Seadra"], ["goldeen", "Goldeen"], ["seaking", "Seaking"], ["staryu", "Staryu"], ["starmie", "Starmie"], ["mr.mime", "Mr.Mime"], ["scyther", "Scyther"], ["jynx", "Jynx"], ["electabuzz", "Electabuzz"], ["magmar", "Magmar"], ["pinsir", "Pinsir"], ["tauros", "Tauros"], ["magikarp", "Magikarp"], ["gyarados", "Gyarados"], ["lapras", "Lapras"], ["ditto", "Ditto"], ["eevee", "Eevee"], ["vaporeon", "Vaporeon"], ["jolteon", "Jolteon"], ["flareon", "Flareon"], ["porygon", "Porygon"], ["omanyte", "Omanyte"], ["omastar", "Omastar"], ["kabuto", "Kabuto"], ["kabutops", "Kabutops"], ["aerodactyl", "Aerodactyl"], ["snorlax", "Snorlax"], ["articuno", "Articuno"], ["zapdos", "Zapdos"], ["moltres", "Moltres"], ["dratini", "Dratini"], ["dragonair", "Dragonair"], ["dragonite", "Dragonite"], ["mewtwo", "Mewtwo"], ["mew", "Mew"]]
        readonly property var kinds:["give","defeat","catch","dex","battle"]
        property var stock:[]
        property var team:[]
        property var gifts:[]
        property alias objective:objective
        property alias page:tabs.currentIndex
        property alias enableQuest:quest.checked
        property alias enableShop:shop.checked
        property alias missionName:missionName
        readonly property var outfits: [[100,"Nhà Kinh Doanh"],[101,"Người Câu Cá"],[102,"Rapper"],[103,"Vận động Viên"],[104,"Người Da Màu"],[105,"KungFu"],[106,"Nhà Thám Hiểm"],[107,"Lính đánh Thuê"],[108,"Dân Gian Hồ"],[109,"Nhà Mạo Hiểm"],[110,"đội Hỏa Tiễn"],[111,"Seavell"],[112,"Sealvell Queen"],[113,"Naturia"],[114,"Naturia Keeper"],[115,"Orebound"],[116,"Orebound Hero"],[117,"Raibolt"],[118,"Raibolt Legend"],[119,"Psycraft"],[120,"Psycraft Enigma"],[121,"Wingeon"],[122,"Wingeon Dragon"],[123,"Malefic"],[124,"Malefic Lady"],[125,"Gardestrike"],[126,"Gardestrike Champion"],[127,"Volcanic"],[128,"Volcanic Master"],[129,"Nhà Thu Phục Pokemon"],[130,"Dracula"],[131,"đầu Lâu"],[132,"Bậc Thầy Pokemon"],[133,"Huấn Luyện Viên 2"],[134,"Lính đánh Thuê 2"],[135,"Nhà Võ Thuật"],[136,"Người Dẫn Chương Trình"],[137,"Chú Rể"],[138,"điện ảnh"],[139,"Tuổi Trẻ"],[140,"Nghệ sĩ đường phố"],[141,"Mọt Sách"]]
        property var previous:[]
        property alias chainIndex:prereq.currentIndex
        property alias repeatDaily:daily.checked
        property alias district:areaName.text
        function loadConfig(c){
            locked.checked=false; product.currentIndex=0;fighter.currentIndex=0;qty.value=1;buyBack.value=0
            c=c||{}
            previous=studio.data.npcs.filter(a=>a.id!==studio.npc.id&&a.quest&&a.services)
            prereq.currentIndex=previous.findIndex(a=>a.id===c.after)+1
            daily.checked=c.daily===true
            costume.currentIndex=outfits.findIndex(a=>a[0]===c.outfit)+1
            area.checked=!!c.area
            areaName.text=c.area?.name||""
            x1.value=c.area?.x1??studio.npc.x;y1.value=c.area?.y1??studio.npc.y
            x2.value=c.area?.x2??studio.npc.x;y2.value=c.area?.y2??studio.npc.y
            floorZ.value=c.area?.z??studio.npc.z
            missionName.text=c.title||""
            objective.currentIndex=Math.max(0,kinds.indexOf(c.kind))
            need.value=c.count||1
            wanted.currentIndex=Math.max(0,items.findIndex(a=>a[0]===c.item))
            hunted.currentIndex=Math.max(0,species.findIndex(a=>a[0]===c.species))
            gold.value=c.gold||0;xp.value=c.xp||0
            bonus.currentIndex=species.findIndex(a=>a[0]===c.bonus)+1
            bonusLevel.value=c.level||5
            stock=c.stock||[];team=c.team||[];gifts=c.gifts||[]
            tabs.currentIndex=0
        }
        function config(){
            return {after:previous[prereq.currentIndex-1]?.id||"",daily:daily.checked,
                outfit:outfits[costume.currentIndex-1]?.[0]||0,
                area:area.checked?{name:areaName.text.trim(),x1:x1.value,y1:y1.value,x2:x2.value,y2:y2.value,z:floorZ.value}:null,
                title:missionName.text.trim(),kind:kinds[objective.currentIndex],count:need.value,
                item:items[wanted.currentIndex][0],species:species[hunted.currentIndex][0],
                gold:gold.value,xp:xp.value,bonus:bonus.currentIndex>0?species[bonus.currentIndex-1][0]:"",level:bonusLevel.value,
                stock:stock,team:team,gifts:gifts}
        }
        function validate(linked){
            const c=config()
            if(!quest.checked&&(c.after||c.daily||c.outfit||c.area))return "Bật Nhiệm vụ để dùng chuỗi và mở khóa."
            if(!quest.checked&&previous.some(a=>a.services.after===studio.npc.id))return "Hãy tháo liên kết nhiệm vụ ở NPC tiếp theo trước."
            let key=c.after
            const chain=new Set([studio.npc.id])
            while(key){
                if(chain.has(key))return "Chuỗi nhiệm vụ tạo vòng lặp."
                chain.add(key)
                key=previous.find(a=>a.id===key)?.services.after
            }
            const r=c.area
            if(r){
                if(!r.name||r.x1>r.x2||r.y1>r.y2)return "Nhập tên khu và tọa độ từ góc trên trái đến dưới phải."
                if(studio.data.npcs.concat([studio.npc]).some(a=>chain.has(a.id)&&a.z===r.z&&a.x>=r.x1&&a.x<=r.x2&&a.y>=r.y1&&a.y<=r.y2))
                    return "Khu khóa chứa NPC cần gặp để mở khu."
            }
            if(quest.checked){
                if(!c.title||!linked("mission"))return "Đặt tên nhiệm vụ và nối một câu trả lời đến Nhiệm vụ."
                if(c.kind==="dex"&&c.count>151)return "Pokédex chỉ có 151 loài."
                if(c.kind==="battle"&&!team.length)return "Hãy thêm đội hình cho trận đấu."
                if(c.kind==="give"&&c.item===2147&&c.count>9999)return "Chỉ có thể giao tối đa 9.999 Pokéball."
            }
            if(stock.length&&(!shop.checked||!linked("shop")))return "Bật Cửa hàng và nối câu trả lời đến Cửa hàng."
            if(team.length&&!linked("practice"))return "Nối câu trả lời đến Đối chiến."
            if(stock.some(r=>r.lock)&&!quest.checked)return "Hàng khóa cần bật Nhiệm vụ."
            return ""
        }
        function itemName(id){return items.find(a=>a[0]===id)?.[1]||String(id)}
        contentItem:Column {
            spacing:12
            TabBar {id:tabs;width:services.width-48
                TabButton {text:"Nhiệm vụ"}
                TabButton {text:"Phần thưởng"}
                TabButton {text:"Cửa hàng"}
                TabButton {text:"Đội hình"}
                TabButton {text:"Chuỗi & mở khóa"}
            }
            Column {
                spacing:12;visible:tabs.currentIndex===0
                CheckBox {palette.windowText:studio.ink;text:"Bật nhiệm vụ cho NPC này";checked:quest.checked;onClicked:quest.checked=checked}
                TextField {id:missionName;width:600;maximumLength:75;placeholderText:"Tên nhiệm vụ"}
                Row {
                    spacing:8
                    ComboBox {id:objective;width:275;model:["Giao vật phẩm","Hạ Pokémon","Bắt Pokémon","Số loài đã bắt","Thắng NPC này"]}
                    ComboBox {id:wanted;visible:objective.currentIndex===0;width:290;model:services.items.map(a=>a[1]+"  #"+a[0])}
                    ComboBox {id:hunted;visible:[1,2].includes(objective.currentIndex);width:235;model:services.species.map(a=>a[1])}
                }
                Row {spacing:10;visible:objective.currentIndex!==4
                    Label {color:studio.ink;text:"Số lượng";anchors.verticalCenter:parent.verticalCenter}
                    SpinBox {id:need;from:1;to:99999;editable:true;width:190}
                }
                Label {color:studio.ink;width:650;wrapMode:Text.Wrap;text:"Giao đồ sẽ trừ vật phẩm khi nhận thưởng. Hạ và bắt tính từ khi nhận nhiệm vụ. Pokédex tính cả các loài đã bắt trước đó."}
                Label {color:studio.ink;text:"Nối câu trả lời đến Nhiệm vụ / trả thưởng để nhận, xem tiến độ và trả."}
            }
            Column {
                spacing:12;visible:tabs.currentIndex===1
                Label {color:studio.ink;text:"Thưởng khi trả nhiệm vụ. Muốn thưởng thắng trận, chọn mục tiêu Thắng NPC này."}
                Row {spacing:10
                    Label {color:studio.ink;text:"Xu"}
                    SpinBox {id:gold;from:0;to:999999;editable:true;width:172}
                    Label {color:studio.ink;text:"EXP huấn luyện viên"}
                    SpinBox {id:xp;from:0;to:9999999;editable:true;width:188}
                }
                Row {spacing:10
                    ComboBox {id:bonus;width:255;model:["Không tặng Pokémon"].concat(services.species.map(a=>a[1]))}
                    Label {color:studio.ink;text:"Cấp"}
                    SpinBox {id:bonusLevel;from:1;to:100;editable:true;enabled:bonus.currentIndex>0}
                }
            }
            CheckBox {palette.windowText:studio.ink;visible:tabs.currentIndex===2;text:"Bật cửa hàng • Giá theo xu, đặt 0 để tắt một chiều";checked:shop.checked;onClicked:shop.checked=checked}
            Label {color:studio.ink;visible:tabs.currentIndex===3;text:"Đấu theo thứ tự từ trên xuống. Thêm tối đa 6 Pokémon và nối câu trả lời đến Đối chiến."}
            Row {
                visible:tabs.currentIndex>0&&tabs.currentIndex<4;spacing:6
                ComboBox {id:product;visible:tabs.currentIndex!==3;width:222;model:services.items.map(a=>a[1]+" #"+a[0])}
                ComboBox {id:fighter;visible:tabs.currentIndex===3;width:222;model:services.species.map(a=>a[1])}
                Label {color:studio.ink;text:tabs.currentIndex===3?"Cấp":tabs.currentIndex===2?"Bán ra":"Số lượng"}
                SpinBox {id:qty;width:150;from:tabs.currentIndex===2?0:1;to:tabs.currentIndex===3?100:tabs.currentIndex===1?9999:999999;editable:true;value:1}
                Label {color:studio.ink;text:"Thu vào";visible:tabs.currentIndex===2}
                SpinBox {id:buyBack;visible:tabs.currentIndex===2;width:150;from:0;to:999999;editable:true}
            }
            Row {
                visible:tabs.currentIndex>0&&tabs.currentIndex<4;spacing:10
                CheckBox {palette.windowText:studio.ink;id:locked;visible:tabs.currentIndex===2;text:"Chỉ mở sau khi trả nhiệm vụ"}
                DmeButton {
                    text:tabs.currentIndex===3?"Thêm Pokémon":"Thêm / thay theo vật phẩm";width:265
                    enabled:tabs.currentIndex===3?services.team.length<6:tabs.currentIndex!==2||((qty.value||buyBack.value)&&(!qty.value||buyBack.value<=qty.value))
                    onClicked:{
                        const id=services.items[product.currentIndex][0]
                        if(tabs.currentIndex===3)services.team=services.team.concat([{name:services.species[fighter.currentIndex][0],level:qty.value}])
                        else if(tabs.currentIndex===2)services.stock=services.stock.filter(a=>a.id!==id).concat([{id:id,buy:qty.value,sell:buyBack.value,lock:locked.checked}])
                        else services.gifts=services.gifts.filter(a=>a.id!==id).concat([{id:id,count:qty.value}])
                    }
                }
            }
            ListView {
                visible:tabs.currentIndex>0&&tabs.currentIndex<4;width:services.width-60;height:Math.max(80,services.height-380);clip:true
                model:tabs.currentIndex===3?services.team:tabs.currentIndex===2?services.stock:services.gifts
                ScrollBar.vertical:ScrollBar {}
                delegate:Row {
                    required property var modelData
                    required property int index
                    id:entry;height:39
                    Label {color:studio.ink;width:555;text:entry.modelData.name?(entry.index+1)+". "+entry.modelData.name+" • Cấp "+entry.modelData.level:
                        services.itemName(entry.modelData.id)+(entry.modelData.count?" × "+entry.modelData.count:" • Bán "+entry.modelData.buy+" / Thu "+entry.modelData.sell+(entry.modelData.lock?" • Sau nhiệm vụ":""))}
                    DmeButton {text:"Xóa";width:92;onClicked:{
                        const k=["","gifts","stock","team"][tabs.currentIndex]
                        services[k]=services[k].filter((a,i)=>i!==entry.index)
                    }}
                }
            }
            Column {
                visible:tabs.currentIndex===4;spacing:8
                Label {color:studio.ink;text:"Nhiệm vụ cần trả trước • tạo NPC trước rồi chọn tại đây"}
                ComboBox {id:prereq;width:680;model:["Không yêu cầu"].concat(services.previous.map(a=>a.name+" • "+a.services.title+" ("+[a.x,a.y,a.z].join(", ")+")"))}
                CheckBox {id:daily;palette.windowText:studio.ink;text:"Lặp mỗi ngày • đặt lại lúc 00:00 theo ngày trên máy"}
                Label {color:studio.ink;text:"Trang phục mở vĩnh viễn khi nhận thưởng"}
                ComboBox {id:costume;width:380;model:["Không tặng trang phục"].concat(services.outfits.map(a=>a[1]+"  #"+a[0]))}
                Row {spacing:8
                    CheckBox {id:area;palette.windowText:studio.ink;text:"Mở khu vực vĩnh viễn"}
                    TextField {id:areaName;enabled:area.checked;width:340;maximumLength:48;placeholderText:"Tên khu vực"}
                }
                Row {spacing:8;enabled:area.checked
                    Label {color:studio.ink;text:"Góc trên trái   X"}
                    SpinBox {id:x1;width:155;from:0;to:4095;editable:true}
                    Label {color:studio.ink;text:"Y"}
                    SpinBox {id:y1;width:155;from:0;to:4095;editable:true}
                    Label {color:studio.ink;text:"Tầng Z"}
                    SpinBox {id:floorZ;width:135;from:0;to:15;editable:true}
                }
                Row {spacing:8;enabled:area.checked
                    Label {color:studio.ink;text:"Góc dưới phải X"}
                    SpinBox {id:x2;width:155;from:0;to:4095;editable:true}
                    Label {color:studio.ink;text:"Y"}
                    SpinBox {id:y2;width:155;from:0;to:4095;editable:true}
                }
                Label {color:studio.ink;width:735;wrapMode:Text.Wrap;text:"Khóa đường vào trên đúng tầng, tính cả hai góc. Để NPC, lối hồi sinh và điểm bắt đầu ngoài khu khóa."}
            }
            DmeButton {text:"Xong • Trở về hội thoại";width:250;onClicked:services.close()}
        }
    }
    DmeDialog {
        id:preview
        property int step:0
        property var current:visible?studio.npc.dialogue[step]:null
        title:"Xem thử • dữ liệu mẫu"
        width:560;height:470
        contentItem:Column {
            spacing:8
            Label {color:studio.ink;width:510;wrapMode:Text.Wrap;textFormat:Text.PlainText;text:preview.current?preview.current.text.replace(/\{xu\}/g,"100").replace(/\{doi\}/g,"1").replace(/\{bong\}/g,"5"):""}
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
