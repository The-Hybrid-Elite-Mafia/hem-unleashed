#version 300 es
// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
precision highp float;
out vec4 fragColor;
uniform vec2 u_resolution;
uniform float u_time;
uniform float u_bass;
uniform float u_mid;
uniform float u_treble;
uniform float u_level;
uniform float u_beat;
uniform vec4 u_move;
uniform sampler2D u_audio;
uniform float K_HUE;
uniform float K_SPREAD;
uniform float K_DRIFT;
uniform float K_MIRROR;
uniform float K_TWIST;
uniform float K_SPIN;
uniform float K_ZOOM;
uniform float K_SPEED;
uniform float K_PUNCH;
uniform float K_SHAKE;
uniform float K_SHINE;
float H_t,H_b,H_m,H_h,H_l,H_k;vec4 H_at,H_out;
vec2 H_rot(vec2 p,float a){float c=cos(a),s=sin(a);return vec2(c*p.x-s*p.y,s*p.x+c*p.y);}
float H_m2(){return min(u_resolution.x,u_resolution.y);}
vec2 H_fold(vec2 p){if(K_MIRROR<.5)return p;float g=6.2831853/floor(K_MIRROR+.5),r=length(p),a=atan(p.y,p.x+1e-6)+1.5707963;a=abs(mod(a,g)-.5*g)-1.5707963+.5*g;return r*vec2(cos(a),sin(a));}
// the groove: bass pulses it, voices swirl it, drums and guitar push the spin. Never side to side
float H_A,H_S,H_Z;
void H_groove(){float g=min(K_SHAKE,2.);H_A=.07*g*sin(u_move.x*1.3);H_S=g*.14*u_move.y;H_Z=max(1.-g*(.12*u_move.z+.05*u_move.w),.5);}
vec2 H_mv(vec2 p){return H_rot(p,H_A+H_S*exp(-length(p)*.9))*H_Z;}
vec2 H_vm(vec2 p){p/=H_Z;return H_rot(p,-H_A-H_S*exp(-length(p)*.9));}
vec2 H_in(vec2 p){p=H_rot(p,K_SPIN*H_t)*K_ZOOM;return H_rot(p,K_TWIST*exp(-length(p)*.9));}
vec2 H_un(vec2 p){p=H_rot(p,-K_TWIST*exp(-length(p)*.9));return H_rot(p/K_ZOOM,-K_SPIN*H_t);}
vec3 H_hue(vec3 c,float s){float v=max(c.r,max(c.g,c.b)),n=min(c.r,min(c.g,c.b)),d=v-n;if(d<.002)return c;
 float h=v==c.r?(c.g-c.b)/d:v==c.g?2.+(c.b-c.r)/d:4.+(c.r-c.g)/d;h=mod(h/6.+s,1.);
 vec3 k=clamp(abs(fract(h+vec3(1.,.6666667,.3333333))*6.-3.)-1.,0.,1.);return n+d*k;}
float H_turn(vec2 p){return K_HUE+K_SPREAD*length(p)+K_DRIFT*H_t;}


