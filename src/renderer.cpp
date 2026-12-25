// Moonlight Bouquet: a small software 3D renderer.
// Deferred shading, a shadow map and 2x2 supersampling. No GPU needed.
// render(t, ...) builds the whole scene for time t (seconds on the 20 s story clock).
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cstdint>
using namespace std; typedef float F;
struct V{F x,y,z;};
static inline V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};} static inline V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
static inline V operator*(V a,F s){return{a.x*s,a.y*s,a.z*s};} static inline V operator*(V a,V b){return{a.x*b.x,a.y*b.y,a.z*b.z};}
static inline F dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} static inline V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static inline V norm(V a){F l=sqrtf(dot(a,a))+1e-9f;return a*(1/l);} static inline V mix(V a,V b,F t){return a+(b-a)*t;} static inline F mixf(F a,F b,F t){return a+(b-a)*t;}
static inline F cl(F x,F a=0,F b=1){return x<a?a:x>b?b:x;} static inline F ss(F a,F b,F x){x=cl((x-a)/(b-a));return x*x*(3-2*x);}
static inline F h1(uint32_t n){n=(n^61)^(n>>16);n*=9;n^=n>>4;n*=0x27d4eb2d;n^=n>>15;return (n&0xffffff)/16777216.f;}
const F PI=3.14159265f;
struct Mat{V base,tip,edge;F cell,len,wid,lg,spec,trans,ao;int kind,seed;F glow;}; // len,wid world size at rest (wid = full width)
struct P{Mat m;F reveal,sol;}; static F gS=9,gGlow=0;
struct Vx{V p,n;F u,v;V s;F sx,sy,lx,ly;};
static vector<P> ps; static vector<Vx> vs; static vector<int> ti; static vector<uint16_t> tp;
template<class Fn> void emit(const Mat&m,F reveal,int nu,int nv,Fn f){
  if(reveal<=0.001f)return; int b=vs.size(),pid=ps.size();ps.push_back({m,reveal,gS});
  for(int j=0;j<=nv;j++)for(int i=0;i<=nu;i++){Vx x;x.u=-1+2.f*i/nu;x.v=(F)j/nv;x.p=f(x.u,x.v);vs.push_back(x);}
  int W=nu+1;
  for(int j=0;j<=nv;j++)for(int i=0;i<=nu;i++){V a=vs[b+j*W+min(i+1,nu)].p-vs[b+j*W+max(i-1,0)].p;V c=vs[b+min(j+1,nv)*W+i].p-vs[b+max(j-1,0)*W+i].p;vs[b+j*W+i].n=norm(cross(a,c));}
  // degenerate first row
  for(int i=0;i<=nu;i++){V n=vs[b+W+i].n; if(dot(vs[b+i].n,n)<.3f)vs[b+i].n=n;}
  for(int j=0;j<nv;j++){if((F)j/nv>reveal)break;for(int i=0;i<nu;i++){int q=b+j*W+i;int t[6]={q,q+1,q+W,q+1,q+W+1,q+W};for(int k=0;k<6;k++)ti.push_back(t[k]);tp.push_back(pid);tp.push_back(pid);}}
}
struct Fr{V o,x,y,z;V w(V p)const{return o+x*p.x+y*p.y+z*p.z;}};
static Fr frame(V o,V up,F spin,F s){V y=norm(up);V r=fabsf(y.z)<.9f?V{0,0,1}:V{1,0,0};V x=norm(cross(y,r));V z=cross(x,y);V X=x*cosf(spin)+z*sinf(spin),Z=z*cosf(spin)-x*sinf(spin);return{o,X*s,y*s,Z*s};}

// ---------- flowers: 0 rose 1 peony 2 ranunculus
static V bez(V a,V b,V c,F t){return a*((1-t)*(1-t))+b*(2*t*(1-t))+c*(t*t);}
static void tube(V a,V b,V c,F r0,F r1,Mat m,F rev,int nv=16,int nu=8){
  if(rev<=.01f)return; emit(m,rev,nu,nv,[&](F u,F v){V p=bez(a,b,c,v),d=norm(bez(a,b,c,v+.02f)-bez(a,b,c,v-.02f));V x=norm(cross(d,V{.13f,.1f,1})),y=cross(d,x);F r=mixf(r0,r1,v);return p+x*(cosf(u*PI)*r)+y*(sinf(u*PI)*r);});}
static void leaf(V o,V d,V nrm,F L,F W,F s,int shape,Mat m,F fold,F bend,int nu=10,int nv=12){
  if(s<=.01f)return; d=norm(d);V x=norm(cross(d,nrm));V n=norm(cross(x,d));L*=s;W*=s;m.len=L/s;m.wid=2*W/s;
  emit(m,1,nu,nv,[&](F u,F v){F w=shape==0?powf(sinf(PI*powf(cl(v,.0f,1),.75f)),.85f)*(1-.25f*v):sqrtf(max(0.f,1-(2*v-1)*(2*v-1)));return o+d*(v*L)+x*(u*W*w)+n*(fold*W*u*u*w-bend*L*v*v);});}
