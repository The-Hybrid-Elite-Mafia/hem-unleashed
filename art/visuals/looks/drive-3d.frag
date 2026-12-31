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
// Night Drive 3D: low, wide and wet. A black glass wedge running for the sun with the whole city sliding over its paint.
float tm,mt,bob;vec3 cA,cB,cC;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float cy(vec2 q,float h,float r,float hh){vec2 d=vec2(length(q)-r,abs(h)-hh);return min(max(d.x,d.y),0.)+length(max(d,0.));}
float sm(float a,float b,float k){float h=max(k-abs(a-b),0.)/k;return max(a,b)+h*h*k*.25;}
float pl(vec2 p,vec2 a,vec2 n){return dot(p-a,normalize(n));}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
// 1 paint 2 glass 3 rubber 4 rim 5 black trim 6 tail light 7 chrome 8 under glow. The nose points to +z
float car(vec3 p){
 float b0=bx(p-vec3(0.,.62,0.),vec3(1.15,.75,2.45),0.);if(b0>.5)return b0;
 float d=1e3;vec3 a=vec3(abs(p.x),p.y-bob,p.z);vec2 s=vec2(p.z,a.y);
 // lower body: a wedge with crisp shoulders
 float body=bx(a-vec3(0.,.52,0.),vec3(1.0-.05*smoothstep(1.,2.3,p.z),.36,2.22),.07);
 body=sm(body,pl(s,vec2(.9,.80),vec2(.20,1.)),.05);body=sm(body,pl(s,vec2(-2.1,.80),vec2(-1.,.32)),.05);body=sm(body,pl(vec2(a.x,a.y),vec2(1.0,.60),vec2(1.,.55)),.05);body=sm(body,pl(vec2(a.x,a.y),vec2(.99,.36),vec2(1.,-.5)),.05);
 // side scoop and door cut
 float sc=bx(a-vec3(1.02,.60,-.72),vec3(.10,.10,.50),.05);body=max(body,-sc);body+=.010*smoothstep(.014,.0,min(abs(p.z-.55),abs(p.z+.30)))*step(.8,a.x)*step(.3,a.y);
 // wheel arches
 float zw=p.z<0.?-1.32:1.36;float ar=length(vec2(p.z-zw,a.y-.36))-.43;body=max(body,-max(ar,.62-a.x));float lip=max(abs(ar)-.022,abs(a.x-.97)-.045);U(d,body,1.);U(d,lip,1.);
 // cabin
 float cb=bx(a-vec3(0.,.98,-.35),vec3(.80,.30,1.35),.06);cb=sm(cb,pl(s,vec2(.35,1.10),vec2(.62,1.)),.05);cb=sm(cb,pl(s,vec2(-.75,1.16),vec2(-.30,1.)),.05);cb=sm(cb,pl(vec2(a.x,a.y),vec2(.66,1.05),vec2(1.,.52)),.05);cb=max(cb,a.y-1.17);U(d,cb,2.);
 float rf=max(max(cb-.012,abs(p.z+.28)-.42),1.145-a.y);U(d,rf,1.);U(d,max(cb-.014,min(abs(p.z+.72)-.045,abs(a.x-.70+.5*(a.y-.85))-.018)),1.);
 // louvres over the engine
 for(int i=0;i<4;i++){float f=float(i);U(d,bx(vec3(p.x,a.y-(1.045-.066*f),p.z+1.00+.24*f),vec3(.56,.014,.10),.012),5.);}
 // wing
 U(d,bx(a-vec3(0.,1.20,-2.0),vec3(.98,.022,.20),.02),1.);U(d,bx(a-vec3(.72,1.02,-1.98),vec3(.022,.20,.10),.015),5.);U(d,bx(a-vec3(.985,1.16,-2.0),vec3(.018,.10,.24),.015),1.);
 // tail: dark panel, light bar, diffuser, pipes
 U(d,bx(a-vec3(0.,.66,-2.17),vec3(.90,.115,.04),.03),5.);U(d,bx(a-vec3(.50,.67,-2.21),vec3(.37,.055,.02),.02),6.);U(d,bx(vec3(a.x,a.y-.26,p.z+2.12),vec3(.86,.08,.12),.02)+.03*smoothstep(.3,.42,abs(fract(p.x*4.)-.5)),5.);
 U(d,max(cy(a.xy-vec2(.36,.36),p.z+2.18,.085,.12),-cy(a.xy-vec2(.36,.36),p.z+2.3,.066,.12)),7.);
 // mirrors
 U(d,bx(a-vec3(1.0,.96,.52),vec3(.12,.06,.05),.04),1.);
 // wheels
 {vec3 q=vec3(a.x-.90,p.y-.36,p.z-zw);float r=length(q.yz);float ty=max(cy(q.yz,q.x,.35,.135)-.02,-cy(q.yz,q.x-.16,.245,.125));U(d,ty,3.);float rm=max(cy(q.yz,q.x-.06,.262,.105),-cy(q.yz,q.x-.20,.225,.15));U(d,rm,4.);float an=atan(q.y,q.z)-tm*14.,g=6.2831853/5.;float aa=mod(an+.5*g,g)-.5*g;vec2 h=r*vec2(cos(aa),sin(aa));U(d,max(bx(vec3(h.x-.12,h.y,q.x-.115),vec3(.13,.032+.02*h.x,.02),.015),r-.25),4.);}
 return d;}
