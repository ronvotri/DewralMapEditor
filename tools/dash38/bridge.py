"""Local PokeDash 1098 RGB -> BBTK 854 RGB terrain staging."""
from pathlib import Path
import re, struct, math, json, shutil, tempfile, hashlib
import xml.etree.ElementTree as ET
from collections import Counter, defaultdict

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def u16(b, i=0):
    return struct.unpack_from('<H', b, i)[0]

def word(n):
    return struct.pack('<H', n)

def escape(b):
    return re.sub(rb'[\xfd-\xff]', lambda m: b'\xfd'+m[0], b)

def nodes(b):
    # Return exact byte offsets of tree nodes. Skip unselected tiles without decoding items.
    stack = []
    for m in re.finditer(rb'\xfd.|[\xfe\xff]', b[4:], re.S):
        i = m.start()+4
        if b[i] == 253:
            continue
        if b[i] == 254:
            if stack and stack[-1][1] is None:
                stack[-1][1] = i
            stack.append([i, None])
            if len(stack) <= 3:
                yield len(stack), i, None, None
        else:
            start, end = stack.pop()
            if len(stack) < 5:
                yield len(stack)+1, start, end or i, i+1
    require(not stack, 'OTBM chưa hoàn chỉnh')

def raw(b, start, end):
    return re.sub(rb'\xfd(.)', rb'\1', b[start+1:end], flags=re.S)

def dat(b, dash):
    pos = 12
    def take(n):
        nonlocal pos
        pos += n
        require(pos <= len(b), 'DAT bị cắt')
        return b[pos-n:pos]
    items = {}
    for cid in range(100, u16(b,4)+1):
        attrs = {}
        while (tag := take(1)[0]) != 255:
            if dash:
                k = 253 if tag == 16 else tag - (tag > 16)
            else:
                k = 254 if tag == 8 else tag - (tag > 8)
            n = {0:2,8:2,9:2,21:4,24:4,25:2,28:2,29:2,32:2,34:2}.get(k,0)
            if k == 33:
                take(6)
                take(u16(take(2))+4)
            elif k in (32,34):
                take(n)
            else:
                attrs[k] = take(n)
        start = pos
        w,h = take(2)
        if max(w,h)>1:
            take(1)
        dims = take(5)
        shape = b[start:pos]
        count = w*h*math.prod(dims)
        require(0<count<=65535, f'DAT {cid}, {pos}, {shape.hex()}')
        if dash and dims[-1]>1:
            take(6+8*dims[-1])
        ids = struct.unpack('<'+str(count)+('I' if dash else 'H'),take(count*(4 if dash else 2)))
        items[cid] = (tuple(sorted(attrs.items())), shape, ids)
    return items,pos

class Catalog:
    def __init__(self, folder, dash):
        self.hashes = {}
        self.path = folder
        self.b = (folder/'Tibia.dat').read_bytes()
        self.items,self.end = dat(self.b,dash)
        self.s = (folder/'Tibia.spr').read_bytes()
        base = 8 if dash else 6
        self.count = int.from_bytes(self.s[4:base],'little')
        self.offsets = (0,)+struct.unpack_from('<%dI'%self.count,self.s,base)
        self.otb = (folder/'items.otb').read_bytes()
        self.rows = {}
        for depth,i,e,j in nodes(self.otb):
            if depth!=2 or not j:
                continue
            r = raw(self.otb,i,e)
            at,props = 5,{}
            while at<len(r):
                tag,n = struct.unpack_from('<BH',r,at)
                props[tag]=r[at+3:at+3+n]
                at+=3+n
            if 16 in props and 17 in props:
                self.rows[u16(props[16])] = (u16(props[17]), r[:5], props)
        self.xml = (folder/'items.xml').read_bytes()
        self.meta = {}
        for x in ET.fromstring(self.xml).findall('item'):
            lo = int(x.get('id') or x.get('fromid') or 0)
            for sid in range(lo,int(x.get('toid') or lo)+1):
                self.meta[sid] = x

    def sprite(self,n):
        if n==0:
            return b''
        require(0<n<=self.count, f'Sprite ngoài catalog {n}')
        i = self.offsets[n]
        if not i:
            return b''
        j = i+5+u16(self.s,i+3)
        require(j<=len(self.s),'SPR bị cắt')
        return self.s[i:j]

    def digest(self,n):
        if n not in self.hashes:
            blob=self.sprite(n)
            px=bytearray(4096)
            i=5
            offset=0
            while i<len(blob):
                skip,size=struct.unpack_from('<HH',blob,i)
                offset+=skip*4
                i+=4
                require(offset+4*size<=4096 and i+3*size<=len(blob),f'Sprite hỏng {n}')
                for plane in range(3):
                    px[offset+plane:offset+4*size:4]=blob[i+plane:i+3*size:3]
                px[offset+3:offset+4*size:4]=bytes([255])*size
                offset+=4*size
                i+=3*size
            self.hashes[n]=hashlib.sha256(px).digest()
        return self.hashes[n]


