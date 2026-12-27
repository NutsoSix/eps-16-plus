"""The gilded frame, name plate, panels, knobs and buttons: height maps lit by a small studio environment.
frame.py <dir with key*.raw> <fonts dir> <plugin dir>"""
import sys,os
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
from scipy import ndimage as nd
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from layout import *
A,F,PL=sys.argv[1:4]; S=2; w,h=W*S,H*S
rng=np.random.default_rng(3)
fb=lambda s:ImageFont.truetype(F+'/ChakraPetch-Bold.ttf',int(s*S)); fs=lambda s:ImageFont.truetype(F+'/ChakraPetch-SemiBold.ttf',int(s*S))
class Off:                      # an ImageDraw whose origin is the corner of the region being worked on
    def __init__(s,d,k): s.d=d; s.ox=ROI[0]*k; s.oy=ROI[1]*k
    def m(s,p):
        p=list(p)
        if p and isinstance(p[0],(tuple,list)): return [(x-s.ox,y-s.oy) for x,y in p]
        return [v-(s.oy if i%2 else s.ox) for i,v in enumerate(p)]
    def rounded_rectangle(s,p,*a,**k): s.d.rounded_rectangle(s.m(p),*a,**k)
    def polygon(s,p,**k): s.d.polygon(s.m(p),**k)
    def line(s,p,**k): s.d.line(s.m(p),**k)
    def ellipse(s,p,**k): s.d.ellipse(s.m(p),**k)
    def text(s,p,*a,**k): s.d.text(tuple(s.m(p)),*a,**k)
    def textlength(s,*a,**k): return s.d.textlength(*a,**k)
ROI=(0,0); full=None
def region(x0,y0,x1,y1):        # work on this part of the picture only (units of the layout)
    global img,w,h,yy,xx,ROI,brushH,brushV
    x0,y0,x1,y1=max(0,int(x0)),max(0,int(y0)),min(W,int(x1)+1),min(H,int(y1)+1); full['img'][ROI[1]*S:ROI[1]*S+h,ROI[0]*S:ROI[0]*S+w]=img
    q=np.s_[y0*S:y1*S,x0*S:x1*S]; ROI=(x0,y0); img=full['img'][q].copy(); h,w=img.shape[:2]; yy=full['yy'][q]; xx=full['xx'][q]; brushH=tuple(b[q] for b in full['bH']); brushV=tuple(b[q] for b in full['bV'])
def mask(fn):
    SS=2; im=Image.new('L',(w*SS,h*SS),0); fn(Off(ImageDraw.Draw(im),S*SS),S*SS); return np.asarray(im.resize((w,h),Image.BOX),np.float32)/255
def rr(d,k,x0,y0,x1,y1,r,f=255): d.rounded_rectangle((x0*k,y0*k,x1*k,y1*k),r*k,fill=f)
def poly(d,k,pts,f=255): d.polygon([(x*k,y*k) for x,y in pts],fill=f)
def rmask(x0,y0,x1,y1,r): return mask(lambda d,k:rr(d,k,x0,y0,x1,y1,r))
def bevel(m,wid,shape='round'):
    e=nd.distance_transform_edt(m>.5).astype(np.float32); t=np.clip(e/(wid*S),0,1)
    return (np.sqrt(np.clip(1-(1-t)**2,0,1)) if shape=='round' else t)*wid*S
def env(nx,ny,nz,rough):
    # reflection of a room: soft light above, warm strip lights left and right, dark floor
    rx=2*nz*nx; ry=2*nz*ny; rz=2*nz*nz-1
    def lobe(cx,cy,sx,sy): return np.exp(-((rx-cx)/(sx+rough))**2-((ry-cy)/(sy+rough))**2)
    base=.16+.30*np.clip(-ry*.5+.5,0,1)
    return base+1.25*lobe(-.15,-.62,.75,.13)+.55*lobe(.55,-.25,.12,.5)+.35*lobe(-.75,.2,.10,.6)+.28*lobe(0,.75,.9,.10)+.25*lobe(.1,-.05,.22,.18)
