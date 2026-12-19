"""Portable launcher and preview for the DME selection action."""
import sys, os, subprocess, json, shutil, threading, queue
from pathlib import Path
import tkinter as tk
from tkinter import ttk, messagebox
from PIL import Image, ImageTk

base=Path(__file__).resolve().parent
sys.path.insert(0,str(base))
from bridge import plan,stage,require,u16

def profile(editor,client,dash):
    key='dash1098' if dash else 'bbtk854'
    files={k:(client/('Tibia.'+k if k in ('dat','spr') else 'items.'+k)).as_posix()
           for k in ['dat','spr','otb','xml']}
    files['otfi']='-'
    prof=dict(id=key,name=key,version=1098 if dash else 854,canary=False,
              folder=client.as_posix(),resourceKey='1098' if dash else 'BBTK854',files=files,
              flags=dict(extended=dash,alpha=False,durations=dash,groups=dash))
    ini=editor/'profile-settings/BBTK/DME-LoadProfile.ini'
    ini.parent.mkdir(parents=True,exist_ok=True)
    ini.write_text('[General]\nstudioLanguage=vi\nclientProfilesJson='+
                   json.dumps(json.dumps(dict(version=1,profiles={key:prof}),separators=(',',':')))+'\n')

def prepare(folder):
    editor=folder/'Editor'
    shutil.copytree(base/'Viewer',editor,ignore=shutil.ignore_patterns('profile-settings','*.log'))
    profile(editor,folder/'Client',False)
    (folder/'Mo-ban-sao.cmd').write_text(
        '@echo off\r\ncd /d "%~dp0Editor"\r\nset "DME_RECOVERY_DIR=%~dp0Recovery"\r\n'
        'start "" DME.exe --load-profile --profile-map "%~dp0map\\poke.otbm" '
        '--profile-client "%~dp0Client" --profile-version bbtk854\r\n',newline='')

def launch(folder=None):
    dash=folder is None
    home=base if dash else folder
    editor=home/'Editor'
    client=home/('Dash' if dash else 'Client')
    path=home/('Source/global_dash.otbm' if dash else 'map/poke.otbm')
    env=dict(os.environ,DME_RECOVERY_DIR=str(home/'Recovery'))
    for k in ('BBTK_SAVE_CHECK_SCRIPT','BBTK_SAVE_CHECK_PYTHON','BBTK_DASH_WORKER','BBTK_DASH_PYTHON'):
        env.pop(k,None)
    if dash:
        env.update(BBTK_DASH_PYTHON=str(Path(sys.executable).with_name('pythonw.exe')),
                   BBTK_DASH_WORKER=str(base/'studio.pyw'))
    subprocess.Popen([editor/'DME.exe','--load-profile','--profile-map',path,
                      '--profile-client',client,'--profile-version','dash1098' if dash else 'bbtk854'],
                     cwd=editor,env=env)

