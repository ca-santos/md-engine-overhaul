"""
Builds the missile salvo panel of `interface/military_raids/country_raids_view.gui` from the editor design
(redesign of 2026-11-23) and saves it as the editor project `raid_missile_panel`.

It keeps the 13 other windows of the file as they are, replaces the `mk_*` elements of `raid_setup_view`
with the new layout (5 missile rows, 4 ship rows: the counts the plugin has built in, see NT / NS in
plugins/missile-system/src/mk_raidui.h) and re-lays the vanilla elements of that window for the wider
window (352 x 704). Run with the editor server up (`./hoi4nf gui`):

    python3 tools/gui-editor/examples/build_raid_panel.py out.json

then open the project in the editor, or POST it to /api/export (target "submod").
Mapping design -> plugin names is in docs/missile-raids.md, section "Layout v2".
"""
import json, random, string, urllib.request, sys
API='http://localhost:5174'
def call(path, data=None, method=None):
    req=urllib.request.Request(API+path, data=json.dumps(data).encode() if data is not None else None, method=method or ('POST' if data is not None else 'GET'))
    try: return json.load(urllib.request.urlopen(req))
    except urllib.error.HTTPError as e: return {'__status': e.code, **json.load(e)}
uid=lambda: ''.join(random.choices(string.ascii_lowercase+string.digits,k=8))
def sc(v,q=False): return {'t':'s','v':str(v),'q':q}
def blk(**kw): return {'t':'b','e':[{'k':k,'v':sc(v)} for k,v in kw.items()]}
BORDER0=[{'k':'borderSize','v':blk(x=0,y=0)}]
CELL=8
def cells(v):
    assert v%CELL==0, v
    return v//CELL
def node(type, name, x, y, w=None, h=None, props=None, extra=None, children=None, raw_pos=False):
    n={'id':uid(),'type':type,'name':name,'props':props or {},'extra':extra or [],'children':children or []}
    if raw_pos or x%CELL or y%CELL:
        n['offGrid']=True; n['raw']={'position':blk(x=x,y=y)}
        if w is not None: n['raw']['size']=blk(width=w,height=h)
    else:
        n['col']=x//CELL; n['row']=y//CELL
        if w is not None:
            if w%CELL or h%CELL: n['raw']={'size':blk(width=w,height=h)}
            else: n['cols']=w//CELL; n['rows']=h//CELL
    return n
def text(name,x,y,w,h,font,fmt,txt='',valign=None,sample=None):
    p={'font':font,'text':txt,'format':fmt,'fixedsize':'yes','multiline':'no'}
    if valign: p['vertical_alignment']=valign
    n=node('text',name,x,y,w,h,p,extra=json.loads(json.dumps(BORDER0)))
    n['required']=True
    if sample is not None: n['sample']=sample
    return n
def button(name,x,y,w,h,label=None,sprite='GFX_mini_tooltip',tip=None,font='hoi_16mbs',sound='click_default'):
    p={'quadTextureSprite':sprite,'font':font,'clicksound':sound}
    if label is not None: p['text']=label
    if tip: p['tooltip']=tip
    n=node('button',name,x,y,w,h,p); n['required']=True
    return n
def iconbtn(name,x,y,sprite,scale,tip=None,frame=None,hidden=False):
    p={'spriteType':sprite,'scale':str(scale),'clicksound':'click_default'}
    if frame: p['frame']=str(frame)
    if tip: p['tooltip']=tip
    n=node('button',name,x,y,None,None,p); n['required']=True
    if hidden: n['hidden']=True
    return n

# ---- geometry (pixels, window 352 x 704) ----
W,H=352,704
MROW0, MPITCH = 96, 64          # missile rows
SHIPLBL_Y = 424
SROW0, SPITCH = 456, 48         # ship rows
BTN_Y = 656
FAMS=[('guided','GFX_guided_missile_equipment_3_medium'),('hypersonic','GFX_hypersonic_missile_equipment_3_medium'),('ballistic','GFX_ballistic_missile_equipment_3_medium')]
# class -> frame of GFX_naval_equipment_role_icons (hull codes), 1 based
CLASSES=[('carrier',25),('battleship',18),('cruiser',15),('destroyer',14),('frigate',12),('corvette',10),('submarine',27),('support',19)]
SAMPLE_NAMES=['BGM-109D Tomahawk  [592]','BGM-109C Tomahawk  [354]','BGM-109D Tomahawk  [296]','BGM-109C Tomahawk  [177]','Long-Range Hypersonic Weapon  [60]']
SAMPLE_SHIPS=['USS Porter (DDG-78)  1','USS Nitze (DDG-94)  160','USS Kidd (DDG-100)  160','USS Stockdale (DDG-106)  160']