float bldg(float id,float sd,out float lit){float h=h2(vec2(id,sd));lit=h2(vec2(sd,id+3.));return .12+.55*h*h;}
// everything that gets mirrored: striped sun, sky, towers with lit windows, and the lights over the road
vec3 env(vec3 o,vec3 d,float bl){
 float y=d.y;vec3 c=mix(mix(cA,cC,.35)*.85,mix(cC*.22,vec3(.012,.008,.05),smoothstep(.10,.7,y)),smoothstep(-.02,.30,y));
 vec3 S=normalize(vec3(.0,.17,1.));vec2 q=vec2(d.x/max(d.z,.01),y/max(d.z,.01))-vec2(0.,.17);if(d.z>0.){float r=length(q);float cut=smoothstep(.0,.012+bl*.2,abs(fract((q.y)*17.-tm*.12)-.5)-.5*clamp(.62-(q.y+.27)*1.55,0.,.95)+.0);float sun=smoothstep(.27+bl*.1,.262-bl*.1,r)*mix(1.,cut,step(q.y,.12));c=mix(c,mix(vec3(1.,.16,.42)*.9+cA*.2,vec3(1.,.86,.36),smoothstep(-.22,.24,q.y))*1.35,sun*.97);c+=cA*exp(-max(r-.26,0.)*5.)*.42;}
 // towers
 float az=atan(d.x,abs(d.z)+1e-4);float sl=tan(clamp(az,-1.5,1.5));for(int k=0;k<2;k++){float f=float(k);float u=sl*(9.-3.*f)+sign(d.z)*7.+f*5.;float id=floor(u),l;float h=bldg(id,f+sign(d.z)*3.,l)*(.40+.40*f);h*=smoothstep(.06,.55+.2*f,abs(sl))*1.0+.0;float el=y/max(length(d.xz),.05);float b=smoothstep(h+.004+bl*.05,h-.004-bl*.05,el)*step(-.02,el);vec3 w=vec3(.010,.009,.028)+cC*.03*f;vec2 g=vec2(fract(u)*7.,el*60.);vec2 gi=floor(g);float on=step(.52,h2(gi+id*13.+f*7.));vec2 gf=abs(fract(g)-.5);float lv=band(.006+.16*h2(vec2(id,f)));w+=mix(hue(l*2.+tm*.02),vec3(1.,.75,.4),.35)*on*smoothstep(.40,.30,max(gf.x,gf.y))*(.18+.9*lv)*(1.-bl*2.);float top=smoothstep(.012,.0,abs(el-h+.006))*(1.-bl*2.);w+=hue(l*3.+.3)*top*(.4+lv);c=mix(c,w,b);}
 if(y<0.)c=mix(c,vec3(.010,.010,.02)+cA*.05,smoothstep(0.,-.08,y));
 if(y>.03){float t=(5.2-o.y)/y;vec2 p=o.xz+d.xz*t;float z=p.y+tm*17.;float id=floor(z/9.);float f=abs(fract(z/9.)-.5)*9.;float w=.07+bl*1.1+t*.005;float bar=smoothstep(w+.08,w*.2,abs(f-4.5))*smoothstep(4.2+bl*2.,3.9,abs(p.x));vec3 k=hue(id*.21+tm*.02);c+=mix(k,k*k,.4)*bar*(.35+1.5*band(.01+.05*mod(id+60.,6.)))*exp(-t*.03)*(1.9/(1.+bl*3.));}
 return c;}
