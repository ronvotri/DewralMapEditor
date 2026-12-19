"""Exercise the real preview controls without committing an import."""
import sys, runpy, tkinter as tk
from tkinter import messagebox, ttk
from pathlib import Path

base=Path(sys.argv[1]).resolve()
sys.argv=[str(base/'studio.pyw'),str(base/'Source/global_dash.otbm'),'1053','1028','1056','1035','6','8']
app=runpy.run_path(sys.argv[0])
root=tk.Tk()
root.withdraw()
root.attributes('-alpha',0)
app['dialog'].__globals__['root']=root
errors=[]
def fail(*msg):
    errors.append(str(msg))
    root.quit()
root.report_callback_exception=fail
messagebox.showerror=fail
def controls(w):
    for c in w.winfo_children():
        yield c
        yield from controls(c)
def check():
    all_widgets=list(controls(root))
    button=next(c for c in all_widgets if isinstance(c,ttk.Button))
    if button.instate(['disabled']):
        root.after(200,check)
        return
    grid=next(c for c in all_widgets if isinstance(c,ttk.Treeview))
    assert len(grid.get_children())==25
    assert all(grid.item(row,'image') for row in grid.get_children())
    assert button.winfo_rootx()+button.winfo_width()<=root.winfo_rootx()+root.winfo_width()
    seen=[]
    messagebox.askokcancel=lambda title,msg: seen.append(msg) or False
    for c in all_widgets:
        if isinstance(c,ttk.Entry) and not isinstance(c,ttk.Combobox) and not c.get():
            c.insert(0,'30')
    button.invoke()
    assert len(seen)==1 and '(30, 30, 6)' in seen[0]
    print('25 thumbnail rows, confirmation and cancel PASS')
    root.quit()
root.after(100,check)
root.after(90000,lambda:fail('timeout'))
app['dialog']()
root.destroy()
assert not errors,errors