def noise(sx,sy,amp): n=nd.gaussian_filter(rng.standard_normal((h,w)).astype(np.float32),(sy,sx)); return n/n.std()*amp
def shade(hm,col,rough=.12,ao=6,brush=None,k=1.0):
    gy,gx=np.gradient(hm); 
    if brush is not None: gx=gx+brush[0]; gy=gy+brush[1]
    nz=1/np.sqrt(1+(gx*k)**2+(gy*k)**2); e=env(-gx*k*nz,-gy*k*nz,nz,rough)
    occ=np.clip(1-(nd.gaussian_filter(hm,ao)-hm)*.09,.35,1.15)
    return np.asarray(col,np.float32)[None,None,:]*(e*occ)[...,None]
img=np.zeros((h,w,3),np.float32)
def comp(layer,m): global img; img=img*(1-m[...,None])+layer*m[...,None]
def shadow(m,dx,dy,blur,a): global img; s=nd.shift(nd.gaussian_filter(m,blur*S),(round(dy*S),round(dx*S)),order=0); img=img*(1-np.clip(s,0,1)*a)[...,None]
GOLD=(1.02,.68,.30); SILVER=(.86,.85,.82); GUN=(.17,.175,.185); DARKG=(.055,.057,.062)
# ---- back wall: a studio out of focus, seen through smoked glass
yy,xx=np.mgrid[0:h,0:w].astype(np.float32); wall=np.zeros((h,w,3),np.float32)+np.array([.020,.018,.017])
for _ in range(46):
    cx,cy,rad=rng.uniform(0,w),rng.uniform(100,820),rng.uniform(16,60)*S/2; c=np.array([[.20,.12,.05],[.11,.10,.09],[.05,.08,.10]][rng.integers(3)])*rng.uniform(.25,.9)
    d=np.hypot(xx-cx,yy-cy); wall+=np.clip((rad-d)/7,0,1)[...,None]*c*(.6+.4*np.clip(d/rad,0,1))[...,None]*.42
for cx in(330,1000,1610,2240): wall+=np.exp(-((xx-cx)/150)**2-((yy-150)/420)**2)[...,None]*np.array([.060,.043,.026])
wall=nd.gaussian_filter(wall,(5,5,0)); wall*=np.clip(1.15-(yy/h)*.75,.2,1)[...,None]; img[:]=wall
# ---- light strips behind the top bar
for x0,x1 in((60,434),(846,1220)):
    m=rmask(x0,78,x1,83,2.5); img+=nd.gaussian_filter(m,16)[...,None]*np.array([.42,.37,.28])*1.3+nd.gaussian_filter(m,5)[...,None]*np.array([.35,.33,.28]); comp(np.ones((h,w,3),np.float32)*np.array([1.05,1.0,.90]),m)
# ---- keyboard with its shadow
def raw(n): return np.frombuffer(open(A+'/key%d.raw'%n,'rb').read(),np.uint8).reshape(600,2560,4)
def denoise(a):
    c=a[...,:3].astype(np.float32); out=np.zeros_like(c); ws=np.zeros(c.shape[:2],np.float32)
    g=nd.median_filter(c,(3,3,1)).mean(2)
    for dy in(-2,-1,0,1,2):
        for dx in(-2,-1,0,1,2):
            q=np.roll(c,(dy,dx),(0,1)); gq=np.roll(g,(dy,dx),(0,1)); wt=np.exp(-((g-gq)/9)**2-(dx*dx+dy*dy)/3.5); out+=q*wt[...,None]; ws+=wt
    return np.dstack([out/ws[...,None],a[...,3].astype(np.float32)])
