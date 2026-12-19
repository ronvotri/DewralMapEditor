"""Install a dedicated test profile next to existing editors. No in-place migration."""
import argparse
from pathlib import Path
import runpy
import shutil

def install(root,portable,reference,viewer,target,client):
    require=lambda path: path.resolve(strict=True)
    for p in (portable/'DME.exe',viewer/'DME.exe',reference/'map/global_dash.otbm',
              reference/'Editor/data/1098',target/'poke.otbm'):
        require(p)
    for folder in (reference/'Client',client):
        for name in ('Tibia.dat','Tibia.spr','items.xml','items.otb'):
            require(folder/name)
    root.mkdir(exist_ok=False)
    shutil.copytree(reference/'Client',root/'Dash')
    shutil.copytree(reference/'map',root/'Source')
    shutil.copytree(client,root/'Base/Client')
    shutil.copytree(target,root/'Base/map')
    shutil.copytree(viewer,root/'Viewer',ignore=shutil.ignore_patterns('profile-settings','*.log'))
    install_editor(root,portable,reference)

def install_editor(root,portable,reference):
    editor=root/'Editor'
    shutil.copytree(portable,editor,ignore=shutil.ignore_patterns('profile-settings','*.log'))
    shutil.copytree(reference/'Editor/data/1098',editor/'data/1098',dirs_exist_ok=True)
    for name in ('bridge.py','studio.pyw'):
        shutil.copyfile(Path(__file__).with_name(name),root/name)
    app=runpy.run_path(str(root/'studio.pyw'))
    app['profile'](editor,root/'Dash',True)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for name in ('root','portable','reference','viewer','target','client'):
        parser.add_argument(name,type=Path)
    install(**vars(parser.parse_args()))