const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Big Rig 3D: the same truck, built for real. Brushed chrome, clear coat, wet road, headlight beams in the mist, and every light on it runs on the music.
float tm,mt,bob;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float cy(vec2 q,float h,float r,float hh){return min(max(length(q)-r,abs(h)-hh),0.)+length(max(vec2(length(q)-r,abs(h)-hh),0.));}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
const vec3 HL=vec3(.80,1.10,-3.36);
// 1 paint 2 chrome 3 glass 4 rubber 5 dark steel 6 grille 7 headlight 8 amber lamp 9 gold 10 trailer side 11 brushed tank 12 rim
float truck(vec3 p){
 float d=1e3;float b0=bx(p-vec3(0.,2.15,4.2),vec3(1.5,2.4,8.2),0.);if(b0>.6)return b0;
 vec3 w=vec3(abs(p.x),p.yz);vec3 a=w;a.y-=bob;vec3 c=vec3(p.x,a.yz);
 if(p.z<2.9){
  float tp=.05*smoothstep(-1.2,-3.2,p.z);
  float hood=bx(c-vec3(0.,1.52,-2.12),vec3(.66-tp*1.6,.50-tp*.6,1.16),.16)*.95;hood=min(hood,bx(c-vec3(0.,1.98-tp*.7,-2.05),vec3(.30,.09,1.10),.08));
  hood+=.010*smoothstep(.02,.0,abs(a.y-1.55))*step(.5,a.x);U(d,hood,1.);
  float cab=bx(c-vec3(0.,2.02,-.32),vec3(.98,.92,.80),.13);cab=max(cab,dot(c-vec3(0.,2.12,-1.10),normalize(vec3(0.,.42,-1.))));cab+=.012*smoothstep(.018,.0,abs(bx(vec3(0.,a.y-1.9,p.z+.32),vec3(.1,.74,.52),.1)))*step(.9,a.x);U(d,cab,1.);
  float sl=bx(c-vec3(0.,2.28,1.38),vec3(1.02,1.24,.86),.14);sl+=.010*smoothstep(.015,.0,abs(abs(a.y-2.2)-.55))*step(.95,a.x);U(d,sl,1.);
  U(d,bx(c-vec3(0.,3.42,.55),vec3(.80,.24,.62),.22),1.);
  // glass
  float ws=max(bx(c-vec3(0.,2.46,-.86),vec3(.82,.30,.34),.06),dot(c-vec3(0.,2.12,-1.125),normalize(vec3(0.,.42,-1.))));U(d,ws,3.);U(d,bx(a-vec3(.965,2.42,-.36),vec3(.035,.28,.40),.03),3.);
  U(d,bx(c-vec3(0.,2.46,-1.0),vec3(.012,.30,.10),.01),5.);
  // visor over the glass
  vec3 v=c-vec3(0.,2.86,-1.08);v.yz=rot(-.42)*v.yz;U(d,bx(v,vec3(.90,.115,.03),.025),2.);
  // nose: chrome frame, grille, crown
  float gf=max(bx(c-vec3(0.,1.44,-3.27),vec3(.54,.60,.07),.07),-bx(c-vec3(0.,1.42,-3.34),vec3(.44,.50,.07),.04));U(d,gf,2.);
  U(d,bx(c-vec3(0.,1.42,-3.24),vec3(.45,.51,.05),.02)-.016*smoothstep(.35,.1,abs(fract(p.x*17.+.5)-.5)),6.);
  {vec3 q=c-vec3(0.,2.13,-3.02);float an=atan(q.z,q.x);float cr=max(abs(length(q.xz)-.125-.15*q.y)-.012,max(-q.y-.05,q.y-.015-.085*abs(fract(an*.7957747)*2.-1.)));U(d,cr*.7,9.);}
  // headlights: two each side in one pod
  float pod=bx(a-vec3(.83,1.10,-3.16),vec3(.30,.17,.16),.12);U(d,pod,2.);U(d,length((a-vec3(.70,1.10,-3.27))*vec3(1.,1.,1.4))-.125,7.);U(d,length((a-vec3(.96,1.10,-3.27))*vec3(1.,1.,1.4))-.125,7.);
  // bumper
  float bu=bx(vec3(p.x,a.y,p.z+3.46-.10*a.x*a.x)-vec3(0.,.56,0.),vec3(1.20,.235,.07),.06);bu=max(bu,-cy(a.xy-vec2(.62,.52),p.z+3.5,.085,.3));U(d,bu,2.);U(d,length((a-vec3(.62,.52,-3.44))*vec3(1.,1.,2.))-.075,8.);
  // fenders
  {vec2 q=vec2(p.z+2.22,a.y-.62);float f=abs(length(q)-.70)-.035;f=max(f,-q.y-.18);U(d,length(max(vec2(f,abs(a.x-1.02)-.20),0.))+min(max(f,abs(a.x-1.02)-.20),0.)-.03,1.);}
  // breathers, tanks, steps, stacks, mirrors
  U(d,cy(a.xz-vec2(1.08,-1.18),a.y-1.86,.185-.012*smoothstep(.3,.5,abs(fract(a.y*7.)-.5)),.40)-.02,2.);U(d,cy(a.xz-vec2(1.08,-1.18),a.y-2.32,.11,.08)-.02,2.);
  U(d,cy(vec2(a.x-1.02,a.y-.80),p.z-.62,.33,1.0)-.02,11.);U(d,abs(abs(p.z-.62)-.55)<.06?cy(vec2(a.x-1.02,a.y-.80),0.,.352,.5):1e3,2.);
  {float h=a.y-3.0;float r=.115+.022*smoothstep(-.6,-.7,h)*smoothstep(-1.6,-1.5,h);vec2 q=a.xz-vec2(1.17,.36);float st=cy(q,h,r,1.45);st=max(st,-(cy(q,h-1.5,.095,.3)));U(d,st,h>-.95&&h<.45?12.:2.);}
  U(d,bx(a-vec3(1.36,2.42,-1.02),vec3(.035,.27,.09),.03),2.);U(d,bx(a-vec3(1.17,2.66,-1.0),vec3(.2,.012,.012),.01),2.);
  // horns on the roof
  U(d,cy(a.xy-vec2(.52,3.04),p.z+.35,.045+.05*smoothstep(-.35,-.62,p.z+.0),.42),2.);
 }
 // lamps on the cab roof
 {float i=clamp(floor(a.x/.30+.5),0.,2.);vec3 q=a-vec3(i*.30,3.03,-.78);U(d,length(q*vec3(1.,1.3,.8))-.055,8.);}
 // frame and fifth wheel
 U(d,bx(w-vec3(.42,.78,2.4),vec3(.10,.13,5.6),.02),5.);U(d,bx(p-vec3(0.,1.0,3.4),vec3(.9,.06,.7),.03),5.);
 // trailer, ribbed
 if(p.z>1.9){float rb=.012*smoothstep(.30,.42,abs(fract(p.z*1.7)-.5));U(d,bx(p-vec3(0.,2.62,7.75),vec3(1.24-rb,1.52,4.75),.05),10.);U(d,bx(w-vec3(1.22,1.10,7.75),vec3(.05,.07,4.75),.02),2.);U(d,bx(w-vec3(1.22,4.12,7.75),vec3(.045,.05,4.75),.02),2.);
  float k=clamp(floor((p.z-3.3)/.9+.5),0.,9.);U(d,length(w-vec3(1.28,4.12,3.3+k*.9))-.05,8.);U(d,length(w-vec3(1.28,1.10,3.3+k*.9))-.045,8.);
  float j=clamp(floor(w.x/.4+.5),0.,2.);U(d,length(w-vec3(j*.4,4.16,2.98))-.05,8.);}
 // wheels
 {float z=p.z<-.6?-2.22:p.z<6.?2.95+.62*sign(p.z-2.95)*1.0:10.2+.62*sign(p.z-10.2);vec3 q=w-vec3(1.02,.54,z);float r=length(q.yz);float ty=cy(q.yz,q.x,.53,.19)-.02;ty+=.018*step(.44,r)*smoothstep(.2,.35,abs(fract(q.x*11.)-.5));U(d,ty,4.);
  float rim=cy(q.yz,q.x-.09,.335,.13);rim=max(rim,-(cy(q.yz,q.x-.28,.29,.13)));U(d,rim,12.);float an=atan(q.y,q.z)+p.z*0.-tm*9.;vec2 h=vec2(cos(an),sin(an))*r;float sg=6.2831853/8.;float aa=mod(an+.5*sg,sg)-.5*sg;h=r*vec2(cos(aa),sin(aa));U(d,length(vec3(h-vec2(.19,0.),q.x-.16))-.034,2.);U(d,cy(q.yz,q.x-.17,.10,.10)-.02,2.);}
 return d;}