static void ball(V o,F r,V ax,F st,Mat m){if(r<.004f)return;ax=norm(ax);V x=norm(cross(ax,V{.3f,.1f,1})),y=cross(ax,x);
  emit(m,1,8,6,[&](F u,F v){F a=v*PI,s=sinf(a);return o+ax*(-cosf(a)*r*st)+x*(cosf(u*PI)*s*r)+y*(sinf(u*PI)*s*r);});}

struct Pal{V base,mid,tip;};
static void flower(int type,Fr fr,F size,F o,Pal c,int seed,int q,F cell,F tm){
  if(o<=0.002f)return; int n=type==0?36:type==1?58:type==3?11:6;
  if(type==5){Fr g=fr;F S=mixf(.1f,1,o);for(int i=0;i<64;i++){F z=1-(i+.5f)/64*1.15f,rr=sqrtf(max(0.f,1-z*z)),a=i*2.39996f;V d={cosf(a)*rr,z,sinf(a)*rr};V N=norm(g.x*d.x+g.y*d.y+g.z*d.z);V c0=g.w(d*(.74f*S)+V{0,.12f,0});Fr q=frame(c0,N,a*3,1);F r1=h1(seed*50+i);F fs=S*size*(.9f+.25f*r1);
      for(int k=0;k<4;k++){F b=k*PI/2;V e=q.x*cosf(b)+q.z*sinf(b);Mat m={c.base,mix(c.mid,c.tip,r1),mix(c.tip,V{1,1,1},.4f),.05f,1,1,1,.12f,.4f,1,6,i+k,.5f};leaf(c0,e+N*.22f,N,.27f*fs,.125f*fs,1,1,m,.25f,.15f,5,5);}
      Mat y={{1.f,.6f,.2f},{1.f,.75f,.35f},{1,.9f,.6f},.05f,.1f,.1f,1,.3f,0,1,5,0,.25f};ball(c0+N*(.02f*size),.022f*fs,N,1,y);}
    return;} F grow=ss(0,.45f,o)*.8f+.2f*o+.0f; 
  Fr g=fr; F S=mixf(.12f,1,grow); g.x=g.x*S;g.y=g.y*S;g.z=g.z*S;
  for(int i=0;i<n;i++){
    F f=(F)i/(n-1); uint32_t k=seed*977+i*13; F r1=h1(k),r2=h1(k+1),r3=h1(k+2);
    F op=cl(o*1.35f-.35f*(1-f)); op=op*op*(3-2*op);
    F L,phi,W,r0,curl,cup,ruf,dip,ph0;
    if(type==0){L=mixf(.50f,1.02f,powf(f,.8f));phi=mixf(-.10f,1.22f,powf(f,1.25f));W=mixf(1.55f,.80f,powf(f,.7f));r0=.015f+.10f*f;curl=mixf(.25f,1.05f,f);cup=.85f;ruf=.012f+.03f*f;dip=.03f;ph0=-.12f+.16f*f;}
    else if(type==1){L=mixf(.46f,1.03f,powf(f,.9f))*(.9f+.2f*r1);phi=mixf(-.22f,1.0f,powf(f,1.35f))+(r2-.5f)*.13f;W=mixf(1.15f,.86f,f)*(.9f+.2f*r3);r0=.02f+.15f*f;curl=mixf(.05f,.50f,f*f);cup=1.35f;ruf=mixf(.030f,.034f,f);dip=.07f;ph0=-.30f+.25f*f;}
    else if(type==3){L=(i%2?.98f:.88f);phi=i%2?1.12f:.86f;W=.60f;r0=.09f;curl=-.35f;cup=.45f;ruf=.03f;dip=.03f;ph0=.0f;}
    else if(type==4){L=1.28f;phi=i%2?.62f:.50f;W=.5f;r0=.03f;curl=1.75f;cup=-.30f;ruf=.03f;dip=0;ph0=.02f;}
    else {L=mixf(.34f,.90f,powf(f,.75f));phi=mixf(-.30f,.80f,powf(f,1.5f));W=mixf(1.5f,.95f,f);r0=.01f+.16f*f;curl=mixf(-.25f,.45f,f*f);cup=1.45f;ruf=.006f;dip=.0f;ph0=-.35f+.25f*f;}
    F a0=mixf(ph0,phi,op); a0+=.012f*sinf(tm*1.3f+i*.7f)*f; F cu=curl*op; 
    F th=type==3?i*2*PI/5.5f+(r1-.5f)*.15f:type==4?i*PI/3:i*2.39996f+(r1-.5f)*.25f;
    int nv=q?26:14,nu=q?44:20; vector<F> R(nv+1),H(nv+1);F rr=r0,hh=0;F ds=L/nv;
    for(int j=0;j<=nv;j++){R[j]=rr;H[j]=hh;F v=(j+.5f)/nv;F a=a0+cup*(1-v)*(1-v)*mixf(.35f,1,op)-cup*.12f+cu*ss(.62f,1.05f,v);rr+=sinf(a)*ds;hh+=cosf(a)*ds;}
    Mat m; F lt=powf(f,.8f); m.base=c.base;m.tip=mix(c.mid,c.tip,lt*.85f+.15f*r2);m.edge=mix(m.tip,V{1,.90f,.72f},.35f);
    m.cell=cell/size;m.len=L;m.wid=2*W*(r0+L*.62f);m.lg=1;m.spec=.10f;m.trans=.45f;m.ao=1;m.kind=0;m.seed=k;m.glow=type==3||type==4?.45f:mixf(1.2f,.55f,f);
    m.cell*=1;
    emit(m,1,nu,nv,[&](F u,F v){
      F au=fabsf(u); F sh=1-.30f*powf(au,3.2f)-dip*expf(-u*u*30)-(type==1?.022f*sinf(u*8+r2*6)*1.f:0); F x=v*sh*nv;int j=min((int)x,nv-1);F t=x-j;
      F r=mixf(R[j],R[j+1],t),h=mixf(H[j],H[j+1],t); F ww=W*(1-.10f*ss(.7f,1,v));
      r+=.045f*u*L*v; r=max(r,.004f);
      F e=au*au*au*v*v; h-=e*.16f*op*f; r+=e*.05f*f;
      F w=ruf*v*v*v*(sinf(u*(type==1?8:5)+r1*6.28f)+.5f*sinf(u*13+r3*6)); h+=w; r+=w*.6f;
      if(type==4){F hw=(.27f*powf(sinf(PI*powf(cl(v,.02f,.999f),.72f)),.85f)+.02f*(1-v))*(i%2?1.f:.82f)*L;j=min((int)(v*nv),nv-1);t=v*nv-j;r=mixf(R[j],R[j+1],t);h=mixf(H[j],H[j+1],t)+.10f*u*u*hw/.27f-.02f*(1-au)+w*au;return g.w(V{cosf(th)*r-sinf(th)*u*hw,h,sinf(th)*r+cosf(th)*u*hw});}
      F T=th+u*ww; return g.w(V{cosf(T)*r,h,sinf(T)*r});});
  }
  Mat gd={{.7f,.35f,.08f},{1.f,.70f,.28f},{1,.88f,.55f},.05f,.1f,.1f,1,.4f,0,1,5,0,.30f};
  if(type==3){Mat dk={{.01f,.01f,.05f},{.05f,.05f,.16f},{.3f,.3f,.5f},.05f,.2f,.2f,1,.5f,0,1,2,0,0};ball(g.w(V{0,.13f,0}),.15f*S*size,g.y,.75f,dk);for(int i=0;i<44;i++){F a=i*2.39996f,q=.21f+.13f*h1(i+seed);ball(g.w(V{cosf(a)*q,.17f+.06f*h1(i*3),sinf(a)*q}),.019f*S*size,g.y,1.3f,gd);}}
  if(type==4)for(int i=0;i<6;i++){F a=i*PI/3+.5f,q=.23f;V e=g.w(V{cosf(a)*q*o,.80f,sinf(a)*q*o});tube(g.w(V{0,.1f,0}),g.w(V{0,.5f,0}),e,.010f*size,.008f*size,gd,1,6,5);V dd=norm(g.x*(-sinf(a))+g.z*cosf(a));ball(e,.026f*size*S,dd,2.4f,gd);}
  // calyx leaves
  for(int i=0;i<5;i++){F th=i*1.2566f+seed;Mat m={{.03f,.10f,.05f},{.16f,.36f,.18f},{.3f,.5f,.3f},cell/size,.55f,.25f,.8f,.1f,.2f,.6f,1,i+seed,0};
    emit(m,1,6,8,[&](F u,F v){F r=.05f+v*.6f*mixf(.35f,1,o),h=-.10f+v*.25f*(1-o)-.12f*v*v*o;F w=.2f*sinf(PI*powf(v,.7f))*(1-v*.3f);V d={cosf(th),0,sinf(th)},e={-sinf(th),0,cosf(th)};V p=d*r+e*(u*w);p.y=h+.05f*u*u;return g.w(p);});}
}
struct Head{F x,y,s;int type,pal;F t;};
static const Pal PL[]={ {{1.f,.38f,.08f},{1.f,.60f,.27f},{1.f,.82f,.56f}}, // moon ivory
 {{.06f,.06f,.40f},{.20f,.28f,.86f},{.44f,.55f,1.f}},  // periwinkle
 {{.75f,.16f,.13f},{.98f,.37f,.32f},{1.f,.62f,.51f}},   // champagne blush
 {{.01f,.02f,.18f},{.04f,.11f,.56f},{.13f,.27f,.86f}}, // sapphire
 {{.24f,.07f,.46f},{.48f,.25f,.84f},{.70f,.49f,.98f}},  // lilac
 {{.80f,.70f,.62f},{.92f,.92f,1.f},{1.f,1.f,1.f}}};    // white