def tiles(b, rect, floors, dest=False, notes=None):
    x1,y1,x2,y2=rect
    found={}
    area=None
    for depth,i,e,j in nodes(b):
        if depth==3 and not j:
            area=None
            if b[i+1]==4:
                a=raw(b,i,i+13)
                ax,ay,z=struct.unpack_from('<HHB',a,1)
                if z in floors and ax<=x2 and ax+255>=x1 and ay<=y2 and ay+255>=y1:
                    area=(ax,ay,z)
        if not area or depth!=4 or not j or b[i+1] not in (5,14):
            continue
        t=raw(b,i,e)
        x,y,z=t[1]+ax,t[2]+ay,z
        if not (x1<=x<=x2 and y1<=y<=y2):
            continue
        key=(x,y,z)
        if dest:
            found[key]=True
            continue
        require(key not in found, f'Ô trùng {key}')
        at=3
        if t[0]==14:
            require(notes is not None, f'Nhà riêng {key}')
            notes['Ô nhà chỉ lấy hình học']+=1
            at+=4
        if t[at:at+1]==b'\x03':
            if t[at+1:at+5]!=bytes(4):
                require(notes is not None, f'Cờ vùng {key}')
                notes['Ô bỏ cờ vùng nguồn']+=1
            at+=5
        require(len(t)==at or (len(t)==at+3 and t[at]==9),f'Thuộc tính ô {key}')
        ground=u16(t,at+1) if len(t)>at else None
        stack=[]
        if e<j-1:
            for level,s,h,k in nodes(b'OTBM'+b[e:j-1]):
                if not k:
                    continue
                if level!=1:
                    require(notes is not None,'Vật chứa')
                    notes['Vật trong hộp không nhập']+=1
                    continue
                item=raw(b'OTBM'+b[e:j-1],s,h)
                if len(item)>3 and notes is not None:
                    notes[f'Bỏ thuộc tính ô {key} ID {u16(item,1)}']+=1
                    item=item[:3]
                require(level==1 and item[0]==6 and len(item)==3,
                        f'Ô {key} có thuộc tính riêng hoặc vật chứa, hãy chọn vùng địa hình khác')
                stack.append(u16(item,1))
        if ground or stack:
            found[key]=(ground,stack)
    return found


def attrbytes(attrs):
    out=bytearray()
    for k,v in attrs:
        require(k<=31 or k==254, f'Thuộc tính DAT không hỗ trợ {k}')
        out.append(8 if k==254 else k+(k>=8))
        out.extend(v)
    return bytes(out)+b'\xff'

def semantics(c,sid):
    cid,h,props=c.rows[sid]
    attrs,shape,ids=c.items[cid]
    meta=c.meta.get(sid,[])
    keys=tuple(sorted((a.get('key','').lower(),a.get('value','')) for a in meta))
    return (h,tuple(sorted((k,v) for k,v in props.items() if k not in (16,17,32))),
            attrs,shape,tuple(c.digest(i) for i in ids),keys)

