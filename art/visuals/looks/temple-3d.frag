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
void H_groove(){float g=min(K_SHAKE,2.);H_A=0.;H_S=g*0.*u_move.y;H_Z=max(1.-g*(.045*u_move.z),.5);}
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
// Temple 3D: a slow flight down a carved golden hall. Fire bowls burn on the beat, light falls through the roof, and the floor is black glass.
float tm,mt;vec3 cA,cB,cC,SL;vec4 gI;const float SP=2.6;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float bq(vec2 p,vec2 b){p=abs(p)-b;return length(max(p,0.))+min(max(p.x,p.y),0.);}
float tri(float x){return abs(fract(x)-.5)*2.;}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
// carving: vines, rings and beads pressed into flat stone. u in tiles, gives height 0 to 1
float carve(vec2 u){vec2 i=floor(u),f=fract(u)-.5;float h=h2(i);if(h>.5)f.x=-f.x;float r=length(f),a=atan(f.y,f.x);
 float ros=smoothstep(.05,.0,abs(r-.40)-.035)*.8;float pet=smoothstep(.02,-.06,r-.13-.17*pow(abs(cos(a*(h>.6?4.:3.))),.7));pet*=.65+.35*cos(a*(h>.6?8.:6.));float eye=smoothstep(.10,.03,r);vec2 g=abs(f)-.5;float cor=smoothstep(.16,.10,length(g));float sp=smoothstep(.03,.0,abs(length(g)-.21)-.012)*.6;return max(max(ros,pet),max(eye,max(cor,sp)));}