vec3 cA,cB,cC;
// the world the chrome sees: sky, glow on the horizon, and light bars passing over the road
vec3 env(vec3 o,vec3 d,float bl){
 float y=d.y;vec3 c=mix(cC*.34+cA*.16,vec3(.010,.012,.045),smoothstep(-.02,.55,y));c+=cA*.55*exp(-abs(y)*9.)*(.45+.55*smoothstep(-1.,1.,d.z))+cB*.10*exp(-abs(y-.25)*5.);
 if(y<0.)c=mix(c,vec3(.012,.013,.02)+cC*.05,smoothstep(.0,-.10,y));
 if(y>.02){float t=(6.6-o.y)/y;vec2 q=o.xz+d.xz*t;float z=q.y-tm*13.;float id=floor(z/11.);float f=abs(fract(z/11.)-.5)*11.;float w=.10+bl*1.2+t*.006;float bar=smoothstep(w+.10,w*.2,abs(f-5.5))*smoothstep(4.3+bl*2.,3.9,abs(q.x));float lv=.45+1.5*band(.01+.05*mod(id,6.));vec3 k=hue(id*.17+tm*.02);k=mix(k,k*k,.4);c+=k*bar*lv*exp(-t*.020)*(2.2/(1.+bl*3.));
  // rails of light down both sides
  c+=cB*smoothstep(.20+bl*1.2+t*.004,.0,abs(abs(q.x)-4.4))*exp(-t*.028)*(.5+.8*H_l)*(1./(1.+bl*2.5));}
 return c;}
