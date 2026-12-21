#!/usr/bin/env python3
"""Generate only the F56 JCW 1280x480 RHMI resources (Python 3.9+, no Pillow)."""
import argparse
from pathlib import Path
import shutil
import sys
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from gaugegen.texts import LANGS, TEXTS, ui_lang_of_text_db

# (state, dashboard model, native action, title model, title text ID, focus event)
PAGES = [(10, 99, 8, 80, 260, 90), (15, 1099, 11, 82, 262, 92), (16, 2099, 13, 83, 263, 93), (17, 3099, 14, 84, 264, 94), (21, 4099, 23, 96, 266, 95)]
# Theme selector submenu: state 18, hmiAction 19 (unique global RHMI ID, never collides with state 15), strict 1:1 raAction 30..33
THEMES = [(30, 86, 270), (31, 87, 271), (32, 88, 272), (33, 89, 273), (34, 91, 274)]

def node(parent, tag, **attrs):
    return ET.SubElement(parent, tag, {k:str(v) for k,v in attrs.items()})

def strings(lang):
    return {
        1: 'JCW Gauge',
        260: 'Sport Monitor',
        262: 'Fuel & Trip',
        263: 'Performance',
        264: 'Vehicle Status',
        265: 'Theme',
        266: 'Engine Details',
        270: 'JCW Ring',
        271: 'BMW M4 GT4',
        272: 'F1 PCU-8D',
        273: 'WRC Rally1',
        274: 'Z JCW',
    }

def xml():
    root = ET.Element('pluginApps')
    app = node(root, 'pluginApp', applicationType='OnlineServices', applicationWeight=210,
               entryButtonFocusID=32751, insertAfterFocusID=2270, insertStateID=20, text='JCW Gauge')
    node(app,'comment'); node(node(app,'entryButton',action=8,id=1,model=3,imageModel=4,previewModel=22),'properties')
    actions = node(app,'actions'); models = node(app,'models'); events = node(app,'events'); states = node(app,'hmiStates')
    # Preserve framework callbacks of the v1.0.2 runtime, plus 1:1 theme selector raActions 30..33.
    node(actions,'raAction',id=6)
    node(actions,'hmiAction',id=19,target=18)
    for aid, mid, tid in THEMES:
        node(actions,'raAction',id=aid)
        node(node(models,'textIdModel',id=mid,textId=tid),'synonyms')
    for mid,tid in [(3,1),(85,265)]:
        node(node(models,'textIdModel',id=mid,textId=tid),'synonyms')
    node(models,'imageIdModel',id=4,imageId=56001)
    node(models,'raPreviewModel',id=22,modelType='StatePreview',previewState=10)
    txt = strings('en')
    for sid,mid,aid,title,tid,event in PAGES:
        node(actions,'hmiAction',id=aid,target=sid); node(events,'focusEvent',id=event,target=sid)
        node(models,'raImageModel',id=mid); node(node(models,'textIdModel',id=title,textId=tid),'synonyms')
        attrs = {} if sid == 10 else {'parentId':10}
        state = node(states,'hmiState',id=sid,text=txt[1 if sid==10 else tid],textModel=3 if sid==10 else title,**attrs)
        if sid == 10:
            opt=node(state,'optionComponents')
            for i,(_,_,native,label,key,_) in enumerate(PAGES):
                node(opt,'button',action=native,id=610+i,model=label,text=txt[key])
            node(opt,'separator',id=605)
            node(opt,'button',action=19,id=615,model=85,text=txt[265])
        image = node(node(state,'components'),'image',id=mid+200,model=mid)
        p = node(image,'properties')
        for key,value in [(2,'false'),(3,'true'),(9,1280),(10,480),(20,0),(21,0)]: node(p,'property',id=key,value=value)
    # State 18: Theme selector submenu (native buttons, 1:1 raActions 30..33)
    tstate = node(states,'hmiState',id=18,parentId=10,text=txt[265],textModel=85)
    tcomps = node(tstate,'components')
    for i, (aid, mid, tid) in enumerate(THEMES):
        node(tcomps,'button',action=aid,id=620+i,model=mid,text=txt[tid])
    ET.indent(root, space='  ')
    return ET.tostring(root,encoding='utf-8',xml_declaration=True) + b'\n'

def archive(path, members):
    with zipfile.ZipFile(path,'w') as z:
        for name,data in members.items():
            info = zipfile.ZipInfo(name); info.create_system=3; info.external_attr=0o100644 << 16
            z.writestr(info,data,compress_type=zipfile.ZIP_DEFLATED)

def generate(out):
    out.mkdir(parents=True,exist_ok=True)
    (out/'GaugeApp.xml').write_bytes(xml())
    shutil.copyfile(ROOT/'plugin/GaugeApp.manifest',out/'GaugeApp.manifest')
    archive(out/'GaugeApp_ALL_Images.zip',{'56001.png':(ROOT/'res/row_icon_63x54.png').read_bytes()})
    langs={}
    all_langs = {**LANGS, 'zh-CN': 'Chinese (Simplified)', 'zh-cn': 'Chinese (Simplified)', 'zh-TW': 'Chinese (Traditional)'}
    for lang,name in all_langs.items():
        rows={100000:name,**strings(ui_lang_of_text_db(lang) if lang in LANGS else 'en')}
        langs[lang+'.txt']=''.join(f'{k}={v}\n' for k,v in rows.items()).encode('utf-8')
    archive(out/'GaugeApp_ALL_Texts.zip',langs)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__); parser.add_argument('output',type=Path)
    generate(parser.parse_args().output)
