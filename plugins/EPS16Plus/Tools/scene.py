"""The workstation: every part with its place, in centimetres. Writes scene.txt and the printed panel (tex.raw)."""
import sys, math
from PIL import Image, ImageDraw, ImageFont
out=sys.argv[1]; F=sys.argv[2]
K=2.35; X0=-37.6                      # white key pitch, left edge of the keys
PZ,PY,TILT=16.2,1.9,8.0               # panel: front edge and slope
S=40; TX0,TX1,TD=-53.4,53.4,20.6      # printed panel, pixels per cm
objs=[]
# name id kind cx cy cz hx hy hz r tilt pivY pivZ mat
def add(name,id,c,h,r,mat,kind='box',tilt=0,piv=(0,0)): objs.append((name,id,kind,*c,*h,r,tilt,*piv,mat))
def onpanel(name,id,x,z,h,r,mat,lift=0,kind='box'): add(name,id,(x,PY+lift+h[1],PZ+z),h,r,mat,kind,TILT,(PY,PZ))
# case
add('base',0,(0,-3.1,17.5),(54,1.7,19),0.5,'case')
add('lip',0,(0,-1.9,-1.0),(54,1.5,0.7),0.35,'case')
add('cheekR',0,(50.4,-0.6,7.7),(3.4,2.3,8.6),0.4,'case')
add('wheelbox',0,(-46.0,-0.6,7.7),(8.0,2.3,8.6),0.4,'case')
add('keybed',0,(4.7,-2.6,8),(42.4,0.6,8.2),0.05,'dark')
onpanel('panel',0,0,10.3,(54,2.2,10.4),0.45,'panel',lift=-4.4)
add('back',0,(0,-0.6,36.3),(54,3.6,0.8),0.4,'case')
add('glow',0,(4.7,0.35,15.95),(42.2,0.10,0.10),0.02,'glow')
# keys
wi=0
for n in range(36,97):
    pc=n%12; i=n-35
    if pc in(0,2,4,5,7,9,11):
        cx=X0+(wi+0.5)*K; add('k%d'%n,i,(cx,-1.0,7.6),(K/2-0.045,1.0,7.6),0.12,'white%d'%(wi%2),tilt=0,piv=(0,24)); wi+=1
    else:
        off={1:-.14,3:.14,6:-.18,8:0,10:.18}[pc]
        cx=X0+wi*K+off; add('k%d'%n,i,(cx,0.25,10.45),(0.56,0.95,4.75),0.2,'black',tilt=0,piv=(0,26))
# wheels
for j,x in enumerate((-48.6,-43.4)):
    add('well%d'%j,0,(x,1.55,7.0),(1.5,0.22,4.4),0.2,'dark')
    add('wheel%d'%j,90+j,(x,0.2,7.0),(0.85,3.35,3.35),0.18,'wheel',kind='cyl')