// what polished metal sees: the same night, plus the hard bright line and dark road that make chrome look like chrome
vec3 shine(vec3 o,vec3 d,float bl){float y=d.y;vec3 c=env(o,d,bl);float s=.03+bl*.5;
 c+=mix(vec3(.80,.90,1.),cB,.25)*smoothstep(-s*.3,s,y-.03)*(1.05*exp(-max(y,0.)*3.4)+.10)*(.72+.28*sin(atan(d.x,d.z)*3.+1.));c*=mix(.16,1.,smoothstep(-s,s*.4,y+.015));c+=(cA*.10+.05)*smoothstep(-.12,-.75,y);
 c+=vec3(1.,.97,.92)*smoothstep(.22+bl,.0,length(vec2(d.x*.9+.35,d.y-.62)))*.8/(1.+bl*3.);return c;}
vec3 N(vec3 p){vec2 e=vec2(.0022,-.0022);float m=mt;vec3 n=normalize(e.xyy*truck(p+e.xyy)+e.yyx*truck(p+e.yyx)+e.yxy*truck(p+e.yxy)+e.xxx*truck(p+e.xxx));mt=m;return n;}
float lampId(vec3 p){return floor(p.z*1.11+p.x*3.3+p.y*2.);}
vec3 shade(vec3 p,vec3 rd,float cheap){
 vec3 n=N(p);float m=mt;vec3 a=vec3(abs(p.x),p.y-bob,p.z);
 // nothing on a truck is dead flat: a little crown in every panel rolls the reflection over it
 if(m<1.5)n=normalize(n+vec3(0.,(a.y-(a.z>.5?2.3:1.75))*.22,0.)*(1.-abs(n.y)));else if(m<2.5&&n.z<-.5)n=normalize(n+vec3(p.x*.22,a.y<.9?(a.y-.56)*3.2:a.y>2.7?(a.y-2.86)*4.:(a.y-1.44)*.7,0.));else if(m>11.5&&a.y<1.3&&abs(n.x)>.6)n=normalize(n+vec3(0.,(p.y-.54)*2.6+.22,.35*sin(atan(p.y-.54,p.z)*4.)));float ao=1.;if(cheap<.5){float o=0.;for(int i=1;i<4;i++){float h=.09*float(i);o+=(h-truck(p+n*h))/float(i);}ao=clamp(1.-2.2*o,.15,1.);}
 float fr=pow(1.-clamp(dot(n,-rd),0.,1.),5.);vec3 r=reflect(rd,n);float up=.5+.5*n.y;vec3 amb=(mix(cC*.20,cB*.35+.10,up)+cA*.22*max(-n.z,0.))*ao;
 float gr=smoothstep(.0,.25,r.y+.12);float so=mix(.35,1.,ao);vec3 c;
 vec3 key=normalize(vec3(.5,.9,-.65));float df=max(dot(n,key),0.);
 if(m<1.5){ // clear coat over metal flake
  float fl=h2(floor(p.xz*190.)+floor(p.y*190.)*7.);vec3 pc=mix(cB,cB*cB,.65);float sd=smoothstep(.03,-.03,a.y-1.62-.10*sin(p.z*1.3+.6)*smoothstep(.0,-3.,p.z))*step(.45,a.x);pc=mix(pc,pc*.10+cA*.06,sd);
  float ln=smoothstep(.016,.004,abs(a.y-1.62-.10*sin(p.z*1.3+.6)*smoothstep(.0,-3.,p.z)))*step(.45,a.x);
  pc=pc*pc*1.15;c=pc*(amb*.75+df*.55*so)+(pc+.05)*pow(fl,12.)*1.1*pow(max(dot(n,normalize(key-rd)),0.),5.);c+=vec3(1.,.78,.35)*ln*(.5+.8*H_l);c+=shine(p,r,.03)*(.26+.72*fr)*so;c+=vec3(1.)*pow(max(dot(r,key),0.),260.)*1.6;}
 else if(m<2.5||m>8.5&&m<9.5||m>10.5){ // chrome. Brushed parts smear the reflection along the grain
  vec3 g=m>11.5?normalize(vec3(-n.z,0.,n.x)+1e-4):vec3(0.,0.,1.);float s=m>10.5?.34:.045;vec3 e;if(cheap>.5||m<10.5){e=shine(p,r,m>10.5?.35:.02);}else{e=(shine(p,normalize(r+g*s),.16)+shine(p,normalize(r-g*s),.16)+shine(p,r,.10))/3.;}
  vec3 t=m>8.5&&m<9.5?vec3(1.,.70,.24):vec3(.93,.95,1.);c=t*e*1.25*so+t*pow(max(dot(r,key),0.),m>10.5?22.:160.)*(m>10.5?.35:1.1)*so;if(m>8.5&&m<9.5)c+=t*(.20+.35*H_l);
  if(m>11.5&&a.y>1.8)c*=.55+.45*step(.38,fract(a.y*9.)*step(.0,1.));}
 else if(m<3.5){c=vec3(.006,.008,.012)+shine(p,r,.02)*(.20+.8*fr);}
 else if(m<4.5){c=vec3(.016)*(1.+2.*df)+amb*.05+env(p,r,.4)*.03;}
 else if(m<5.5){c=vec3(.03)*(amb*3.+df)+env(p,r,.3)*.05*so;}
 else if(m<6.5){ // the grille is the equalizer
  float x=(p.x+.44)/.88*15.,i=floor(x),lv=band(.006+.012*abs(i-7.)),h=(a.y-.93)/.98;float on=smoothstep(.03,-.03,h-.06-lv*.98),seg=smoothstep(.12,.2,fract(a.y*24.)),bar=smoothstep(.46,.38,abs(fract(x)-.5));vec3 k=hue(.30*h+tm*.05+.03*i);k=mix(k,k*k,.35);c=vec3(.012)+env(p,r,.2)*.12+k*on*seg*bar*(.75+1.5*h);}
 else if(m<7.5){float f=max(-n.z,0.);c=vec3(1.,.97,.90)*(1.2+1.3*f*f)*(.75+.5*H_l);}
 else if(m<8.5){float l=band(.006+.024*mod(lampId(p),9.));c=mix(vec3(1.,.45,.06),hue(tm*.03+.05*lampId(p)),.35)*(.45+2.2*l);}
 else {float u=(p.z-3.)/9.5,v=(a.y-1.1)/3.;vec3 base=vec3(.11,.115,.14);float i=floor(p.z*1.7*2.),l=band(.006+.010*mod(i,16.));float hh=(p.y-1.35)/2.5;float on=smoothstep(.03,-.03,hh-l*.95)*step(.9,abs(n.x))*smoothstep(.47,.36,abs(fract(p.z*3.4)-.5))*smoothstep(.15,.25,fract(p.y*7.))*step(0.,hh);
  c=base*(amb*1.9+df*.35)+env(p,r,.22)*(.14+.4*fr)*so+hue(.16*hh*3.+i*.02+tm*.04)*on*(.30+.8*hh);}
 return c;}