static const Head HD[]={ {0.0f,.25f,1.10f,0,0,-9},
 {-1.40f,.66f,.96f,1,1,6.25f},{1.42f,.52f,.94f,1,2,6.5625f},{-.70f,1.58f,.80f,3,3,6.875f},{.84f,-.62f,.78f,3,5,7.1875f},
 {-1.98f,-.28f,.66f,0,2,7.5f},{1.98f,-.38f,.66f,0,3,7.8125f},{.0f,2.22f,.66f,1,4,8.125f},
 {.78f,1.62f,.86f,4,5,10.f},{-.82f,-.66f,.80f,5,1,10.3125f},{-1.72f,1.62f,.80f,4,5,10.625f},{1.76f,1.42f,.72f,5,4,10.9375f} };
static V headpos(F x,F y){F r=x*x/5.6f+(y-.5f)*(y-.5f)/4.6f;return{x,y,1.55f*sqrtf(max(.02f,1-r))-.1f+(y<-.5f?.62f:0)};}
static const V TIE={0,-3.05f,0},FOC={0,-1.7f,-.55f};
static F back(F x){x=cl(x);F c=1.25f;F y=x-1;return 1+(c+1)*y*y*y+c*y*y;}
static F eo(F x){x=cl(x);return 1-(1-x)*(1-x)*(1-x);}