def convert(src,dst,used,notes):
    matches={}
    sprites={}
    for sid,(cid,h,p) in dst.rows.items():
        if cid in dst.items:
            matches.setdefault(semantics(dst,sid),sid)
    for i in range(dst.count+1):
        sprites.setdefault(dst.digest(i),i)
    mapping={}
    added=[]
    blobs=[]
    records=[]
    xml=[]
    newcid=max(dst.items)
    newsid=max(dst.rows)
    for sid in sorted(used):
        require(sid in src.rows, f'Server ID {sid} thiếu trong PokeDash')
        cid,h,p=src.rows[sid]
        require(cid in src.items, f'Client ID {cid} thiếu trong DAT')
        key=semantics(src,sid)
        if key in matches:
            mapping[sid]=matches[key]
            continue
        attrs,shape,ids=src.items[cid]
        require(h[0] in (0,1,2,3,4,5,6,7,8,9,10,11,12,13,14),f'Nhóm OTB {sid}')
        require(set(p)<={16,17,20,32,33,42,43},f'OTB đặc biệt {sid}, cần kiểm tra')
        # Never copy links, scripts, container contents or foreign gameplay IDs.
        if h[0] not in (0,1) or key[-1]:
            notes[f'ID {sid} chỉ dùng minh họa, cần kiểm tra cơ chế']+=1
        if shape[-1]>1:
            notes['Hoạt ảnh dùng nhịp 8.54']+=1
        if any(k==253 for k,v in attrs):
            notes['Bỏ cờ NoMoveAnimation riêng 10.98']+=1
            attrs=tuple((k,v) for k,v in attrs if k!=253)
        newcid+=1
        newsid+=1
        while newsid in dst.meta:
            newsid+=1
        require(newsid<65535 and newcid<65535,'Hết ID vật thể 8.54')
        converted=[]
        for i in ids:
            digest=src.digest(i)
            if digest not in sprites:
                blob=src.sprite(i)
                require(blob, f'Sprite rỗng {i}')
                blobs.append(blob)
                sprites[digest]=dst.count+len(blobs)
                require(sprites[digest]<=65535,'Hết ID sprite 8.54, hãy chia nhỏ vùng')
            converted.append(sprites[digest])
        added.append(attrbytes(attrs)+shape+b''.join(map(word,converted)))
        row=h
        for k,v in p.items():
            value={16:word(newsid),17:word(newcid)}.get(k,v)
            row+=bytes([k])+word(len(value))+value
        records.append(b'\xfe'+escape(row)+b'\xff')
        xml.append(f'<item id="{newsid}" name="Dash {sid}" />\n'.encode())
        mapping[sid]=matches[key]=newsid
    return mapping,added,blobs,records,xml

def write_client(dst,result,out):
    mapping,added,blobs,records,xml=result
    out.mkdir()
    b=dst.b
    (out/'Tibia.dat').write_bytes(b[:4]+word(u16(b,4)+len(added))+b[6:dst.end]+b''.join(added)+b[dst.end:])
    delta=len(blobs)*4
    offsets=[i+delta if i else 0 for i in dst.offsets[1:]]
    pos=len(dst.s)+delta
    for blob in blobs:
        offsets.append(pos)
        pos+=len(blob)
    with (out/'Tibia.spr').open('wb') as f:
        f.write(dst.s[:4]+word(len(offsets))+struct.pack('<%dI'%len(offsets),*offsets))
        f.write(dst.s[6+dst.count*4:])
        f.writelines(blobs)
    require(dst.otb.endswith(b'\xff'),'OTB lỗi cuối tệp')
    (out/'items.otb').write_bytes(dst.otb[:-1]+b''.join(records)+b'\xff')
    idx=dst.xml.rfind(b'</items>')
    require(idx>0,'XML lỗi')
    (out/'items.xml').write_bytes(dst.xml[:idx]+b''.join(xml)+dst.xml[idx:])
    return Catalog(out,False)