float march(vec3 o,vec3 d,float t0,float mx,int n){float t=t0;for(int i=0;i<90;i++){if(i>=n)break;float h=truck(o+d*t);if(h<.0014*t)return t;t+=h*.92;if(t>mx)break;}return -1.;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cB=hue(tm*.014);cA=hue(tm*.014+.44);cC=hue(tm*.014+.22);bob=.010*sin(tm*17.)*(.3+H_b)+.030*H_k;
 // the camera drops low and swings with the truck
 float an=.62*sin(tm*.21)+.22*sin(tm*.13+1.),hi=1.55+1.05*sin(tm*.17+.8),ds=9.0+1.2*sin(tm*.19);vec3 ta=vec3(.25*sin(tm*.23),1.86,-1.7);vec3 ro=ta+vec3(sin(an)*ds,hi-1.1,-cos(an)*ds);ro.y=max(ro.y,.38);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.05*sin(tm*.3),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+3.05*f);
 float bb;{vec3 m=1./rd,k=abs(m)*vec3(1.55,2.45,8.4),c0=m*(ro-vec3(0.,2.2,4.3));vec3 a1=-c0-k,a2=-c0+k;float x=max(max(a1.x,a1.y),a1.z),y=min(min(a2.x,a2.y),a2.z);bb=x>y||y<0.?-1.:max(x,0.);}
 float t=bb<0.?-1.:march(ro,rd,bb,34.,84);float tg=rd.y<0.?-ro.y/rd.y:1e3;vec3 col;float T;
 if(t>0.&&t<tg){T=t;col=shade(ro+rd*t,rd,0.);}
 else if(tg<140.){ // wet road
  T=tg;vec3 p=ro+rd*tg;float z=p.z-tm*13.;float lod=exp(-tg*.035);float w1=n2(vec2(p.x*1.1,z*.35)),pud=smoothstep(.42,.66,w1);vec2 g=vec2(n2(vec2(p.x*9.,z*4.))-.5,n2(vec2(p.x*8.+9.,z*3.5))-.5)*lod;
  float road=smoothstep(3.75,3.6,abs(p.x));vec3 n=normalize(vec3(g.x*mix(.085,.012,pud),1.,g.y*mix(.13,.012,pud)));vec3 r=reflect(rd,n);r.y=abs(r.y)+.002;
  vec3 k=vec3(.020,.021,.027)*(.7+.6*n2(vec2(p.x*40.,z*40.)));k=mix(vec3(.012,.018,.016)+cC*.012*n2(vec2(p.x*2.,z)),k,road);
  float ln=smoothstep(.07,.04,abs(abs(p.x)-3.2)),da=smoothstep(.07,.04,abs(abs(p.x)-1.75))*smoothstep(.48,.44,abs(fract(z*.14)-.5)*2.);k+=vec3(.75,.72,.6)*(ln*.35+da*.4)*(1.-.5*pud);
  // light from the headlights and from under the truck
  float hx=abs(p.x)-.85,hz=-3.4-p.z;if(hz>0.){float cn=exp(-hx*hx/(.10+.055*hz*hz))*exp(-hz*.085)*smoothstep(0.,1.6,hz);k+=(k*9.+.02)*vec3(1.,.95,.85)*cn*(.9+.5*H_l);}
  float und=exp(-max(abs(p.x)-.9,0.)*2.2)*smoothstep(-4.6,-3.,p.z)*smoothstep(13.,11.,p.z);float sh=mix(1.,.10,exp(-max(bx(p-vec3(0.,0.,4.3),vec3(1.1,.4,7.7),.1),0.)*3.2));
  k*=sh;k+=cB*und*(.10+.55*H_b)*(.4+.6*n2(vec2(p.x*9.,z*4.)));
  float fr=.05+.95*pow(1.-clamp(-rd.y,0.,1.),5.);vec3 rc=env(p,r,.10*(1.-pud));float dt=-1.;if(abs(p.x)<7.&&p.z<15.&&p.z>-12.)dt=march(p+vec3(0.,.02,0.),r,.02,13.,34);if(dt>0.)rc=shade(p+r*dt,r,1.);
  col=k+rc*mix(.38,.80,pud)*(.35+.65*fr)*mix(.25,1.,road);col=mix(cC*.10+cA*.05,col,exp(-tg*.030));}
 else{T=1e3;col=env(ro,rd,0.);vec2 s=rd.xy/max(abs(rd.z),.2)*22.;vec2 id=floor(s);float h=h2(id);col+=step(.80,h)*smoothstep(.12,.0,length(fract(s)-.5))*(.5+.5*sin(tm*2.+h*50.))*smoothstep(.05,.3,rd.y)*.8;
  float mo=.045+.05*n2(vec2(rd.x*5./abs(rd.z)+3.,1.))+.02*n2(vec2(rd.x*17./abs(rd.z),4.));col=mix(col,cC*.05+vec3(.008,.008,.02),smoothstep(.003,-.003,rd.y-mo));}
 // headlight beams in the mist, and glow round every lamp
 float tl=min(T,26.);{float dt=tl/9.,s=0.,j=h2(H_at.xy+fract(tm)*61.);for(int i=0;i<9;i++){vec3 p=ro+rd*(float(i)+j)*dt;float z=-3.4-p.z;if(z>0.){float q=length(vec2(abs(p.x)-.85,p.y-1.10+z*.055));float w=.10+.15*z;s+=exp(-q*q/(w*w))/(1.+z*z*.10)*(.45+.9*n2(vec2(p.x*1.3+p.y,p.z*.8-tm*5.)))*smoothstep(0.,.5,z);}}col+=vec3(1.,.95,.86)*s*dt*.115*(.7+.5*H_l);}
 for(int i=0;i<4;i++){float f=float(i);vec3 L=vec3((f<2.?.70:.96)*(mod(f,2.)*2.-1.),1.10+bob,-3.38);vec3 q=L-ro;float b=dot(q,rd);if(b<T+.35){float e=length(q-rd*b);float fc=max(dot(normalize(q),vec3(0.,0.,1.)),0.);col+=vec3(1.,.95,.88)*fc*(.0040/(e*e+.006)+.05*exp(-e*2.6))*(.75+.6*H_l);col+=vec3(.6,.75,1.)*fc*exp(-abs(dot(q-rd*b,uu))*26.)*exp(-abs(dot(q-rd*b,rr))*1.5)*.22;}}
 for(int i=0;i<5;i++){float f=float(i)-2.;vec3 L=vec3(f*.30,3.05+bob,-.86);vec3 q=L-ro;float b=dot(q,rd);if(b<T+.3){float e=length(q-rd*b),l=band(.006+.024*mod(lampId(L),9.));col+=mix(vec3(1.,.45,.06),hue(tm*.03+.05*lampId(L)),.35)*(.0016/(e*e+.004))*(.25+1.4*l);}}
 // fire out of the stacks on the bass
 for(int i=0;i<2;i++){vec3 L=vec3(1.17*(float(i)*2.-1.),4.50+bob,.36);vec3 q=L-ro;float b=dot(q,rd);if(b<T){vec3 e=ro+rd*b-L;float y=e.y,x=dot(e,rr)-.35*max(y,0.)*(0.);if(y>-.05&&y<1.6){float nn=n2(vec2(x*7.+float(i)*9.,y*3.2-tm*8.));float w=.07+.20*y;float fl=smoothstep(w,.0,abs(x+(nn-.5)*y*.7))*smoothstep(.12+1.35*H_b,.0,y);col+=mix(vec3(1.,.82,.42),mix(vec3(1.,.28,.05),cC,.5),smoothstep(0.,.8,y))*fl*(.35+1.7*H_b);}}}
 // spray and mist flying past, stretched by the speed
 for(int k=0;k<2;k++){float f=float(k);vec2 q=vec2(atan(uv.y+.15,uv.x)*(9.+7.*f),log(length(uv-vec2(0.,-.05))+.02)*(1.5+.6*f)-tm*(1.5+.8*f));vec2 id=floor(q);float h=h2(id+f*17.);vec2 e=fract(q)-.5;col+=mix(vec3(1.),cB,.5)*step(.86,h)*smoothstep(.05,.0,abs(e.x+(h-.93)*4.))*smoothstep(.5,.1,abs(e.y))*smoothstep(.25,1.3,length(uv))*.16;}
 // film colors
 col*=1.18;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.14);col*=1.-.16*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
}

void main(){
 H_t=u_time*K_SPEED;H_b=clamp(.5+(u_bass-.5)*K_PUNCH,0.,1.);H_groove();H_m=min(u_mid+.15*min(K_SHAKE,2.)*u_move.w,1.);H_h=u_treble;H_l=u_level;H_k=clamp(u_beat*K_PUNCH,0.,1.5);
 vec2 s=(gl_FragCoord.xy-.5*u_resolution)*2./H_m2();
 vec2 p=H_in(H_fold(H_mv(s)));
 H_at=vec4(p*H_m2()*.5+.5*u_resolution,0.,1.);
 H_look();
 vec3 c=H_hue(clamp(H_out.rgb,0.,1.),H_turn(s));
 fragColor=vec4(c,1.);
}