kb=[denoise(raw(n)) for n in range(4)]; ky=412*S; kh=min(600,h-ky)
al=np.zeros((h,w),np.float32); al[ky:ky+kh]=kb[0][:kh,:,3]/255
shadow(al,0,-10,16,.75); shadow(al,0,4,7,.7)
lin=lambda c:(c/255)**2.2
layer=np.zeros((h,w,3),np.float32); layer[ky:ky+kh]=lin(kb[0][:kh,:,:3]); comp(layer,al)
# ---- outer frame
brushH=(np.zeros((h,w),np.float32),noise(26,.45,.055)); brushV=(noise(.45,26,.055),np.zeros((h,w),np.float32))
full=dict(img=img.copy(),yy=yy,xx=xx,bH=brushH,bV=brushV)
outer=rmask(1,1,W-1,H-1,24)
def hole(d,k):
    c=26; poly(d,k,[(38+c,70),(W-38-c,70),(W-38,70+c),(W-38,470),(W-24,500),(W-24,H-50),(W-54,H-22),(54,H-22),(24,H-50),(24,500),(38,470),(38,70+c)])
inner=mask(hole); frame=np.clip(outer-inner,0,1)
shadow(frame,3,7,9,.8)
hm=bevel(frame,13); 
groove=lambda m,dep,b: np.minimum(0,-dep*S*nd.gaussian_filter(m,b))
top=mask(lambda d,k:poly(d,k,[(24,14),(W-24,14),(W-14,24),(W-14,56),(W-40,66),(40,66),(14,56),(14,24)]))
line=np.clip(nd.gaussian_filter(np.clip(top-nd.binary_erosion(top>.5,iterations=5),0,1),.8),0,1)
hm=hm-line*2.2
out=shade(hm,GOLD,.13,8,(brushV[0]*.10,brushH[1]*.22),1.15); comp(out*(.62+.30*np.exp(-((xx/w-.5)/.22)**2)+.10*np.exp(-((yy/h-.55)/.12)**2))[...,None],frame)
inlay=np.clip(nd.binary_erosion(top>.5,iterations=7).astype(np.float32),0,1); inlay=nd.gaussian_filter(inlay,.6); comp(shade(bevel(inlay,2),SILVER,.2,6,brushH)*.52,inlay*frame)
# side channels: dark inlay with a glowing light tube
for x0,x1 in((9,20),(W-20,W-9)):
    m=rmask(x0,92,x1,462,5); comp(shade(-bevel(m,3),GUN,.3,4)*.6,m); t=rmask(x0+3.4,100,x1-3.4,454,2.1); img+=nd.gaussian_filter(t,9)[...,None]*np.array([.30,.26,.19]); comp(np.ones((h,w,3),np.float32)*np.array([1.0,.95,.83]),t)
# filigree in the corners: engraved spirals
def fili(d,k):
    import math
    for sx,sy,cx,cy in((1,1,30,28),(-1,1,W-30,28),(1,-1,14,H-60),(-1,-1,W-14,H-60),(1,-1,60,H-12),(-1,-1,W-60,H-12)):
        for t0,scale in((0,13),(2.1,8.5)):
            pts=[]
            for i in range(80): a=i/79*3.2*math.pi; r=scale*(1-i/90); pts.append(((cx+sx*(math.cos(a+t0)*r+t0*7))*k,(cy+sy*(math.sin(a+t0)*r*.62))*k))
            d.line(pts,fill=255,width=int(1.1*k),joint='curve')
f=mask(fili)*frame; comp(shade(bevel(f,1.1),(1.25,1.0,.62),.1,3)*.95,f*.9)
# rivets
for x,y in((56,61),(W-56,61),(20,H-70),(W-20,H-70),(20,78),(W-20,78)):
    region(x-14,y-14,x+14,y+14)
    m=mask(lambda d,k:d.ellipse(((x-3.4)*k,(y-3.4)*k,(x+3.4)*k,(y+3.4)*k),fill=255)); shadow(m,.6,1.2,1.2,.6); comp(shade(bevel(m,3.2),SILVER,.1,3),m)
