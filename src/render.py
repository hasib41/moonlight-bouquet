"""Moonlight Bouquet: draws the video, frame by frame.

  python src/render.py still 7.6 14.2          save stills at these seconds
  python src/render.py video 0 480 out.mp4     render frames 0-479 (30 fps, no sound)
"""
import ctypes, math, os, re, subprocess, sys
from pathlib import Path
import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

cv2.setNumThreads(1)
ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
W, H, FPS = 1080, 1920, 30
MONO = "jetbrains-mono-latin-500-normal"


def font(name, size):
    return ImageFont.truetype(str(BUILD / f"{name}.ttf"), size)


fp = ctypes.POINTER(ctypes.c_float)
L = ctypes.CDLL(str(BUILD / "renderer.so"))
L.render.argtypes = [ctypes.c_float, fp, ctypes.c_float, ctypes.c_int, ctypes.c_int, ctypes.c_float, ctypes.c_float, fp]
ss=lambda a,b,x:(lambda t:t*t*t*(t*(t*6-15)+10))(min(1,max(0,(x-a)/(b-a))))
mix=lambda a,b,t:a+(b-a)*t
def cam(t):
    k=ss(2.3,6.4,t);k2=ss(14.5,21,t)
    az=mix(.62,-.30,k)+.42*ss(5,20,t)-.05*t*(1-k)
    el=mix(.80,.22,k)+.05*k2
    dist=math.exp(mix(math.log(8.6),math.log(28.6),k))*(1-.05*k2)
    return np.array([az,el,dist,mix(0,0,k),mix(.55,-.42,k),mix(1.7,0,k)],np.float32),mix(-.150,-.105,k)
yy,xx=np.mgrid[0:H,0:W].astype(np.float32)
# --- sky + moon
g=np.clip(yy/H,0,1)[...,None]
SKY=(1-g)*np.array([.010,.018,.060],np.float32)+g*np.array([.004,.006,.020],np.float32)
rng=np.random.default_rng(7)
def fbm(n,seed):
    r=np.random.default_rng(seed);o=np.zeros((n,n),np.float32)
    for k,a in((4,1),(8,.55),(16,.3),(32,.18),(64,.1)):o+=a*cv2.resize(r.random((k,k)).astype(np.float32),(n,n),interpolation=cv2.INTER_CUBIC)
    return (o-o.min())/(o.max()-o.min())
MR=470;n=MR*2+8;y_,x_=np.mgrid[0:n,0:n].astype(np.float32);rr=np.hypot(x_-n/2,y_-n/2)
ma=np.clip(MR-rr,0,1.5)/1.5;fb=fbm(n,3);lum=.66+.62*np.clip((fb-.38)*1.7,-.35,.55)+.12*(fbm(n,9)-.5)
_r=np.random.default_rng(12)
for _ in range(120):
    a_=_r.random()*6.283;q_=MR*.97*math.sqrt(_r.random());cx,cy_=n/2+q_*math.cos(a_),n/2+q_*math.sin(a_);R_=7+52*_r.random()**4
    e_=np.hypot(x_-cx,y_-cy_)/R_;lum+=-.13*np.clip(1-e_,0,1)**.5*(e_<1)+.15*np.exp(-((e_-1)/.16)**2)*(.6+.4*((cx-x_)+(cy_-y_))/(R_*1.5)).clip(0,1.3)+.03*np.exp(-(e_/2.2)**2)
lum=lum*(1-.30*(rr/MR)**4)+.22*np.exp(-((MR-rr)/9)**2)
MOON=(lum[...,None]*np.array([.27,.29,.40],np.float32)).astype(np.float32)
hx=np.hypot(xx-W/2,yy-675);HALO=(np.exp(-np.maximum(hx-MR,0)/150)*.11+np.exp(-(hx/900)**2)*.032)[...,None]*np.array([.35,.5,1.],np.float32)
STAR=np.zeros((H,W,3),np.float32)
for _ in range(260):
    x,y=rng.integers(3,W-3),rng.integers(3,1300);b=rng.random()**3*.7+.08;STAR[y,x]+=b
    if b>.4:STAR[y-1:y+2,x-1:x+2]+=b*.35