def picture(cat,sid):
    attrs,shape,ids=cat.items[cat.rows[sid][0]]
    w,h=shape[:2]
    result=Image.new('RGBA',(32*w,32*h))
    for j,n in enumerate(ids[:w*h]):
        blob=cat.sprite(n)
        if not blob:
            continue
        i=5
        pixels=bytearray()
        while i<len(blob):
            skip,size=u16(blob,i),u16(blob,i+2)
            i+=4
            require(len(pixels)//4+skip+size<=1024 and i+3*size<=len(blob),'SPR lỗi')
            pixels.extend(bytes(4*skip))
            for _ in range(size):
                pixels.extend(blob[i:i+3]+b'\xff')
                i+=3
        pixels.extend(bytes(4096-len(pixels)))
        result.paste(Image.frombytes('RGBA',(32,32),bytes(pixels)),((w-1-j%w)*32,(h-1-j//w)*32))
    result.thumbnail((40,40))
    return ImageTk.PhotoImage(result)

def dialog():
    path=Path(sys.argv[1])
    box=tuple(map(int,sys.argv[2:]))
    root.title('BBTK • Nhập địa hình PokeDash vào bản sao')
    root.geometry('740x620')
    root.minsize(600,490)
    ui=ttk.Frame(root,padding=14)
    ui.pack(fill='both',expand=True)
    label=ttk.Label(ui,text=f'Khung chữ nhật {box[:2]} → {box[2:4]}   •   Tầng {box[4]}–{box[5]}',font=('Segoe UI',13,'bold'))
    label.pack(anchor='w')
    ttk.Label(ui,text='Lấy toàn bộ khung, kể cả ô ngoài nét chọn. Không nhập NPC, spawn, script, quyền nhà hoặc nhiệm vụ.').pack(anchor='w',pady=5)
    status=ttk.Label(ui,text='Đang đọc map và đối chiếu sprite…',wraplength=560)
    status.pack(anchor='w')
    selector=ttk.Frame(ui)
    selector.pack(fill='x',pady=4)
    ttk.Label(selector,text='Bản đích đã lưu   ').pack(side='left')
    choices=['BBTK • bản thử ban đầu']+[f.name for f in sorted((base/'Results').glob('Dash-*'),
        key=lambda d:d.stat().st_mtime,reverse=True) if (f/'Mo-ban-sao.cmd').exists()]
    targetbox=ttk.Combobox(selector,state='readonly',values=choices,width=31)
    targetbox.current(0)
    targetbox.pack(side='left')
    ttk.Label(selector,text='   Mỗi lần tạo một bản mới').pack(side='left')
    bar=ttk.Frame(ui)
    bar.pack(fill='x',side='bottom',pady=5)
    ttk.Label(bar,text='Góc trên trái đích').pack(side='left')
    inputs=[]
    for key in 'XYZ':
        ttk.Label(bar,text=key).pack(side='left',padx=4)
        entry=ttk.Entry(bar,width=6)
        entry.pack(side='left')
        inputs.append(entry)
    inputs[2].insert(0,str(box[4]))
    log=tk.Text(ui,height=5,wrap='word',font=('Segoe UI',10))
    log.pack(fill='x',side='bottom',pady=4)
    style=ttk.Style(root)
    style.configure('Treeview',rowheight=44)
    tree=ttk.Treeview(ui,columns=('src','dst','type'),height=5)
    scroll=ttk.Scrollbar(ui,command=tree.yview)
    scroll.pack(side='right',fill='y')
    tree.configure(yscrollcommand=scroll.set)
    tree.pack(fill='both',expand=True)
    for col,title in zip(('#0','src','dst','type'),('Hình mẫu','ID nguồn','ID đích','Xử lý')):
        tree.heading(col,text=title)
        tree.column(col,width=120)
    images=[]
    events=queue.Queue()
    def work(fn):
        try:
            events.put(fn())
        except Exception as exc:
            events.put(exc)
    def start(fn):
        targetbox.configure(state='disabled')
        button.configure(state='disabled')
        threading.Thread(target=work,args=(fn,),daemon=False).start()
        root.after(100,poll)
    def apply():
        try:
            anchor=tuple(int(e.get()) for e in inputs)
        except ValueError:
            return messagebox.showwarning('Tọa độ','Nhập đủ X, Y, Z bằng số nguyên.')
        if messagebox.askokcancel('Tạo bản sao',f'Chép toàn khung vào {anchor} trên bản thử BBTK?\nXem các cảnh báo bên dưới danh sách trước khi xác nhận.'):
            status.config(text='Đang kiểm tra ô đích và đọc lại bản sao…')
            def run():
                folder=stage(base,job,box,anchor)
                prepare(folder)
                return folder
            start(run)
    button=ttk.Button(bar,text='Tạo và mở bản sao',command=apply)
    button.pack(side='right')
    job=None
    def poll():
        nonlocal job
        if events.empty():
            root.after(100,poll)
            return
        event=events.get()
        targetbox.configure(state='readonly')
        if isinstance(event,Exception):
            status.config(text=str(event))
            if job:
                button.config(state='normal')
            messagebox.showerror('Chưa nhập',str(event))
        elif isinstance(event,Path):
            status.config(text=f'Đã tạo {event}\nMở lại bằng Mo-ban-sao.cmd. Chi tiết trong report.json.')
            launch(event)
            a=json.loads((event/'report.json').read_text(encoding='utf8'))['anchor']
            messagebox.showinfo('Đã tạo bản sao',f'Mở bản mới và nhấn Ctrl + G tới {a}.\n{event}\nDùng Mo-ban-sao.cmd để mở lại.')
            button.config(state='normal')
        else:
            job=event
            src,dst,rows,(mapping,items,blobs,_,_),notes=job
            status.config(text=f'{len(rows)} ô   •   Dùng lại {len(mapping)-len(items)} ID   •   Thêm {len(items)} ID và {len(blobs)} sprite')
            for source,target in mapping.items():
                images.append(picture(src,source))
                tree.insert('','end',image=images[-1],values=(source,target,'Dùng lại' if target in dst.rows else 'Tạo mới'))
            log.insert('end','\n'.join(f'{key} × {n}' for key,n in notes.items()) or 'Địa hình tĩnh')
            log.configure(state='disabled')
            button.configure(state='normal')
    def refresh(event=None):
        nonlocal job
        job=None
        prior=targetbox.get() if targetbox.current()>0 else None
        tree.delete(*tree.get_children())
        images.clear()
        log.configure(state='normal')
        log.delete('1.0','end')
        status.configure(text='Đang đọc map và đối chiếu sprite…')
        start(lambda:plan(base,path,box,prior))
    targetbox.bind('<<ComboboxSelected>>',refresh)
    root.deiconify()
    refresh()
    root.mainloop()

if __name__=='__main__':
    root=tk.Tk()
    root.withdraw()
    try:
        if len(sys.argv)==1:
            launch()
        else:
            dialog()
    except Exception as exc:
        messagebox.showerror('PokeDash',str(exc))
