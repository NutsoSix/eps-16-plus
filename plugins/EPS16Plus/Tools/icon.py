"""Icon: a corner of the panel art with the name on it. icon.py <plugin dir>"""
import sys
from PIL import Image,ImageDraw,ImageFont,ImageFilter
P=sys.argv[1]; f=Image.open(P+'/Assets/ui/face.jpg').convert('RGB'); keys=f.crop((980,1070,1580,1300)).resize((1024,392),Image.LANCZOS)
im=Image.new('RGB',(1024,1024),(20,21,24)); im.paste(keys,(0,560)); plate=f.crop((1000,66,1560,186)).resize((1024,219),Image.LANCZOS); im.paste(f.crop((900,60,1000,180)).resize((1024,560),Image.LANCZOS),(0,0))
d=ImageDraw.Draw(im); b='C:/Windows/Fonts/ariblk.ttf'; d.rectangle((0,0,1024,560),fill=(26,28,32)); d.text((512,190),'EPS',font=ImageFont.truetype('C:/Windows/Fonts/timesbd.ttf',400),fill=(236,237,238),anchor='mm'); d.text((512,455),'16 PLUS',font=ImageFont.truetype(b,150),fill=(222,52,54),anchor='mm'); d.rectangle((0,552,1024,566),fill=(70,235,250))
m=Image.new('L',(1024,1024),0); ImageDraw.Draw(m).rounded_rectangle((24,24,1000,1000),150,fill=255); o=Image.new('RGBA',(1024,1024),(0,0,0,0)); g=Image.new('RGB',(1024,1024),(214,164,84)); o.paste(g,(0,0),m); m2=Image.new('L',(1024,1024),0); ImageDraw.Draw(m2).rounded_rectangle((52,52,972,972),126,fill=255); o.paste(im,(0,0),m2)
o=o.resize((512,512),Image.LANCZOS); o.save(P+'/Assets/icon.png'); o.save(P+'/Assets/icon.ico',sizes=[(s,s) for s in(16,24,32,48,64,128,256)])