STAR=cv2.GaussianBlur(STAR,(0,0),.8)*1.8
NOI=[rng.normal(0,1,(H,W,1)).astype(np.float32)*.9 for _ in range(4)]
FF=rng.random((60,6))
def spr(r):
    n=int(r*3)*2+1;c=n//2;y,x=np.mgrid[0:n,0:n];return np.exp(-(((x-c)**2+(y-c)**2)/(r*r)))[...,None].astype(np.float32)
SP={}
GOLD=np.array([1,.68,.28],np.float32)
def dot_(img,x,y,rad,a,col=GOLD):
    k=round(rad,1);s=SP.setdefault(k,spr(k));h=s.shape[0]//2;X,Y=int(round(x)),int(round(y))
    if a<=.004 or X-h<0 or Y-h<0 or X+h>=W or Y+h>=H:return
    img[Y-h:Y+h+1,X-h:X+h+1]+=s*a*col
# --- code
FC=font(MONO,33);FB=font(MONO,24);F1=font('cormorant-garamond-latin-500-italic',84)
CODE=[('const you = "my favourite person";',-3,-1),('const rose = bloom(you);',-.35,1.2),('bouquet.grow("leaves", "lavender");',2.3,3.7),
('bouquet.add("peonies", "anemones");',4.8,6.2),('bouquet.add("lilies", "hydrangeas");',8.4,9.95),('bouquet.wrap({ ribbon: "gold" });',11.1,12.45),
('bouquet.shine(Infinity);',13.8,14.95),('> delivered: 12 flowers, 0 wilting',16.2,17.5)]
TK=re.compile(r'("[^"]*"?)|\b(const)\b|(Infinity)|\b(bloom|grow|add|wrap|shine)\b|(bouquet|rose|you|ribbon)|([^\w"]+|\w+)')
CO=[(247,205,132),(196,160,255),(255,160,122),(126,200,255),(236,240,255),(150,162,200)]
WX,WY,WW,WH=60,1262,960,372
def panel(img,t):
    S=1
    im=Image.new('RGBA',(WW,WH),(0,0,0,0));d=ImageDraw.Draw(im)
    for i,c in enumerate([(247,205,132),(126,150,230),(90,104,160)]):d.ellipse((30+i*30,24,46+i*30,40),fill=c+(255,))
    d.text((WW/2,32),'bouquet.js',font=FB,fill=(150,162,200,255),anchor='mm');d.line((0,63,WW,63),fill=(120,150,230,60),width=2)
    cur=max(i for i,c in enumerate(CODE) if t>=c[1]);LH=56
    # scroll so that the newest line sits within five rows
    sc=0
    for i,c in enumerate(CODE):
        if i>4:sc+=ss(c[1]-.35,c[1],t)
    body=Image.new('RGBA',(WW,WH-66),(0,0,0,0));b=ImageDraw.Draw(body);cw=FC.getlength('m')
    for i,(s,a,e) in enumerate(CODE):
        y=20+(i-sc)*LH
        if t<a or y<-26:continue
        n=len(s) if t>=e else int(len(s)*(t-a)/(e-a));fl=math.exp(-max(0,t-e)*2.2) if t>=e else 0
        if i==cur:b.rectangle((0,y-6,WW,y+LH-8),fill=(120,150,240,30))
        if fl>.02:b.rectangle((0,y-6,WW,y+LH-8),fill=(255,190,90,int(95*fl)))
        if i==cur:b.rectangle((0,y-6,5,y+LH-8),fill=(247,205,132,255))
        if i<7:b.text((58,y+21),str(i+1),font=FC,fill=(92,104,156,255),anchor='rm')
        if i==7:b.text((84,y+21),s[:n],font=FC,fill=(160,236,190,255),anchor='lm')
        else:
            for m in TK.finditer(s):
                w=s[m.start():min(m.end(),n)]
                if m.start()<n:b.text((84+m.start()*cw,y+21),w,font=FC,fill=CO[m.lastindex-1]+(255,),anchor='lm')
        if i==cur and (t<e or (t*1.6)%1<.55):b.rectangle((86+n*cw,y+3,89+n*cw,y+39),fill=(255,214,140,255))
    ba=np.array(body);ba[:20,:,3]=(ba[:20,:,3]*np.linspace(0,1,20)[:,None]**3).astype(np.uint8);im.alpha_composite(Image.fromarray(ba),(0,66))
    A=np.array(im).astype(np.float32)/255;al=A[...,3:]*PM[...,None]
    r=img[WY:WY+WH,WX:WX+WW];bl=cv2.resize(cv2.GaussianBlur(cv2.resize(r,(WW//6,WH//6),interpolation=cv2.INTER_AREA),(0,0),5),(WW,WH))
    base=bl*.30+np.array([.030,.042,.105],np.float32)
    r[:]=r*(1-PM[...,None])+base*PM[...,None];r[:]=r*(1-al)+A[...,:3]*al
    r+=PE[...,None]*np.array([.80,.66,.42],np.float32)*.55
def mask(ins,rad):
    m=Image.new('L',(WW*2,WH*2));ImageDraw.Draw(m).rounded_rectangle((ins*2,ins*2,(WW-ins)*2-1,(WH-ins)*2-1),rad*2,fill=255);return np.array(m.resize((WW,WH),Image.LANCZOS)).astype(np.float32)/255
PM=mask(0,30);PE=np.clip(PM-mask(2,28),0,1)*np.linspace(1,.25,WH,dtype=np.float32)[:,None]
HD=[(0,.25,0.)]+[(-1.40,.66,6.25),(1.42,.52,6.5625),(-.70,1.58,6.875),(.84,-.62,7.1875),(-1.98,-.28,7.5),(1.98,-.38,7.8125),(0,2.22,8.125),(.78,1.62,10.),(-.82,-.66,10.3125),(-1.72,1.62,10.625),(1.76,1.42,10.9375)]
def proj(p,c,cy):
    az,el,d,tx,ty,tz=c;f=np.array([-math.sin(az)*math.cos(el),-math.sin(el),-math.cos(az)*math.cos(el)]);C=np.array([tx,ty,tz])-f*d
    R=np.cross(f,[0,1,0]);R/=np.linalg.norm(R);U=np.cross(R,f);q=np.array(p)-C;z=q@f;return W/2+q@R*2.02*H/z,H*(.5+cy)-q@U*2.02*H/z
buf=np.zeros((H,W,4),np.float32)
cm=Image.new('L',(W,200));ImageDraw.Draw(cm).text((W/2,100),'Made for you, line by line',font=F1,fill=255,anchor='mm');CM=np.array(cm).astype(np.float32)/255
assert CM[:,:60].max()==0 and CM[:,-60:].max()==0
CG=cv2.GaussianBlur(CM,(0,0),14)
def frame(t,i=0):
    t=t*1.25  # 20 s story told in 16 s
    c,cy=cam(t);k=ss(2.3,6.4,t)
    sw=.95*math.exp(-((t-15.25)/.5)**2)+ss(14.9,16.2,t)*(.62+.12*math.sin((t-15)*2*math.pi/2.5))
    L.render(t,c.ctypes.data_as(fp),2.02,W,H,sw,cy,buf.ctypes.data_as(fp))
    bg=SKY*.52+STAR*(.8+.2*math.sin(t*2));mk=(.30+.70*k)*(1+.22*min(sw,1))
    bg=bg+HALO*mk
    oy=int(675-n/2+(1-k)*-60);ox=(W-n)//2;bg[oy:oy+n,ox:ox+n]=bg[oy:oy+n,ox:ox+n]*(1-ma[...,None])+(MOON*mk+SKY[oy:oy+n,ox:ox+n]*.5)*ma[...,None]
    a=buf[...,3:];img=buf[...,:3]+bg*(1-a)
    # fireflies
    for m,(x,y,p,q,r,s) in enumerate(FF):
        px=(x*W+70*math.sin(t*(.3+.4*q)+p*6)+20*math.sin(t*1.3+r*6));py=(y*1900-t*(14+26*r))%1900;b=max(0,math.sin(t*(1+1.4*q)+s*6.28))**2
        dot_(img,px,py,2.2+1.6*r,b*(.7+.5*min(sw,1)));dot_(img,px,py,9+6*r,b*.10)
    # sparks: from the editor to whatever the line creates
    ev=[(x,y,T) for x,y,T in HD[1:]]
    ev+=[(xx_,-.2,3.75+.05*j) for j,xx_ in enumerate((-2,-1,0,1,2))]+[(xx_,-3.05,12.5+.08*j) for j,xx_ in enumerate((-.6,.6,0))]+[(xx_,1.0,15.0) for xx_ in(-2,-1,0,1,2)]
    for e,(x,y,T) in enumerate(ev):
        if not T-.65<t<T+.75:continue
        z=1.55*math.sqrt(max(.02,1-x*x/5.6-(y-.5)**2/4.6)) if y>-3 else .4;X,Y=proj((x,y,z),c,cy);R=np.random.default_rng(e+50).random((34,4))
        for a_,b_,c_,d_ in R:
            s=(t-(T-.62+.22*a_))/.5
            if 0<s<1:
                u=s*s*(3-2*s);x0=W/2+(b_-.5)*640;px=(1-u)*x0+u*X+math.sin(u*math.pi)*(c_-.5)*190;py=(1-u)*WY+u*Y;dot_(img,px,py,2.+1.8*d_,1.1*math.sin(s*math.pi)**.6)
            w=(t-T)/.7
            if 0<w<1:
                an=a_*6.283;rd=(40+110*b_)*(1-(1-w)**3);dot_(img,X+math.cos(an)*rd,Y+math.sin(an)*rd+30*w*w,1.8+1.5*c_,(1-w)**1.5)
    img=np.minimum(img,2.2)
    q=cv2.resize(img,(W//4,H//4),interpolation=cv2.INTER_AREA);b=np.maximum(q-.50,0)
    gl=cv2.GaussianBlur(b,(0,0),3)*.28+cv2.GaussianBlur(b,(0,0),12)*.30+cv2.GaussianBlur(q,(0,0),40)*.05
    img=img+cv2.resize(gl,(W,H))*(1+.35*min(sw,1.2))
    img=1-np.exp(-img*1.30);img=np.power(np.maximum(img,0),1/1.65)
    lu=cv2.transform(img,np.float32([[.3,.55,.15]]))[...,None];img=np.maximum(lu+(img-lu)*1.24,0);c_=np.minimum(img,1);img=img+.22*(c_*c_*(3-2*c_)-c_)
    if t>15.5:
        w=np.linspace(-.1,1.1,W,dtype=np.float32)[None,:,None];rv=np.clip(((t-15.5)/1.4*1.3-w)/.14,0,1);r=img[52:252];r*=1-.4*CG[...,None]*rv;r+=CG[...,None]*rv*np.array([.35,.24,.08],np.float32);r[:]=r*(1-CM[...,None]*rv)+np.array([1,.94,.82],np.float32)*CM[...,None]*rv
    panel(img,t)
    if t>19.4:img*=1-ss(19.4,20.02,t)
    return np.clip(img*255+NOI[i%4],0,255).astype(np.uint8)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    if sys.argv[1] == "still":
        for x in sys.argv[2:]:
            cv2.imwrite(str(BUILD / f"still_{x}.png"), frame(float(x))[..., ::-1])
        return
    a, b, out = int(sys.argv[2]), int(sys.argv[3]), Path(sys.argv[4])
    tmp = out.with_name("tmp_" + out.name)
    cmd = ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
           "-vf", "scale=out_color_matrix=bt709:out_range=tv", "-c:v", "libx264", "-crf", "17", "-preset", "veryfast",
           "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-g", "30", str(tmp)]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for i in range(a, b):
        p.stdin.write(frame(i / FPS, i).tobytes())
    p.stdin.close()
    if p.wait():
        sys.exit("ffmpeg failed")
    os.replace(tmp, out)


if __name__ == "__main__":
    main()