// 1 stone 2 gold 3 floor 4 coals 5 gem 6 dark bronze
float map(vec3 p,float fine){
 float d=p.y;mt=3.;vec3 q=p;float k=floor(p.z/SP);q.z=p.z-(k+.5)*SP;q.x=abs(p.x);float sd=step(0.,p.x);
 // side walls and roof, far enough to need no detail
 float wall=3.05-q.x;if(wall<d){d=wall;mt=1.;gI=vec4(p.z,p.y,0.,0.);if(fine>.5&&wall<.2){d-=.050*carve(vec2(p.z,p.y)*1.15);}}
 // vault: ribs and a slot of sky along the top
 {vec2 v=vec2(q.x,p.y-3.0);float r=length(v);float va=max(2.62-r,-(v.y));if(v.y>0.){float sl=.42-q.x;va=max(va,sl);if(va<d){d=va;mt=1.;gI=vec4(p.z,atan(v.y,q.x)*2.6,1.,0.);if(fine>.5&&va<.2)d-=.05*carve(vec2(p.z,atan(v.y,q.x)*2.6)*1.15);}float rib=max(abs(r-2.55)-.12,abs(abs(q.z)-SP*.5)-.10);U(d,max(rib,-v.y)-.015,2.);U(d,length(vec2(abs(q.x-.42)-.03,r-2.60+.05))-.055,2.);}}
 // columns
 {vec3 c=vec3(q.x-1.62,p.y,abs(q.z)-SP*.5);c.z=-c.z;float r=length(c.xz),y=c.y;float b0=r-.52;if(b0<.25&&y<3.35){float a=atan(c.z,c.x);float e=r-(.235-.025*y/3.)-.016*cos(a*16.)*smoothstep(.75,.85,y)*smoothstep(2.55,2.45,y);
   if(y<.80){e=min(e,(r-.285-.05*smoothstep(.25,.0,abs(y-.40)))*.9);if(fine>.5)e-=.030*carve(vec2(a*1.2732395*2.,y*3.6));}
   e=max(e,y-3.05);U(d,e*.86,1.);if(mt<1.5)gI=vec4(a*.5,y,2.,k);
   // rings, foot and the opened flower on top
   float rg=min(length(vec2(r-.29,y-.86))-.045,min(length(vec2(r-.255,y-2.42))-.040,length(vec2(r-.36,y-.12))-.075));rg=min(rg,bx(c-vec3(0.,.05,0.),vec3(.44,.055,.44),.02));
   float fl=clamp((y-2.45)/.45,0.,1.);float lf=max(abs(r-.25-.22*fl*fl-.030*cos(a*8.)*fl)-.018,abs(y-2.67)-.235)*.6;rg=min(rg,min(lf,bx(c-vec3(0.,2.98,0.),vec3(.46,.07,.46),.02)));float bd=length(vec3((fract(a*3.8197186)-.5)*.2618*.30,r-.30,y-.96))-.026;rg=min(rg,bd);U(d,rg,2.);
  }else if(b0<d&&y<3.35){d=max(b0,.12);mt=1.;}
  // arches from column to column
  vec2 z=vec2(q.z,p.y-3.02);float ar=max(abs(length(z)-1.12)-.11,abs(q.x-1.62)-.20);ar=max(ar,-z.y);U(d,ar-.02,2.);float sp=max(max(1.03-length(z),-z.y),abs(q.x-1.62)-.12);U(d,sp,1.);if(mt==1.&&sp<=d)gI=vec4(q.z,z.y,3.,k);
 }
 // fire bowls between the columns
 {vec3 c=vec3(q.x-1.02,p.y,q.z);float r=length(c.xz);if(r<.6&&p.y<1.2){float e=max(r-.035-.05*exp(-p.y*14.)-.02*exp(-pow((p.y-.36)*14.,2.)),p.y-.60);U(d,e*.9,6.);vec3 b=c-vec3(0.,.80,0.);float s=length(b*vec3(1.,1.15,1.));float bw=max(abs(s-.24)-.014,b.y);bw=min(bw,length(vec2(r-.24,b.y))-.022);U(d,bw*.85,2.);U(d,max(length(b*vec3(1.,2.4,1.))-.215-.020*n2(c.xz*34.),b.y+.02)*.5,4.);if(mt==4.)gI=vec4(k,sd,0.,0.);}}
 // the raised line down the middle with stones set in it
 {float e=bx(vec3(q.x,p.y,0.),vec3(.34,.018,.5),.012);U(d,e,2.);vec3 g=vec3(p.x,p.y-.018,mod(p.z,.65)-.325);U(d,(length(g/vec3(1.,.45,1.))-.085)*.5,5.);if(mt==5.)gI=vec4(floor(p.z/.65),0.,0.,0.);}
 return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
float fire(float k){return .30+1.15*band(.006+.012*mod(k*3.+2.,9.))+.22*n2(vec2(tm*6.,k*7.));}
vec3 FC(){return mix(vec3(1.,.42,.10),cC,.22);}
vec3 lamps(vec3 p,vec3 n){vec3 s=vec3(0.);float k0=floor(p.z/SP);for(int i=-1;i<2;i++){float k=k0+float(i);for(int j=0;j<2;j++){vec3 L=vec3(j==0?-1.02:1.02,1.05,(k+.5)*SP)-p;float d2=dot(L,L);s+=FC()*fire(k)*(.25+.75*max(dot(n,normalize(L)),0.))/(d2*1.7+.16)*.62;}}return s;}
vec3 env(vec3 d){return mix(vec3(.05,.022,.008)+cA*.02,cA*.16+vec3(.05,.045,.04),smoothstep(-.1,.9,d.y))+mix(cA,vec3(1.,.93,.8),.6)*smoothstep(.93,.985,d.y)*1.4+FC()*.22*exp(-abs(d.y-.12)*6.);}
vec3 lit(vec3 p,vec3 rd,float t,float cheap){
 map(p,1.);vec3 n=N(p,.0010+.0011*t);float m=mt;vec4 I=gI;float ao=cheap>.5?.75:.22+.78*clamp(map(p+n*.16,0.)/.16,0.,1.);float nv=clamp(dot(n,-rd),0.,1.),fr=pow(1.-nv,5.);vec3 R=reflect(rd,n),c,la=lamps(p,n)*ao;
 // daylight through the slot
 float sx=(p.x-SL.x/SL.y*(p.y-5.6));float day=smoothstep(.46,.30,abs(sx))*max(dot(n,SL),0.);vec3 dc=mix(cA,vec3(1.,.93,.80),.62)*1.9;
 if(m<1.5){float w=n2(p.zy*3.+p.x)*.6+n2(p.zy*19.+p.x*5.)*.4;vec3 al=mix(vec3(.34,.23,.15),vec3(.52,.40,.27),w);al=mix(al,mix(cB,vec3(.4,.3,.2),.45)*.75,I.z<.5||I.z>.5&&I.z<1.5?.28:.10);float cv=I.z<1.5?carve(I.xy*1.15):I.z<2.5&&I.y<.8?carve(vec2(I.x*2.*1.2732395*2.,I.y*3.6)):.5;al*=.45+.75*cv;vec3 gold=vec3(1.,.66,.25);float gm=smoothstep(.62,.9,cv)*(I.z<1.5||I.y<.8?1.:0.);c=al*(la*1.35+dc*day+env(n)*.55*ao);c=mix(c,gold*(la*.9+env(R)*(.8+.4*fr)*ao+dc*day*.5),gm*.65);float b=band(.008+.16*h2(floor(I.xy*1.15)));if(I.z<1.5)c+=mix(cC,cA,h2(floor(I.xy*1.15)+4.))*smoothstep(.09,.03,length(fract(I.xy*1.15)-.5))*(.25+3.2*b);}
 else if(m<2.5||m>5.5){vec3 g=m>5.5?vec3(.20,.13,.08):vec3(1.,.64,.24);vec3 L=normalize(vec3(-sign(p.x)*.3,.5,-.3));c=g*(env(R)*1.15*ao+la*.75+dc*day*.7)+g*fr*.3;c+=FC()*.9*pow(max(dot(R,normalize(vec3(sign(p.x)*1.02,1.05,(floor(p.z/SP)+.5)*SP)-p)),0.),24.)*fire(floor(p.z/SP))*ao;}
 else if(m<3.5){vec2 u=vec2(abs(p.x)-.36,p.z);vec2 q=u*1.7;float ln=min(tri(q.x+.5),tri(q.y+.5));float mb=n2(p.xz*2.3+2.*n2(p.xz*1.1))*n2(p.xz*7.);c=vec3(.010,.009,.012)+mix(cA,vec3(.5,.35,.2),.6)*mb*.05;c+=la*.05+dc*day*vec3(.10,.09,.08);c=mix(c,vec3(1.,.64,.24)*(la*.6+.05),smoothstep(.045,.015,ln)*.8);}
 else if(m<4.5){float f=fire(I.x);c=FC()*f*(1.1+1.4*n2(p.xz*30.+tm*.4))*1.2;}
 else{float b=band(.006+.16*h1(I.x*3.7));vec3 k=hue(h1(I.x)*1.+tm*.02);k=mix(k,k*k,.6);c=k*(.12+2.4*b)*(.4+.6*nv)+env(R)*(.1+.8*fr)+vec3(1.)*pow(max(dot(R,normalize(vec3(.2,1.,.3))),0.),60.);}
 return c;}
float march(vec3 o,vec3 d,float t,float mx,int n,float fd){for(int i=0;i<90;i++){if(i>=n)break;float h=map(o+d*t,step(t,fd));if(h<.0011*t+.0003)return t;t+=h*.90;if(t>mx)break;}return -1.;}
vec3 skyc(vec3 d){vec3 c=mix(mix(cA,vec3(1.,.92,.8),.5)*1.1,cA*.5+cB*.2,smoothstep(.3,1.,d.y));return c*(.8+.4*n2(d.xz*4.+tm*.05));}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=mix(hue(.42+.09*sin(tm*.05)),vec3(.25,.55,.8),.3);cB=hue(tm*.011+.22);cC=hue(tm*.011+.05);SL=normalize(vec3(.42*sin(tm*.05+.6),1.,-.18));
 float z=tm*.50;vec3 ro=vec3(.95*sin(tm*.145),1.12+.72*sin(tm*.112+.5),z);vec3 ta=vec3(1.25*sin(tm*.145+1.25),1.45+.75*sin(tm*.10+1.9),z+3.0);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.10*sin(tm*.13),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.28*f);
 float t=march(ro,rd,.04,20.,84,6.);vec3 col=skyc(rd);float T=t>0.?t:20.;
 if(t>0.){vec3 p=ro+rd*t;float o=length(p.xy-vec2(0.,3.));if(p.y>5.9)col=skyc(rd);else{col=lit(p,rd,t,0.);map(p,1.);
  if(mt>2.5&&mt<3.5){vec3 n=normalize(vec3((n2(p.xz*5.)-.5)*.012,1.,(n2(p.xz*5.+9.)-.5)*.012));vec3 r=reflect(rd,n);float q=march(p+n*.004,r,.02,12.,40,0.);vec3 c2=q>0.?lit(p+r*q,r,q+t,1.)*exp(-q*.06):skyc(r);col+=c2*(.20+.75*pow(1.-max(dot(n,-rd),0.),4.));}}
  vec3 fog=mix(vec3(.10,.050,.022),cA*.13+cB*.05,.55)*(.8+.5*H_l);col=mix(fog,col,exp(-t*t*.0070));}
 // light falling through the roof, with smoke turning in it
 {float s=0.,j=h2(H_at.xy+fract(tm)*37.),dt=min(T,12.)/9.;for(int i=0;i<9;i++){vec3 p=ro+rd*(float(i)+.2+.6*j)*dt;if(p.y>5.6)continue;float sx=p.x-SL.x/SL.y*(p.y-5.6);float g=smoothstep(.55,.15,abs(sx))*(.55+.45*smoothstep(-.3,.5,sin((p.z-SL.z/SL.y*(p.y-5.6))*2.4166)));s+=g*(.35+.9*n2(vec2(p.z*1.3+p.x,p.y*1.6-tm*.16)));}col+=mix(cA,vec3(1.,.90,.72),.62)*s*dt*.052*(.75+.5*H_l);}
 // flames standing in the bowls, and their glow in the air
 {float k0=floor(ro.z/SP);for(int i=0;i<6;i++){float k=k0+float(i);for(int j=0;j<2;j++){vec3 b=vec3(j==0?-1.02:1.02,.80,(k+.5)*SP);float I=fire(k);vec3 v=b+vec3(0.,.16,0.)-ro;float D=dot(v,f);if(D<.15||D>T+.35)continue;vec2 q=vec2(dot(rd,rr),dot(rd,uu))/dot(rd,f)*D-vec2(dot(v,rr),dot(v,uu));float vis=smoothstep(-.35,.15,T-D);float H=.30+.42*I;float y=(q.y+.16)/H;float wx=q.x+.05*sin(y*7.-tm*8.+k*3.)*y+.09*(n2(vec2(q.x*6.+k*5.,q.y*7.-tm*3.2))-.5)*y*1.6;float w=.150*sqrt(max(y+.04,0.))*(1.-y)*1.9;float fl=smoothstep(w,w*.25,abs(wx))*smoothstep(0.,.06,y)*smoothstep(1.,.55,y+.35*(n2(vec2(q.x*13.+k,q.y*10.-tm*4.5))-.4));vec3 fc=mix(FC()*vec3(1.,.8,.6),vec3(1.,.80,.42)*1.5,smoothstep(.75,.1,abs(wx)/max(w,.01)+y*.55));col+=fc*fl*1.25*vis*exp(-D*D*.006);col+=FC()*I*.0145/(dot(q,q)+.045)*vis*exp(-D*.10);}}}
 for(int i=0;i<18;i++){float k=float(i),h=h1(k*3.3+1.),g=h1(k*7.7+2.),j=h1(k*5.1);vec3 L=vec3((g-.5)*3.6+.2*sin(tm*.5+k),mod(h*3.+tm*(.10+.12*j),3.2),ro.z+.4+mod(j*9.-z,6.));vec3 v=L-ro;float b=dot(v,rd);if(b>.1&&b<T){float e=length(v-rd*b)/b,R=.0017;col+=FC()*R*R/(e*e+R*R*.4)*.5*(.4+1.4*H_h);}}
 col*=1.85;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.12);col*=1.-.16*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