mk=[]
bg=button('mk_rp_bg',16,88,320,560,sprite='GFX_tiled_window_thin_border',sound='click_default')
bg['comment']='Missile salvo panel (native layer, plugin missile-system). Every mk_* name here is looked up by the plugin: see docs/missile-raids.md. Redesigned 2026-11-23 from the editor design (5 missile rows, 4 ship rows).'
mk.append(bg)
h=text('mk_rp_hdr',16,56,320,32,'hoi_24header','center',valign='center',sample='Salvo: 0 / 20'); mk.append(h)
for i in range(5):
    Y=MROW0+MPITCH*i; tip=f'MK_TIP_RT{i}'
    mk.append(button(f'mk_rt{i}_card',24,Y,288,64,tip=tip))
    for k,(fam,spr) in enumerate(FAMS):
        mk.append(iconbtn(f'mk_rt{i}_ic_{fam}',32,Y+8,spr,0.333,tip=tip,hidden=(k!=0)))
    mk.append(text(f'mk_rt{i}_name',88,Y+8,216,24,'hoi_18mbs','left',valign='center',sample=SAMPLE_NAMES[i]))
    mk.append(button(f'mk_rt{i}_m',32,Y+32,32,24,'-',tip=tip))
    mk.append(text(f'mk_rt{i}_q',72,Y+32,32,24,'hoi_16mbs','center',valign='center',sample='0'))
    mk.append(button(f'mk_rt{i}_p',112,Y+32,32,24,'+',tip=tip))
    mk.append(button(f'mk_rt{i}_p10',152,Y+32,40,24,'+10',tip=tip))
    mk.append(button(f'mk_rt{i}_max',200,Y+32,40,24,'Max',tip=tip))
    mk.append(button(f'mk_rt{i}_clr',248,Y+32,48,24,'Clr',tip=tip))
mk.append(text('mk_rp_shiplbl',24,SHIPLBL_Y,232,24,'hoi_18mbs','left',valign='center',sample='Ships 1-4 of 8'))
mk.append(button('mk_rp_up',264,SHIPLBL_Y,32,24,'^'))
mk.append(button('mk_rp_dn',304,SHIPLBL_Y,32,24,'v'))
for j in range(4):
    Y=SROW0+SPITCH*j; tip=f'MK_TIP_RS{j}'
    on=button(f'mk_rs{j}_on',20,Y-4,296,48,sprite='GFX_mk_active_tile'); on['props']['frame']='1'; on['props'].pop('text',None); on['offGrid']=True; on['raw']={'position':blk(x=20,y=Y-4)}; on.pop('col',None); on.pop('row',None)
    on['hidden']=True        # preview only: the green 'ship is selected' rim (its texture is missing in this install)
    mk.append(on)
    mk.append(button(f'mk_rs{j}',24,Y,288,40,tip=tip))
    for k,(cls,frame) in enumerate(CLASSES):
        mk.append(iconbtn(f'mk_rs{j}_ic_{cls}',32,Y+8,'GFX_naval_equipment_role_icons',0.632,tip=tip,frame=frame,hidden=(cls!='destroyer')))
    mk.append(text(f'mk_rs{j}_txt',64,Y+8,240,24,'hoi_18mbs','left',valign='center',sample=SAMPLE_SHIPS[j]))
mk.append(button('mk_rp_auto',24,BTN_Y,144,32,'Auto'))
mk.append(button('mk_rp_ok',184,BTN_Y,144,32,'Confirm'))
for n in mk:
    if n['type']=='button' and n['props'].get('text') is not None and n['name'].endswith(('_auto','_ok','_up','_dn')): pass

# ---- take the current screen and swap the panel into raid_setup_view ----
scr=call('/api/import',{'file':'interface/military_raids/country_raids_view.gui','cell':8})
view=[r for r in scr['roots'] if r['name']=='raid_setup_view'][0]
view['children']=[c for c in view['children'] if not c['name'].startswith('mk_')]
byname={c['name']:c for c in view['children']}
def setraw(n,**kw):
    n.pop('col',None); n.pop('row',None); n['offGrid']=True
    r=n.setdefault('raw',{}); 
    if 'pos' in kw: r['position']=blk(x=kw['pos'][0],y=kw['pos'][1])
    if 'size' in kw: r['size']=blk(width=kw['size'][0],height=kw['size'][1])
# window: 352 x 704, centred vertically on the left edge; hidden position off-screen to the left
for k in ('col','row','cols','rows'): view.pop(k,None)
view['offGrid']=True; view['raw']={'position':blk(x=-360,y=-352),'size':blk(width=W,height=H)}
for e in view['extra']:
    if (e['k'] or '').lower()=='show_position': e['v']=blk(x=5,y=-352)
# vanilla pieces re-laid for the wider window (they serve every other raid type)
t=byname['setup_title']; setraw(t,pos=(16,16)); t['props'].update({'maxWidth':'320','maxHeight':'40','font':'hoi_36header'})
c=byname['close_button']; setraw(c,pos=(-26,0))
s=byname['raid_creation_steps']; setraw(s,pos=(88,72))
p=byname['selection_prompt_text']; setraw(p,pos=(76,108))
l=byname['raid_selection_window']; setraw(l,pos=(16,136),size=(320,552))
for ch in l['children']:
    if ch['name']=='raid_selection_list': ch['raw']['size']=blk(x=310,y=542)
view['children'].extend(mk)
# state shown in the preview: the vanilla unit/origin lists are hidden while the salvo panel is up
for nm in ('raid_creation_steps','selection_prompt_text','raid_selection_window'): byname[nm]['hidden']=True
names=[]
def collect(n):
    if n['name'].startswith('mk_'): names.append(n['name'])
    for ch in n['children']: collect(ch)
for r in scr['roots']: collect(r)
scr['requiredNames']=sorted(set(names)); scr['name']='raid_missile_panel'; scr['view']={'activeRoot':view['id']}
for r in scr['roots']:
    def lock(n):
        if n['name'].startswith('mk_'): n['required']=True
        for ch in n['children']: lock(ch)
    lock(r)
json.dump(scr,open(sys.argv[1],'w'))
print('mk elements:',len(names),'roots:',len(scr['roots']))