for j,x in enumerate((-50.2,-46.0)): add('patch%d'%j,92+j,(x,1.95,13.6),(1.25,0.3,0.62),0.12,'btn')
# panel parts: x, z from the front of the panel
tray=(-45.6,9.6,7.0,6.6); onpanel('trayrim',0,tray[0],tray[1],(tray[2]+.35,0.12,tray[3]+.35),0.1,'case'); onpanel('tray',0,tray[0],tray[1],(tray[2],0.02,tray[3]),0.01,'dark',lift=0.24)
def slider(name,id,x): onpanel(name+'slot',id,x,10.0,(0.95,0.05,6.0),0.04,'dark')
slider('vol',95,-21.4); slider('data',96,0.0)
def btn(name,id,x,z,w=0.95,d=0.55,mat='btn'): onpanel(name,id,x,z,(w,0.28,d),0.12,mat)
modes=['LOAD','COMMAND','EDIT','EFFECTS']; digs=['ENV1','ENV2','ENV3','PITCH','FILTER','AMP','LFO','WAVE','LAYER','TRACK']
for i,m in enumerate(modes): btn(m,110+i,-16.6+i*3.6,14.6,1.25)
for i,m in enumerate(digs): btn(m,120+i,-17.0+(i%5)*2.95,9.3-(i//5)*4.4,1.0)
btn('UP',130,6.4,14.2); btn('DOWN',131,6.4,9.8); btn('LEFT',132,4.0,12.0); btn('RIGHT',133,8.8,12.0); btn('NO',134,4.6,4.4,1.2,.6); btn('YES',135,8.2,4.4,1.2,.6)
vfd=(20.6,13.6,8.9,3.3); onpanel('vfdrim',97,vfd[0],vfd[1],(vfd[2]+.5,0.22,vfd[3]+.45),0.15,'black'); onpanel('vfd',97,vfd[0],vfd[1],(vfd[2],0.02,vfd[3]),0.01,'vfd',lift=0.44)
for i in range(8): btn('T%d'%(i+1),140+i,12.6+i*2.28,5.6,0.88,0.75,'btnlite')
btn('REC',150,34.0,4.6,1.4,.75,'btnred'); btn('STOP',151,38.2,4.6,1.4,.75); btn('PLAY',152,43.6,4.6,2.4,.85,'btngreen')
with open(out+'/scene.txt','w') as f:
    for o in objs: f.write(' '.join(str(x) for x in o)+'\n')
# ---- print ----
W,H=int((TX1-TX0)*S),int(TD*S); im=Image.new('RGBA',(W,H),(0,0,0,0)); d=ImageDraw.Draw(im)
def P(x,z): return (x-TX0)*S,(TD-z)*S
fb=F+'/ChakraPetch-Bold.ttf'; fs=F+'/ChakraPetch-SemiBold.ttf'; ser='C:/Windows/Fonts/times.ttf'; ari='C:/Windows/Fonts/arialbd.ttf'
def T(x,z,s,size,font=fs,col=(208,212,214,255),a='mm'): d.text(P(x,z),s,font=ImageFont.truetype(font,int(size*S)),fill=col,anchor=a)
x,y=P(-36.6,17.6); w=10.4*S; d.rounded_rectangle((x,y-0.95*S,x+w,y+0.95*S),12,outline=(214,218,220,255),width=8); T(-31.4,17.55,'ENSONIQ',1.75,fb)
for i,s in enumerate(['ADVANCED DIGITAL SAMPLING','DYNAMIC VOICE ALLOCATION','8 TRACK SEQUENCER','24 BIT EFFECTS PROCESSOR','ONE BUTTON PLAY']): T(-36.4,14.3-i*1.6,s,.98,a='lm',col=(150,156,160,255))
T(-21.4,17.6,'VOLUME',1.0); T(0.0,17.6,'DATA',1.0)
for i,m in enumerate(modes): T(-16.6+i*3.6,16.9,m,.80)
for i,m in enumerate(digs): T(-17+(i%5)*2.95,11.35-(i//5)*4.4,str(i),1.0); T(-17+(i%5)*2.95,7.85-(i//5)*4.4,m,.86,col=(150,205,215,255))
T(6.4,16.35,'▲',.9,'C:/Windows/Fonts/seguisym.ttf'); T(6.4,8.35,'▼',.9,'C:/Windows/Fonts/seguisym.ttf'); T(4.6,6.35,'NO',.95); T(8.2,6.35,'YES',.95)
T(2.5,12.0,'◀',.8,'C:/Windows/Fonts/seguisym.ttf'); T(10.3,12.0,'▶',.8,'C:/Windows/Fonts/seguisym.ttf')
for i in range(8): T(12.6+i*2.28,3.75,str(i+1),1.15)
T(20.6,8.0,'INSTRUMENT  •  SEQUENCE  TRACKS',.9,col=(150,156,160,255))
for x,s in((34.0,'RECORD'),(38.2,'STOP'),(43.6,'PLAY')): T(x,6.95,s,1.0)
d.line([P(-38,1.6),P(48,1.6)],fill=(170,40,44,255),width=5)
d.text(P(38.0,14.0),'EPS',font=ImageFont.truetype(ser,int(6.8*S)),fill=(222,224,226,255),anchor='mm'); T(46.6,15.6,'16',3.2,ari,(206,44,48,255)); T(46.9,12.4,'PLUS',2.3,ari,(206,44,48,255)); T(41.5,9.0,'DIGITAL SAMPLING WORKSTATION',.95)
for i,s in enumerate(('PATCH','SELECT')): pass
im.save(out+'/tex.png'); open(out+'/tex.raw','wb').write(im.tobytes()); print(W,H,len(objs))