static void build(F t){
  ps.clear();vs.clear();ti.clear();tp.clear();
  V GD={.012f,.07f,.08f},GL={.10f,.33f,.30f},GE={.55f,.72f,.55f};
  Mat stem={GD,GL,GE,.05f,4,.35f,.7f,.12f,.1f,.7f,1,3,0};
  for(int i=0;i<12;i++){const Head&h=HD[i];V p=headpos(h.x,h.y);V ax=norm(norm(p-FOC)+V{0,.12f,.55f});if(i==0)p=p+ax*.22f;F sway=.018f*sinf(t*1.1f+i*1.7f);p=p+V{sway,sway*.5f,0};
    F o=i==0?mixf(.42f,1,eo((t+.2f)/3.4f)):back((t-h.t)/1.7f);gS=9; if(i&&t<h.t)o=0;
    F rs=i==0?ss(2.6f,4.2f,t):ss(h.t-1.1f,h.t+.1f,t);
    V a=p-ax*.12f,b=TIE+V{0,.9f,.05f}+V{p.x*.25f,0,p.z*.1f}; 
    if(i)tube(TIE+V{h.x*.07f,0,.04f*sinf(i*2.f)},b,a,.05f,.045f,stem,rs); else {Mat m=stem;tube(a,b,TIE,.055f,.06f,m,rs);}
    gS=i==0?mixf(-.02f,1.1f,ss(.85f,2.1f,t)):mixf(-.05f,1.1f,ss(h.t+.35f,h.t+1.15f,t));
    flower(h.type,frame(p,ax,i*1.3f,h.s),h.s,o,PL[h.pal],i+1,i==0,.05f,t);gS=9;
    // rose leaves around each head
    for(int k=0;k<4;k++){F r=h1(i*31+k*7),an=k*1.571f+r*1.2f+i;Fr f=frame(p-ax*(i>=8?.62f:.28f),ax,an,1);F s=back((t-(i==0?3.75f:h.t-.5f)-.1f*k)/1.f);if(t<(i==0?3.75f:h.t-.5f)+.1f*k)s=0;
      Mat m={GD,{.10f,.30f,.15f},{.32f,.55f,.34f},.05f,1,1,.8f,.22f,.25f,.55f,1,i*9+k,0};leaf(f.o+f.x*(.35f*h.s),f.x+f.y*(.10f+.3f*r),f.y,.95f*h.s+.12f,.30f*h.s+.05f,s,0,m,.35f,.18f);}
  }
  // eucalyptus
  for(int i=0;i<15;i++){F a=mixf(-1.98f,1.98f,i/14.f)+.1f*(h1(i+500)-.5f);F R=2.45f+.40f*h1(i+90);V e={sinf(a)*R*1.02f,.42f+cosf(a)*R*.98f,-.5f+.5f*(h1(i+40)-.5f)};if(fabsf(a)>1.5f)e.z+=.5f;V b=TIE+V{sinf(a)*.35f,1.7f,-.1f};
    F st=3.75f+.07f*fabsf(i-7.f);F rv=ss(st,st+1.6f,t);F sw=.03f*sinf(t*.9f+i);e.x+=sw;
    Mat m=stem;m.tip={.24f,.36f,.26f};tube(TIE,b,e,.035f,.014f,m,rv,18,6);
    for(int k=0;k<12;k++){F v=.52f+.48f*k/11.f;V p=bez(TIE,b,e,v),d=norm(bez(TIE,b,e,v+.01f)-bez(TIE,b,e,v-.01f));F sd=k&1?1:-1;V sx=norm(cross(d,V{0,.2f,1}));
      F s=back((rv-v+.12f)/.2f);if(rv<v-.12f)s=0;F sz=mixf(.25f,.125f,(F)k/11);Mat q={{.02f,.12f,.13f},{.09f,.33f,.32f},{.85f,.78f,.50f},.045f,1,1,.8f,.25f,.3f,.8f,1,i*20+k,0};
      leaf(p,sx*sd+d*.55f+V{0,0,.35f*(h1(i*20+k)-.3f)},V{.1f*sd,.25f,1},sz*2.f,sz*.92f,s,1,q,.25f,.12f);}}
  // lavender
  for(int i=0;i<9;i++){F a=mixf(-1.25f,1.25f,i/8.f)+.12f*(h1(i+700)-.5f);F R=2.58f+.30f*h1(i+710);V e={sinf(a)*R*1.05f,.42f+cosf(a)*R,.05f};V b=TIE+V{sinf(a)*.4f,1.9f,0};F st=4.6f+.12f*i;F rv=eo((t-st)/1.2f);e.x+=.04f*sinf(t*1.2f+i*2);
    if(rv<=0)continue;Mat m=stem;e=mix(b,e,.6f+.4f*rv);tube(TIE,b,e,.025f,.014f,m,rv,14,5);
    for(int k=0;k<30;k++){F v=.79f+.215f*k/29.f;V p=bez(TIE,b,e,v),d=norm(bez(TIE,b,e,v+.01f)-bez(TIE,b,e,v-.01f));V x=norm(cross(d,V{0,0,1})),y=cross(d,x);F an=k*2.4f;V sdv=x*cosf(an)+y*sinf(an);F s=cl((rv-.5f)*3-k*.02f);F r=mixf(.058f,.028f,(F)k/29);
      Mat q={{.10f,.05f,.22f},{.46f,.32f,.80f},{.74f,.62f,.98f},.045f,.15f,.2f,.7f,.1f,.3f,.9f,2,k,.0f};ball(p+sdv*(r*1.0f),r*s,sdv*.7f+d,1.5f,q);}}
  // baby's breath
  for(int i=0;i<80;i++){F x,y;x=-2.45f+4.9f*h1(i*3+900);y=-.75f+3.5f*h1(i*3+901);F rr=x*x/6.3f+(y-.5f)*(y-.5f)/5.6f;if(rr>1){F s=1/sqrtf(rr);x*=s;y=.5f+(y-.5f)*s;rr=1;}
    V c={x,y,1.75f*sqrtf(max(0.f,1-rr*.95f))+.05f};F st=13.6f+1.5f*h1(i+77);V dn=norm(c-FOC);bool near=false;for(auto&h:HD){V p=headpos(h.x,h.y);F dd=sqrtf((p.x-c.x)*(p.x-c.x)+(p.y-c.y)*(p.y-c.y));if(dd<h.s*(&h==HD?1.22f:.98f))near=true;}if(near)continue;
    Fr f=frame(c,dn,i,1);for(int k=0;k<9;k++){F an=k*2.4f,r=.045f*sqrtf((F)k)*2.6f;V p=f.w(V{cosf(an)*r,.10f+.16f*h1(i*9+k)-r*.3f,sinf(an)*r});F s=back((t-st-k*.05f)/.5f);if(t<st+k*.05f)continue;
      Mat q={{1.f,.7f,.4f},{1.f,.86f,.6f},{1,.92f,.72f},.05f,.12f,.2f,.5f,0,.4f,1,5,k,.35f+gGlow*(.9f+.6f*sinf(t*3+i*2+k))};ball(p,(.028f+.018f*h1(i*9+k+3))*s,dn,.8f,q);Mat m=stem;m.tip={.3f,.45f,.3f};tube(c-dn*.45f,c-dn*.1f,p,.008f,.006f,m,s,3,3);}}
  // paper: 3 layers
  F pr=0;
  for(int l=0;l<3;l++){F rv=eo((t-12.5f-.22f*l)/1.6f);Mat m={{.02f,.04f,.16f},l==1?V{.34f,.42f,.86f}:V{.07f,.13f,.42f},{1.f,.74f,.36f},.062f,3.7f,7.f,.75f,.10f,.35f,1,3,l*50,0};
    F spin=l==0?0:l==1?.45f:-.25f;
    emit(m,rv,150,34,[&](F u,F v){F th=u*PI*1.02f; // th=0 is back
      F fr=ss(.35f,1.f,fabsf(u)); // 1 at the front
      F top=mixf(4.1f,1.92f+.22f*l,fr); F pk=fabsf(fmodf(th*1.45f+spin+20,1.f)-.5f)*2; top+=.42f*(pk-.4f)*(l==1?1.15f:.8f);
      F h=v*top; F q=h/3.0f; F rad=.30f+1.92f*powf(cl(q,0,1.6f),.80f)*(1-.12f*cl(q)); rad+=.22f*ss(1.7f,3.6f,h); rad-=l*(.02f+.085f*ss(.1f,1.6f,h));
      F pl=sinf(th*19)*.028f*(1-.16f*h)+sinf(th*7+h)*.012f*h; rad*=1+pl;
      return TIE+V{sinf(th)*rad*1.02f,h,-cosf(th)*rad*.92f};});
    // skirt below tie
    emit(m,rv,110,12,[&](F u,F v){F th=u*PI;F pk=fabsf(fmodf(th*1.6f+spin+20,1.f)-.5f)*2;F h=v*(.80f+.20f*pk+.08f*l);F rad=.30f-.02f*l+.46f*powf(h,1.2f)-.05f*l*h;rad*=1+.06f*sinf(th*15);return TIE+V{sinf(th)*rad,-h,-cosf(th)*rad*.8f};});}
  // stems below
  for(int i=0;i<13;i++){F a=i*2.4f,r=.20f*sqrtf(i/12.f);V o=TIE+V{cosf(a)*r*.5f,0,sinf(a)*r*.5f};V e=TIE+V{cosf(a)*r*2.3f,-1.95f-.22f*h1(i+5),sinf(a)*r*1.6f};tube(o,mix(o,e,.5f),e,.05f,.052f,stem,eo((t-2.8f)/1.4f),10,8);}
  // ribbon (berry satin)
  Mat rb={{.42f,.19f,.03f},{.92f,.55f,.17f},{1.f,.88f,.58f},.058f,2.6f,.40f,.85f,.55f,.12f,1,4,7,0};
  F br=eo((t-13.0f)/1.5f); V K=TIE+V{0,0,.44f};
  {Mat m=rb;m.len=1.8f;m.wid=.42f;emit(m,br,8,40,[&](F u,F v){F th=v*2*PI;F r=.345f+.012f*sinf(u*7);return TIE+V{sinf(th)*r,u*.17f,cosf(th)*r*.95f};});}
  for(int s=-1;s<=1;s+=2)for(int l=0;l<2;l++){F Ln=(l?1.02f:1.46f),Hh=l?.30f:.40f,an=l?.62f:.08f;Mat m=rb;m.seed=l*9+s;m.len=2*Ln*1.15f;m.wid=.66f;F sw=.03f*sinf(t*1.4f+s+l);F ti=.62f;
    emit(m,br,12,52,[&](F u,F v){F sn=sinf(PI*v);F x=Ln*powf(sn,.85f),d=-Hh*sinf(2*PI*v)*(.5f+.5f*sn);F wd=.35f*mixf(.30f,1,powf(sn,.6f));F e=u*wd;F y=d*sinf(ti)+e*cosf(ti)*(1-0.f),z=-d*cosf(ti)*1.f+e*sinf(ti);
      y+=.02f*cosf(u*5)*sn; V p={x*cosf(an)-y*sinf(an),x*sinf(an)+y*cosf(an)-.17f*x*x*(l?.25f:1)+sw*x,z+.12f*sn+(l?-.06f:.06f)};p.x*=s;return K+p;});}
  for(int s=-1;s<=1;s+=2){Mat m=rb;m.seed=s+30;m.len=2.4f;m.wid=.42f;F tr=eo((t-13.4f)/1.4f);
    emit(m,tr,10,44,[&](F u,F v){F L=(s<0?2.25f:1.95f)*(1-.075f*(1-fabsf(u))*1.6f);F h=v*L;F sw=sinf(h*2.3f+s+t*.9f)*.09f*v;F tw=.5f*sinf(h*1.7f+s*2+t*.7f);F x=s*(.05f+.44f*powf(v,.8f))+sw;F wd=.13f+.11f*ss(0,.25f,v);return K+V{x+u*wd*cosf(tw),-h,.10f+.42f*ss(0,.8f,h)+.07f*sinf(h*2+1)+u*wd*sinf(tw)};});}
  if(br>.3f)ball(K+V{0,0,.06f},.21f*ss(.3f,1,br),V{0,1,0},1.05f,rb);
}
static vector<F> zb,sb,ub,vb;static vector<V> nb;static vector<uint16_t> pb;
// cam: az,el,dist,tx,ty,tz ; out float RGB (linear-ish) W*H at half of internal res, plus alpha; emis = letter light
extern "C" int render(F t,F*cam,F focal,int W,int H,F swell,F cyoff,F*out){
  gGlow=swell;build(t); int w=W*2,h=H*2; size_t N=(size_t)w*h; zb.assign(N,1e9f);ub.resize(N);vb.resize(N);nb.resize(N);pb.resize(N);
  F ca=cosf(cam[0]),sa=sinf(cam[0]),ce=cosf(cam[1]),se=sinf(cam[1]);V T={cam[3],cam[4],cam[5]};V fwd=V{-sa*ce,-se,-ca*ce};V C=T-fwd*cam[2];V R=norm(cross(fwd,V{0,1,0})),U=cross(R,fwd);
  F f=focal*h; V Ld=norm(R*-.46f+U*.62f+fwd*-.80f); V Lx=norm(cross(Ld,V{0,1,.1f})),Ly=cross(Lx,Ld); const int SM=2600;const F SX=SM/11.f; sb.assign(SM*SM,-1e9f);
  for(auto&v:vs){V d=v.p-C;F z=dot(d,fwd);v.s.z=z;F iz=f/max(z,.1f);v.sx=w*.5f+dot(d,R)*iz;v.sy=h*(.5f+cyoff)-dot(d,U)*iz;v.lx=SM*.5f+dot(v.p,Lx)*SX;v.ly=SM*.46f+dot(v.p,Ly)*SX;v.s.x=dot(v.p,Ld);}
  int nt=tp.size();
  for(int k=0;k<nt;k++){Vx&a=vs[ti[k*3]],&b=vs[ti[k*3+1]],&c=vs[ti[k*3+2]];F rv=ps[tp[k]].reveal;if(a.v>rv||a.v>ps[tp[k]].sol)continue;
    int x0=max(0,(int)min({a.lx,b.lx,c.lx})),x1=min(SM-1,(int)max({a.lx,b.lx,c.lx})+1),y0=max(0,(int)min({a.ly,b.ly,c.ly})),y1=min(SM-1,(int)max({a.ly,b.ly,c.ly})+1);
    F D=(b.lx-a.lx)*(c.ly-a.ly)-(c.lx-a.lx)*(b.ly-a.ly);if(fabsf(D)<1e-6f)continue;D=1/D;
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){F l1=((x-a.lx)*(c.ly-a.ly)-(c.lx-a.lx)*(y-a.ly))*D,l2=((b.lx-a.lx)*(y-a.ly)-(x-a.lx)*(b.ly-a.ly))*D;if(l1<0||l2<0||l1+l2>1)continue;F z=a.s.x+(b.s.x-a.s.x)*l1+(c.s.x-a.s.x)*l2;F&q=sb[y*SM+x];if(z>q)q=z;}}
  for(int k=0;k<nt;k++){Vx&a=vs[ti[k*3]],&b=vs[ti[k*3+1]],&c=vs[ti[k*3+2]];if(a.s.z<.3f||b.s.z<.3f||c.s.z<.3f)continue;F so=ps[tp[k]].sol;F rv=ps[tp[k]].reveal;
    int x0=max(0,(int)min({a.sx,b.sx,c.sx})),x1=min(w-1,(int)max({a.sx,b.sx,c.sx})+1),y0=max(0,(int)min({a.sy,b.sy,c.sy})),y1=min(h-1,(int)max({a.sy,b.sy,c.sy})+1);
    F D=(b.sx-a.sx)*(c.sy-a.sy)-(c.sx-a.sx)*(b.sy-a.sy);if(fabsf(D)<1e-6f)continue;D=1/D;
    F d1x=(c.sy-a.sy)*D,d1y=-(c.sx-a.sx)*D,d2x=-(b.sy-a.sy)*D,d2y=(b.sx-a.sx)*D;
    for(int y=y0;y<=y1;y++){F l1=(x0-a.sx)*d1x+(y-a.sy)*d1y,l2=(x0-a.sx)*d2x+(y-a.sy)*d2y;size_t o=(size_t)y*w+x0;for(int x=x0;x<=x1;x++,o++,l1+=d1x,l2+=d2x){if(l1<0||l2<0||l1+l2>1)continue;F l0=1-l1-l2;F z=a.s.z*l0+b.s.z*l1+c.s.z*l2;if(z>=zb[o])continue;F vv=a.v*l0+b.v*l1+c.v*l2;if(vv>rv)continue;if(vv>so){F uu=a.u*l0+b.u*l1+c.u*l2;F gu=(uu+1)*3.f,gv=vv*5.f;gu=fabsf(gu-roundf(gu));gv=fabsf(gv-roundf(gv));if(min(gu,gv)>.036f)continue;}
      zb[o]=z;ub[o]=a.u*l0+b.u*l1+c.u*l2;vb[o]=vv;nb[o]=a.n*l0+b.n*l1+c.n*l2;pb[o]=tp[k];}}}
  V Lr=norm(R*.75f+U*.35f+fwd*.62f),Lf=norm(R*.6f+U*.05f+fwd*-.8f);
  for(int Y=0;Y<H;Y++)for(int X=0;X<W;X++){V acc={0,0,0};F al=0;
    for(int s=0;s<4;s++){int x=X*2+(s&1),y=Y*2+(s>>1);size_t o=(size_t)y*w+x;F z=zb[o];if(z>1e8f)continue;al+=.25f;const P&p=ps[pb[o]];const Mat&m=p.m;F u=ub[o],v=vb[o];
      V vd=fwd+R*((x-w*.5f)/f)+U*((h*(.5f+cyoff)-y)/f);V pos=C+vd*z;V view=norm(vd*-1);V n=norm(nb[o]);if(dot(n,view)<0)n=n*-1;
      // shadow
      F lx=SM*.5f+dot(pos,Lx)*SX,ly=SM*.46f+dot(pos,Ly)*SX,lz=dot(pos,Ld);F sh=0;static const F K[12][2]={{-4.6f,-1.8f},{1.8f,-4.6f},{4.6f,1.8f},{-1.8f,4.6f},{0,0},{2.2f,2.4f},{-2.4f,2.f},{-2.3f,-2.6f},{2.6f,-2.2f},{6.f,-4.4f},{-5.6f,5.4f},{0,3.2f}};for(auto&k:K){int a=lx+k[0],b=ly+k[1];if(a<0||b<0||a>=SM||b>=SM){sh++;continue;}F d=sb[b*SM+a]-lz-.030f;sh+=1-cl(d*22);}sh/=12;
      V col;F ed,au=fabsf(u);const V GO={1.f,.66f,.26f};
      if(v>p.sol){F e=1.15f+.5f*expf(-(v-p.sol)*9);acc=acc+GO*e;continue;}
      F vg=m.kind==0?powf(v,1.05f):m.kind==1?.35f+.65f*v:m.kind==3?.25f+.75f*ss(0,.8f,v):m.kind==6?ss(0,.7f,v):.8f;col=mix(m.base,m.tip,vg);
      ed=m.kind==0?ss(.93f,1.f,v)+.5f*ss(.95f,1,au)*v:m.kind==1?ss(.88f,1,au)*.8f+(1-ss(.0f,.07f,au))*.6f:m.kind==3?ss(.972f,.98f,v):m.kind==4?ss(.84f,.90f,au)*(1-ss(.94f,.98f,au))*.8f:0;ed=cl(ed);
      // fine gold veins
      F vein=0;if(m.kind==0||m.kind==1){F nn=m.kind==0?5:3;F q=u*nn*(1+.35f*(1-v))+.10f*sinf(v*9+m.seed);F dq=fabsf(q-roundf(q))/nn*m.wid*.5f;F pw=z/f;F hw=.0045f;vein=(1-ss(hw,hw+1.6f*pw,dq))*min(1.f,hw/pw*.9f)*ss(1.02f,.35f,v)*ss(0,.12f,v);vein*=m.kind==0?.55f:.35f;}
      if(m.kind==3){F q=u*46;F dq=fabsf(q-roundf(q));vein=(1-ss(.02f,.07f,dq))*.30f*ss(.05f,.5f,v);}
      col=mix(col,m.edge,ed*(m.kind==3?1.f:.6f));col=mix(col,GO,vein);
      F nl=dot(n,Ld);F dif=cl((nl+.25f)/1.25f)*sh;F tr=cl(-nl)*.6f*m.trans+m.trans*.25f*sh;F rim=powf(1-cl(dot(n,view)),2.4f)*cl(dot(n,Lr)*.8f+.45f);F fil=cl(dot(n,Lf)*.6f+.4f);
      F ao=m.kind==0?mixf(.30f,1,powf(v,1.1f)):1;F depth=cl((pos.z+1.3f)/2.6f);if(m.kind!=0)ao*=mixf(.40f,1.f,depth);
      V lit=V{1.06f,1.09f,1.19f}*dif+V{.42f,.44f,.62f}*(fil*ao)+V{1.0f,.9f,.95f}*tr;V hv=norm(Ld+view);F hd=cl(dot(n,hv));F sp=(m.kind==4?powf(hd,22)*.75f+powf(hd,5)*.24f:powf(hd,14)*m.spec)*mixf(.25f,1,sh);
      V c=col*lit*.92f+(m.kind==4?V{1.f,.80f,.46f}:V{.9f,.92f,1.f})*sp+V{.55f,.68f,1.f}*(rim*.42f*mixf(.4f,1,ao));
      F lan=m.kind==0?powf(cl(1-v*.95f),1.7f)*1.25f+.10f:m.kind==6?.16f:m.kind==5?1.f:0; F ga=m.kind==5?m.glow:m.glow*(.42f+1.25f*gGlow);
      c=c+(m.kind==5?m.edge:mix(V{1.f,.52f,.16f},col,.35f))*(lan*ga)+GO*((vein+ed*.4f)*(m.kind==0?.22f:m.kind==3?.30f:.08f)*(1+gGlow));
      if(p.sol<1.05f)c=c+GO*(ss(.10f,0,p.sol-v)*1.0f);
      F rvb=p.reveal<.995f?ss(.05f,0,p.reveal-v):0;c=c+GO*(rvb*.9f);
      F fog=cl((z-cam[2]-1.2f)/6.5f);c=c*(1-.6f*fog);acc=acc+c;}
    F*q=out+((size_t)Y*W+X)*4;q[0]=acc.x*.25f;q[1]=acc.y*.25f;q[2]=acc.z*.25f;q[3]=al;}
  return nt;}