def merge(b,rows):
    # Insert into existing areas, never replace any existing tile.
    groups=defaultdict(list)
    for (x,y,z),(g,stack) in rows.items():
        t=bytes([5,x%256,y%256])+(b'\x09'+word(g) if g else b'')
        body=b''.join(b'\xfe'+escape(b'\x06'+word(s))+b'\xff' for s in stack)
        groups[x//256*256,y//256*256,z].append(b'\xfe'+escape(t)+body+b'\xff')
    changes=[]
    end=None
    for depth,i,e,j in nodes(b):
        if depth==3 and j and b[i+1]==4:
            key=struct.unpack_from('<HHB',raw(b,i,e),1)
            if key in groups:
                changes.append((j-1,b''.join(groups.pop(key))))
        elif depth==2 and j and b[i+1]==2:
            end=j-1
    require(end is not None,'Không thấy map data')
    for key,items in groups.items():
        changes.append((end,b'\xfe'+escape(struct.pack('<BHHB',4,*key))+b''.join(items)+b'\xff'))
    cursor=0
    chunks=[]
    for i,extra in changes:
        chunks.extend([b[cursor:i],extra])
        cursor=i
    return b''.join(chunks+[b[cursor:]])


def mapped(rows,mapping,rect,top,anchor):
    dx,dy,dz=anchor[0]-rect[0],anchor[1]-rect[1],anchor[2]-top
    return {(x+dx,y+dy,z+dz):(mapping[g] if g else None,[mapping[i] for i in stack])
            for (x,y,z),(g,stack) in rows.items()}

def plan(base,path,box,prior=None):
    require(path.resolve()==(base/'Source/global_dash.otbm').resolve(),'Chỉ chọn trên bản sao PokeDash của công cụ')
    x,y,X,Y,top,bottom=box
    require(0<=x<=X<=65535 and 0<=y<=Y<=65535 and 0<=top<=bottom<=15,'Khung chọn không hợp lệ')
    require((X-x+1)*(Y-y+1)*(bottom-top+1)<=100000,'Chọn tối đa 100.000 ô mỗi lần')
    notes=Counter()
    rows=tiles(path.read_bytes(),box[:4],range(top,bottom+1),notes=notes)
    require(rows,'Vùng trống')
    src=Catalog(base/'Dash',True)
    folder=base/'Base'
    if prior:
        folder=(base/'Results'/prior).resolve()
        require(folder.parent==(base/'Results').resolve() and folder.name.startswith('Dash-')
                and (folder/'report.json').is_file(), 'Chỉ nối tiếp kết quả đã kiểm tra')
    dst=Catalog(folder/'Client',False)
    used={i for g,s in rows.values() for i in [g,*s] if i}
    result=convert(src,dst,used,notes)
    return src,dst,rows,result,notes

def stage(base,job,box,anchor):
    src,dst,rows,result,notes=job
    target=dst.path.parent/'map'
    b=(target/'poke.otbm').read_bytes()
    x,y,z=anchor
    X,Y,Z=x+box[2]-box[0],y+box[3]-box[1],z+box[5]-box[4]
    width,height=struct.unpack_from('<HH',raw(b,4,25),5)
    require(0<=x<=X<width and 0<=y<=Y<height and 0<=z<=Z<=15,'Vượt biên map đích')
    floors=range(z,Z+1)
    rect=(x,y,X,Y)
    changes=mapped(rows,result[0],box[:4],box[4],anchor)
    conflicts=tiles(b,rect,floors,True).keys() & changes.keys()
    require(not conflicts,f'Đích đã có ô {min(conflicts) if conflicts else ""}. Hãy chọn chỗ trống.')
    updated=merge(b,changes)
    check=tiles(updated,rect,floors,notes=Counter())
    require(all(check.get(k)==v for k,v in changes.items()),'Đọc lại OTBM không khớp')
    parent=base/'Results'
    parent.mkdir(exist_ok=True)
    folder=Path(tempfile.mkdtemp(prefix='Dash-',dir=parent))
    clone=write_client(dst,result,folder/'Client')
    for old,new in result[0].items():
        a=semantics(src,old)
        v=semantics(clone,new)
        require(a[:2]==v[:2] and tuple(t for t in a[2] if t[0]!=253)==v[2]
                and a[3:5]==v[3:5], f'Đọc lại sai hình hoặc thuộc tính {old} → {new}')
    require(clone.b[clone.end:]==dst.b[dst.end:] and all(
        dst.sprite(n)==clone.sprite(n) for n in range(dst.count+1)), 'Sprite gốc bị thay đổi')
    shutil.copytree(target,folder/'map')
    (folder/'map/poke.otbm').write_bytes(updated)
    log=dict(parent=target.parent.name,box=box,anchor=anchor,tiles=len(rows),items=result[0],newItems=len(result[1]),
             newSprites=len(result[2]),notes=notes,mode='geometry-only')
    (folder/'report.json').write_text(json.dumps(log,ensure_ascii=False,indent=2),encoding='utf8')
    return folder