vec3 N(vec3 p){vec2 e=vec2(.0018,-.0018);float m=mt;vec3 n=normalize(e.xyy*car(p+e.xyy)+e.yyx*car(p+e.yyx)+e.yxy*car(p+e.yxy)+e.xxx*car(p+e.xxx));mt=m;return n;}
vec3 shade(vec3 p,vec3 rd,float cheap){
 vec3 n=N(p);float m=mt;vec3 a=vec3(abs(p.x),p.y-bob,p.z);float ao=1.;if(cheap<.5)ao=.3+.7*clamp(car(p+n*.16)/.16,0.,1.);
 if(m<2.5)n=normalize(n+vec3(p.x*.10,(a.y-.62)*.35,p.z*.05)*(1.-abs(n.y)*.7));
 float fr=pow(1.-clamp(dot(n,-rd),0.,1.),5.);vec3 r=reflect(rd,n);vec3 key=normalize(vec3(-.35,.8,-.5));float df=max(dot(n,key),0.),bk=max(n.z,0.);float up=.5+.5*n.y;vec3 amb=(cC*.16*up+cA*.30*bk+.03)*ao;vec3 e=env(p,r,.02);vec3 c;
 if(r.y<.05)e+=cB*smoothstep(.05,-.5,r.y)*.22*(.3+H_b);
 if(m<1.5){float fl=h2(floor(p.xz*230.)+floor(p.y*230.)*3.);vec3 pc=mix(cB*cB,cC*cC,clamp(1.2-1.5*max(dot(n,-rd),0.),0.,1.))*.72;c=pc*(amb*1.6+df*.34*ao)+(pc+.05)*pow(fl,18.)*.10*df;float sb=smoothstep(.30,.36,r.y)*smoothstep(.62,.50,r.y)*smoothstep(1.,.6,abs(r.x*.7+.1))+.7*smoothstep(.80,.84,r.y)*smoothstep(.98,.93,r.y);e+=mix(vec3(1.),cA,.25)*sb*.85+cA*exp(-abs(r.y-.03)*14.)*.35;c+=e*(.46+.54*fr)*(.4+.6*ao)*mix(vec3(1.),pc*1.6+.35,.35);c+=vec3(1.)*pow(max(dot(r,key),0.),240.)*1.8;}
 else if(m<2.5){e+=vec3(1.)*smoothstep(.45,.52,r.y)*smoothstep(.75,.62,r.y)*.35;c=vec3(.004,.004,.008)+e*(.26+.74*fr);}
 else if(m<3.5)c=vec3(.012)*(1.+2.*df)+amb*.05+e*.03;
 else if(m<4.5||m>6.5&&m<7.5){vec3 n2_=normalize(n+vec3(0.,(p.y-.36)*2.2+.2,0.));c=env(p,reflect(rd,n2_),.10)*1.25*ao+vec3(.55,.57,.62)*(.10+.75*df+.25*bk)*ao+vec3(.9)*pow(max(dot(r,key),0.),30.)*.6;}
 else if(m<5.5)c=vec3(.010)+amb*.10+e*(.05+.4*fr)*ao;
 else{float i=floor((p.x+.9)/1.8*24.),l=band(.006+.012*abs(i-11.5));float g=smoothstep(.06,.16,abs(fract((p.x+.9)/1.8*24.)-.5)*-1.+.5);c=vec3(1.,.05,.10)*(.40+2.6*l+.8*H_k)*g+vec3(1.,.5,.4)*l*l*g+e*.10;}
 return c;}
