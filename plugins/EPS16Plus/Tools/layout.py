"""Where everything on the modern half sits (1280 x 716 units). Used by frame.py and written out as Source/Layout.h."""
W,H=1280,716
BUTTONS=[ # id, label, x, y, w, h, led colour (g r a or -)
 ('sample','SAMPLE',66,152,44,20,'r'),('source','SOURCE',116,152,44,20,'a'),
 ('norm','NORM',66,192,28,18,'-'),('reverse','REV',99,192,28,18,'-'),('trunc','TRUNC',132,192,28,18,'-'),
 ('autoloop','LOOP',66,231,28,18,'-'),('xfade','X-FADE',99,231,28,18,'-'),('fade','FADE',132,231,28,18,'-'),
 ('play','PLAY',176,152,58,20,'g'),('record','REC',240,152,30,20,'r'),
 ('song','SONG',176,192,28,18,'g'),('click','CLICK',209,192,28,18,'g'),('sync','SYNC',242,192,28,18,'g'),
 ('seqdn','SEQ -',176,231,28,18,'-'),('sequp','SEQ +',209,231,28,18,'-'),('erase','ERASE',242,231,28,18,'-'),
 ('fxon','FX ON',924,212,33,18,'g'),('bus','BUS',962,212,33,18,'a'),('hd','HD',1000,212,33,18,'g'),('patch','PATCH',1038,212,33,18,'a'),
 ('open','OPEN',924,288,33,18,'-'),('save','SAVE',962,288,33,18,'-'),('new','NEW',1000,288,33,18,'-'),('undo','UNDO',1038,288,33,18,'-'),
]
KNOBS=[ # id, label, cx, cy, radius
 ('tempo','TEMPO',300,155,17),('swing','SWING',346,155,17),('volume','VOLUME',300,219,17),('mtune','TUNE',346,219,17),
 ('pan','PAN',338,308,17),('tune','PITCH',338,373,17),
 ('cutoff','CUTOFF',942,158,19),('reso','RESO',998,158,19),('fxmix','FX MIX',1054,158,19)]
SLIDERS=[(n,l,78+i*39,312,384) for i,(n,l) in enumerate([('attack','ATTACK'),('decay','DECAY'),('sustain','SUST'),('release','REL'),('lfo','LFO'),('drive','DRIVE')])]
PANELS=[(56,114,370,261),(56,272,370,414),(912,114,1082,244),(912,258,1082,316),(1090,114,1226,414)]
TABS=[('Sampling',60,107,100),('Sequencing',170,107,112),('Voice / Layers',60,263,124),('FX / Filter',916,107,100),('File Manager',916,251,118),('Files',1094,107,84)]
SCREEN=(396,122,888,408)
DISKETTE=(914,322,1084,430)
LIST=(1096,124,1220,408)
PLATE=(428,4,852,104)
TOP=[('prev','◀',98,37,20,20),('name','',122,37,166,20),('next','▶',292,37,20,20),('presets','PRESETS',872,37,78,20),('edit','EDIT',956,37,72,20),('fxpage','EFFECTS',1034,37,72,20),('util','UTILITIES',1112,37,76,20)]
def header():
    o=['// Made by Tools/layout.py - do not edit.','#pragma once','namespace lay','{','struct Btn { const char* id; const char* label; float x, y, w, h; char led; };','struct Knob { const char* id; const char* label; float x, y, r; };','struct Sld { const char* id; const char* label; float x, y0, y1; };','struct Box { float x0, y0, x1, y1; };']
    o.append('inline const Btn buttons[] = {'+', '.join('{ "%s", "%s", %g, %g, %g, %g, \'%s\' }'%b for b in BUTTONS)+' };')
    o.append('inline const Btn top[] = {'+', '.join('{ "%s", "%s", %g, %g, %g, %g, \'-\' }'%(i,'' if not l.isascii() else l,x,y,w,h) for i,l,x,y,w,h in TOP)+' };')
    o.append('inline const Knob knobs[] = {'+', '.join('{ "%s", "%s", %g, %g, %g }'%k for k in KNOBS)+' };')
    o.append('inline const Sld sliders[] = {'+', '.join('{ "%s", "%s", %g, %g, %g }'%k for k in SLIDERS)+' };')
    for n,b in(('screen',SCREEN),('diskette',DISKETTE),('list',LIST),('plate',PLATE)): o.append('inline const Box %s { %g, %g, %g, %g };'%((n,)+b))
    o.append('constexpr float width = %d, height = %d;'%(W,H)); return o