region(420,H-50,W-420,H)
# bottom lip plate
m=mask(lambda d,k:poly(d,k,[(446,H),(466,H-24),(W-466,H-24),(W-446,H)])); shadow(m,0,-1,4,.6); comp(shade(bevel(m,3),GOLD,.14,5,brushH)*.75,m)
m2=mask(lambda d,k:poly(d,k,[(458,H-2),(472,H-20),(W-472,H-20),(W-458,H-2)])); comp(shade(-bevel(m2,1.2),SILVER,.25,5,brushH)*.55,m2)
# ---- name plate
region(400,0,880,140)
P0=[(428,4),(852,4),(838,58),(790,104),(490,104),(442,58)]
def sh(p,a): cx,cy=640,50; return [(x+(a if x<cx else -a),y+(a if y<cy else -a)) for x,y in p]
m=mask(lambda d,k:poly(d,k,P0)); m=np.clip((nd.gaussian_filter(m,4)-.5)*6+.5,0,1); shadow(m,2,7,8,.85); comp(shade(bevel(m,6),GOLD,.12,6,(brushH[0],brushH[1]*.4))*.85,m)
q=mask(lambda d,k:poly(d,k,sh(P0,9))); q=np.clip((nd.gaussian_filter(q,5)-.5)*6+.5,0,1); comp(shade(bevel(q,3),SILVER,.24,7,(brushH[0],brushH[1]*1.5))*.78,q)
for x,y in((470,20),(810,20),(500,88),(780,88)):
    m=mask(lambda d,k:d.ellipse(((x-3.6)*k,(y-3.6)*k,(x+3.6)*k,(y+3.6)*k),fill=255)); shadow(m,.5,1.2,1,.6); comp(shade(bevel(m,3.2),SILVER,.1,3)*.9,m); s=mask(lambda d,k:d.line(((x-2)*k,(y-1.2)*k,(x+2)*k,(y+1.2)*k),fill=255,width=int(.9*k))); img*=(1-.75*s)[...,None]
def engrave(fn,col=(.03,.03,.033)):
    t=mask(fn); lo=nd.shift(t,(1.6,.6),order=1); global img; img=img*(1-.0*lo[...,None])+np.clip(lo-t,0,1)[...,None]*.45; comp(np.ones((h,w,3),np.float32)*np.array(col),t)
def ct(d,k,x,y,s,size,b=True,sp=0,fill=255):
    fo=ImageFont.truetype(F+('/ChakraPetch-Bold.ttf' if b else '/ChakraPetch-SemiBold.ttf'),int(size*k)); tw=sum(d.textlength(c,font=fo)+sp*k for c in s)-sp*k; X=x*k-tw/2
    for c in s: d.text((X,y*k),c,font=fo,fill=fill,anchor='lm'); X+=d.textlength(c,font=fo)+sp*k
def logo(d,k):
    d.rounded_rectangle((557*k,14*k,723*k,38*k),5*k,outline=255,width=int(2.6*k)); ct(d,k,640,25.6,'ENSONIQ',24,True,3.4)
engrave(logo); 
def eps(d,k):
    fo=ImageFont.truetype('C:/Windows/Fonts/ariblk.ttf',int(35*k)); d.text((640*k,58*k),'EPS-16+',font=fo,fill=255,anchor='mm')
t=mask(eps); shadow(t,.6,1.6,1.2,.7); comp(shade(bevel(t,2.4),(.20,.205,.22),.12,3)*1.0,t)
engrave(lambda d,k:ct(d,k,640,87,'Digital Sampling Workstation',14,False,.2))
region(440,H-40,W-440,H)
engrave(lambda d,k:ct(d,k,640,H-11,'ONE BUTTON PLAY',11,True,4))
# ---- top bar buttons
def pill(x,y,bw,bh,dark=False):
    m=rmask(x-1.5,y-1.5,x+bw+1.5,y+bh+1.5,5); comp(shade(-bevel(m,2),GUN,.3,3)*.35,m); m=rmask(x,y,x+bw,y+bh,4); comp(shade(bevel(m,2.2),(.10,.105,.11) if dark else (.62,.60,.56),.22,3,brushH)*(1 if dark else .8),m)