float march(vec3 o,vec3 d,float t0,float mx,int n){float t=t0;for(int i=0;i<80;i++){if(i>=n)break;float h=car(o+d*t);if(h<.0012*t)return t;t+=h*.88;if(t>mx)break;}return -1.;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.012+.93);cB=hue(tm*.012+.62);cC=hue(tm*.012+.78);bob=.006*sin(tm*23.)*(.3+H_b)-.022*H_k;
 float an=.85*sin(tm*.19)+.25*sin(tm*.12+1.),ds=6.6+.9*sin(tm*.17);vec3 ta=vec3(.12*sin(tm*.2),.95,.1);vec3 ro=ta+vec3(sin(an)*ds,.32+.75*(.5+.5*sin(tm*.15+.5)),-cos(an)*ds);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.05*sin(tm*.3),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+2.85*f);
 float bb;{vec3 m=1./rd,k=abs(m)*vec3(1.2,.80,2.5),c0=m*(ro-vec3(0.,.66,0.));vec3 a1=-c0-k,a2=-c0+k;float x=max(max(a1.x,a1.y),a1.z),y=min(min(a2.x,a2.y),a2.z);bb=x>y||y<0.?-1.:max(x,0.);}
 float t=bb<0.?-1.:march(ro,rd,bb,14.,76);float tg=rd.y<0.?-ro.y/rd.y:1e3;vec3 col;float T;
 if(t>0.&&t<tg){T=t;col=shade(ro+rd*t,rd,0.);}
 else if(tg<160.){T=tg;vec3 p=ro+rd*tg;float z=p.z+tm*17.,lod=exp(-tg*.045);float pud=smoothstep(.38,.62,n2(vec2(p.x*.9,z*.22)));vec2 g=vec2(n2(vec2(p.x*9.,z*3.))-.5,n2(vec2(p.x*8.+9.,z*2.6))-.5)*lod;vec3 n=normalize(vec3(g.x*mix(.09,.010,pud),1.,g.y*mix(.16,.012,pud)));vec3 r=reflect(rd,n);r.y=abs(r.y)+.002;
  float road=smoothstep(4.3,4.1,abs(p.x));vec3 k=vec3(.016,.016,.024)*(.7+.6*n2(vec2(p.x*40.,z*30.)));k=mix(vec3(.010,.008,.018),k,road);
  float ln=smoothstep(.08,.05,abs(abs(p.x)-3.9)),da=smoothstep(.07,.045,abs(abs(p.x)-1.75))*smoothstep(.30,.27,abs(fract(z*.12)-.5));k+=mix(cA,vec3(1.),.35)*(ln*(.45+.7*H_l)+da*.55);
  // neon grid off the road
  if(abs(p.x)>4.2){vec2 q=abs(fract(vec2(p.x*.5,z*.25))-.5);float w=.02+.004*tg;k+=cC*(smoothstep(w,.0,q.x)+smoothstep(w,.0,q.y))*(.35+.9*H_m)*exp(-tg*.03);}
  float und=exp(-max(bx(vec3(p.x,0.,p.z),vec3(.95,.2,2.1),.1),0.)*2.6);k*=1.-.75*exp(-max(bx(vec3(p.x,0.,p.z),vec3(.9,.2,2.1),.1),0.)*7.);k+=cB*und*(.14+.75*H_b);
  float tz=-2.2-p.z;if(tz>0.)k+=vec3(1.,.08,.10)*exp(-pow(max(abs(p.x)-.7,0.),2.)*2.)*exp(-tz*.75)*(.16+.5*H_l);
  float fr=.06+.94*pow(1.-clamp(-rd.y,0.,1.),5.);vec3 rc=env(p,r,.06*(1.-pud));float dt=-1.;if(abs(p.x)<4.&&abs(p.z)<6.)dt=march(p+vec3(0.,.015,0.),r,.02,7.,34);if(dt>0.)rc=shade(p+r*dt,r,1.);
  col=k+rc*mix(.42,.85,pud)*(.42+.58*fr)*mix(.25,1.,road);col=mix(mix(cA,cC,.35)*.42,col,exp(-tg*.016));}
 else{T=1e3;col=env(ro,rd,0.);vec2 s=rd.xy/max(abs(rd.z),.2)*24.;vec2 id=floor(s);float h=h2(id);col+=step(.82,h)*smoothstep(.10,.0,length(fract(s)-.5))*(.5+.5*sin(tm*2.+h*50.))*smoothstep(.22,.5,rd.y)*.8;}
 // tail light glow, with a streak like a real lens gives
 for(int i=0;i<4;i++){float f=float(i);vec3 L=vec3((f<2.?.32:.72)*(mod(f,2.)*2.-1.),.67+bob,-2.26);vec3 q=L-ro;float b=dot(q,rd);if(b<T+.3){vec3 e=q-rd*b;float l=length(e),fc=max(dot(normalize(q),vec3(0.,0.,1.)),0.);col+=vec3(1.,.07,.12)*fc*(.0035/(l*l+.010)+.07*exp(-l*2.4)+.30*exp(-abs(dot(e,uu))*30.)*exp(-abs(dot(e,rr))*1.6))*(.45+.8*H_l+.6*H_k);}}
 // wind and rain drawn long by the speed
 for(int k=0;k<2;k++){float f=float(k);vec2 q=vec2(atan(uv.y-.05,uv.x)*(10.+7.*f),log(length(uv-vec2(0.,.05))+.02)*(1.4+.6*f)+tm*(1.7+.9*f)*(cos(an)>0.?-1.:1.));vec2 id=floor(q);float h=h2(id+f*17.);vec2 e=fract(q)-.5;col+=mix(vec3(1.),cA,.5)*step(.84,h)*smoothstep(.05,.0,abs(e.x+(h-.92)*4.))*smoothstep(.5,.1,abs(e.y))*smoothstep(.3,1.3,length(uv))*.15;}
 col*=1.15;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.12);col*=1.-.15*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