for i,l,x,y,bw,bh in TOP:
    region(x-8,y-8,x+bw+8,y+bh+8); pill(x,y,bw,bh,i=='name')
    if l and i!='name':
        if l.isascii(): engrave(lambda d,k:ct(d,k,x+bw/2,y+bh/2,l,11.5,True,.6))
        else: engrave(lambda d,k:poly(d,k,[(x+bw/2+(3.5 if l=='◀' else -3.5),y+5.5),(x+bw/2+(3.5 if l=='◀' else -3.5),y+bh-5.5),(x+bw/2-(4 if l=='◀' else -4),y+bh/2)]))
# ---- glass panels with gilded edge
for x0,y0,x1,y1 in PANELS:
    region(x0-20,y0-20,x1+20,y1+30)
    m=rmask(x0,y0,x1,y1,5); shadow(m,1,5,6,.6); inn=rmask(x0+2,y0+2,x1-2,y1-2,4); g=img.copy()
    img=img*(1-m[...,None])+(img*.30+np.array([.010,.0105,.012]))*m[...,None]
    img+=(np.clip(1-(yy/S-y0)/(y1-y0),0,1)**2*.020)[...,None]*inn[...,None]*np.array([1,.97,.9])
    comp(shade(bevel(np.clip(m-inn,0,1),1),GOLD,.12,2)*.8,np.clip(m-inn,0,1))
for l,x,y,tw in TABS:
    region(x-10,y-10,x+tw+10,y+30)
    m=mask(lambda d,k:poly(d,k,[(x,y+18),(x+3,y),(x+tw-12,y),(x+tw,y+18)])); shadow(m,1,2,2,.6); comp(shade(bevel(m,2),(1.0,.72,.36),.18,4,(brushH[0],brushH[1]*.5))*.80,m)
    engrave(lambda d,k:d.text(((x+10)*k,(y+9.4)*k),l,font=ImageFont.truetype(F+'/ChakraPetch-Bold.ttf',int(13*k)),fill=255,anchor='lm'),(.02,.017,.012))
# ---- main screen bezel
region(350,90,930,450)
x0,y0,x1,y1=SCREEN; m=rmask(x0-13,y0-13,x1+13,y1+13,11); shadow(m,2,7,9,.8); comp(shade(bevel(m,5),(.36,.37,.385),.2,6,brushH)*.62,m)
m=rmask(x0-7,y0-7,x1+7,y1+7,7); comp(shade(-bevel(m,4),(.10,.105,.11),.25,5)*.8,m); m=rmask(x0-2,y0-2,x1+2,y1+2,4); comp(np.zeros((h,w,3),np.float32)+.004,m)
x0,y0,x1,y1=LIST; region(x0-10,y0-10,x1+10,y1+10); m=rmask(x0-2,y0+2,x1+2,y1+2,4); comp(shade(-bevel(m,2),GUN,.3,3)*.3,m); m=rmask(x0,y0+4,x1,y1,3); comp(np.zeros((h,w,3),np.float32)+.004,m)
# ---- knobs, sliders, buttons
def text(s,x,y,size,col=(.60,.60,.58),b=False): comp(np.ones((h,w,3),np.float32)*np.array(col),mask(lambda d,k:ct(d,k,x,y,s,size,b,.35)))
lab=[]
for i,l,cx,cy,r in KNOBS:
    region(cx-34,cy-34,cx+34,cy+44)
    m=mask(lambda d,k:d.ellipse(((cx-r-4)*k,(cy-r-4)*k,(cx+r+4)*k,(cy+r+4)*k),fill=255)); comp(shade(-bevel(m,2),GUN,.3,3)*.30,m)
    m=mask(lambda d,k:d.ellipse(((cx-r+1)*k,(cy-r+1)*k,(cx+r-1)*k,(cy+r-1)*k),fill=255)); shadow(m,1,4,3,.8)
    a=np.arctan2(yy/S-cy,xx/S-cx); rad=np.hypot(yy/S-cy,xx/S-cx); knurl=np.where((rad>r*.74),np.cos(a*36)*.8,0)*np.clip((rad-r*.74)/2,0,1); comp(shade(bevel(m,3)+knurl,(.115,.12,.13),.18,3),m)
    c=mask(lambda d,k:d.ellipse(((cx-r*.70)*k,(cy-r*.70)*k,(cx+r*.70)*k,(cy+r*.70)*k),fill=255)); an=.30+.28*np.abs(np.cos(a-2.2))**6+.16*np.abs(np.cos(a-.7))**8; comp((np.array([.42,.43,.45])[None,None]*an[...,None]).astype(np.float32),c); e=np.clip(c-nd.binary_erosion(c>.5,iterations=2),0,1); comp(np.ones((h,w,3),np.float32)*.30,e*.6)
    m=rmask(cx-20,cy+r+6.5,cx+20,cy+r+18.5,2.5); comp(np.zeros((h,w,3),np.float32)+np.array([.004,.010,.005]),m); e=np.clip(m-rmask(cx-19.3,cy+r+7.2,cx+19.3,cy+r+17.8,2),0,1); comp(np.ones((h,w,3),np.float32)*np.array([.09,.10,.09]),e)
    lab.append((l,cx,cy-r-8.5,8.6))
for i,l,x,ya,yb in SLIDERS:
    region(x-22,280,x+22,yb+14)
    m=rmask(x-17,288,x+17,301,2.5); comp(np.zeros((h,w,3),np.float32)+np.array([.004,.010,.005]),m)
    m=rmask(x-2.6,ya-6,x+2.6,yb+6,2.6); comp(np.zeros((h,w,3),np.float32)+.003,m); e=np.clip(rmask(x-3.6,ya-7,x+3.6,yb+7,3.4)-m,0,1); comp(shade(e*1.5,SILVER,.2,2)*.35,e)
    t=mask(lambda d,k:[d.line(((x+s*6)*k,(ya+(yb-ya)*j/10)*k,(x+s*(12 if j%5==0 else 9.5))*k,(ya+(yb-ya)*j/10)*k),fill=255,width=int(.8*k)) for j in range(11) for s in(-1,1)]); comp(np.ones((h,w,3),np.float32)*.22,t)
    lab.append((l,x,402,8.6))
for i,l,x,y,bw,bh,led in BUTTONS:
    region(x-8,y-8,x+bw+8,y+bh+8)
    m=rmask(x-1.5,y-1.5,x+bw+1.5,y+bh+1.5,4.5); comp(np.zeros((h,w,3),np.float32)+.004,m); m=rmask(x,y,x+bw,y+bh,3.5); c=(.12,.125,.135)
    if i=='play': c=(.10,.30,.14)
    if i in('record','sample'): c=(.36,.075,.07)
    comp(shade(bevel(m,2.4),c,.25,3)*1.05,m)
    if led!='-': q=rmask(x+bw/2-6,y+3.4,x+bw/2+6,y+6.2,1.4); comp(np.zeros((h,w,3),np.float32)+.006,q)
    lab.append((l,x+bw/2,y-6.6,8.2))
for l,x,y,s in lab: region(x-40,y-8,x+40,y+8); text(l,x,y,s)
# ---- disk drive with a floppy in it
x0,y0,x1,y1=DISKETTE; region(x0-20,y0-15,x1+20,y1+25); m=mask(lambda d,k:poly(d,k,[(x0+8,y0+2),(x1-8,y0+2),(x1,y0+30),(x0,y0+30)])); shadow(m,1,6,6,.85); comp(shade(bevel(m,3),(.10,.105,.115),.3,5),m)
m=rmask(x0+22,y0+15,x1-22,y0+20.5,2); comp(np.zeros((h,w,3),np.float32)+.002,m)
P=[(x0+27,y0+18),(x1-27,y0+18),(x1-14,y1-4),(x0+14,y1-4)]; m=mask(lambda d,k:poly(d,k,P)); m=np.clip((nd.gaussian_filter(m,2)-.5)*4+.5,0,1)*(yy/S>y0+18); shadow(m,1,5,4,.9); comp(shade(bevel(m,1.6),(.060,.063,.072),.3,4),m); shadow(rmask(x0+24,y0+14,x1-24,y0+19,1),0,3,3,.7)
Lb=[(x0+34,y0+33),(x1-34,y0+33),(x1-24,y1-13),(x0+24,y1-13)]; m=mask(lambda d,k:poly(d,k,Lb)); paper=np.ones((h,w,3),np.float32)*np.array([.80,.80,.77])*(.72+.28*np.clip((yy/S-y0-30)/70,0,1))[...,None]; comp(paper,m)
m=mask(lambda d,k:poly(d,k,[(x0+34,y0+33),(x1-34,y0+33),(x1-32.8,y0+39),(x0+32.8,y0+39)])); comp(np.ones((h,w,3),np.float32)*np.array([.05,.20,.42]),m)
t=mask(lambda d,k:[d.line(((x0+34-(j*1.65))*k,(y0+58+j*9.5)*k,(x1-34+(j*1.65))*k,(y0+58+j*9.5)*k),fill=255,width=max(1,int(.5*k))) for j in range(4)]); comp(np.ones((h,w,3),np.float32)*np.array([.30,.40,.55]),t*.55)
# ---- out
region(0,0,W,H)
srgb=lambda c:np.clip(np.clip(c,0,1.6)**(1/2.2)*1.0,0,1); final=srgb(img); final=np.where(final>.86,.86+.14*np.tanh((final-.86)/.14),final)
os.makedirs(PL+'/Assets/ui',exist_ok=True); u=PL+'/Assets/ui/'
Image.fromarray((np.clip(final+rng.uniform(-.5,.5,final.shape)/255,0,1)*255+.5).astype(np.uint8)).save(u+'face.jpg',quality=95,subsampling=0)
Image.fromarray((final*255).astype(np.uint8)).save(A+'/face.png')
# pressed keys: one strip per state, and which key each pixel belongs to
ids=[np.frombuffer(open(A+'/id%d.raw'%n,'rb').read(),np.uint8).reshape(600,2560) for n in range(4)]
Y0,Y1=118*S,248*S; strip=[k[Y0:Y1] for k in kb]; pid=[i[Y0:Y1] for i in ids]; own=np.zeros((3,Y1-Y0,2560),np.uint8); black=lambda n:(n%12) in(1,3,6,8,10)
sets=[[],[],[]]; wi=0
for n in range(36,97):
    if black(n): sets[2].append(n-35)
    else: sets[wi%2].append(n-35); wi+=1
for v in range(3):
    diff=np.abs(strip[v+1][...,:3]-strip[0][...,:3]).max(2)>7; diff=nd.binary_closing(nd.binary_opening(diff,iterations=1),iterations=3); s=np.array(sets[v]); inA=np.where(np.isin(pid[0],s),pid[0],0); inX=np.where(np.isin(pid[v+1],s),pid[v+1],0); o=np.where(inX>0,inX,inA)
    d,ix=nd.distance_transform_edt(o==0,return_indices=True); near=o[ix[0],ix[1]]; own[v]=np.where((o>0)|(diff&(d<26)),near,0)
    Image.fromarray(np.clip(strip[v+1][...,:3],0,255).astype(np.uint8)).save(u+'keys%d.jpg'%(v+1),quality=93,subsampling=0)
Image.fromarray(np.dstack([own[0],own[1],own[2]])).save(u+'owner.png',optimize=True)
hit=np.zeros((h,w),np.uint8); hit[ky:ky+kh]=ids[0][:kh]; Image.fromarray(hit[ky:]).save(u+'hit.png',optimize=True)
o=header(); o.append('struct Quad { const char* id; int hit; float p[8]; };'); o.append('inline const Quad parts[] = {')
for ln in open(A+'/proj.txt'):
    p=ln.split()
    if int(p[1])>=62: o.append('    { "%s", %s, { %s } },'%(p[0],p[1],', '.join('%.1ff'%float(v) for v in p[2:])))
o+=['};','constexpr float keysY = %d, keysH = %d, hitY = %d;'%(412+118,130,412),'}']; open(PL+'/Source/Layout.h','w').write('\n'.join(o)+'\n')
