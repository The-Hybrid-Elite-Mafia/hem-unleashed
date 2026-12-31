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
uniform sampler2D u_previous;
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

// 3D shine: bright parts stand up off the picture, a light circles over them, and the hot spots glow. The height rides in alpha
vec3 H_shine(vec3 c,vec2 s){
 vec2 q=gl_FragCoord.xy/u_resolution,r=vec2(H_m2()*.0042)/u_resolution,x=vec2(r.x,0.),y=vec2(0.,r.y);
 vec4 a=texture(u_previous,q+1.7*x),b=texture(u_previous,q-1.7*x),d=texture(u_previous,q+1.7*y),e=texture(u_previous,q-1.7*y);
 vec4 a2=texture(u_previous,q+1.2*(x+y)),b2=texture(u_previous,q-1.2*(x+y)),d2=texture(u_previous,q+1.2*(x-y)),e2=texture(u_previous,q-1.2*(x-y));
 vec2 g=vec2(texture(u_previous,q+x).a-texture(u_previous,q-x).a,texture(u_previous,q+y).a-texture(u_previous,q-y).a)*.9+vec2(a.a-b.a,d.a-e.a)*.62+vec2(a2.a-b2.a+d2.a-e2.a,a2.a-b2.a-d2.a+e2.a)*.42;
 float l=dot(c,vec3(.3,.59,.11));vec3 n=normalize(vec3(-g*2.1,1.)),L=normalize(vec3(.75*sin(u_time*.45)-.35*s.x,.80-.25*s.y,.85)),V=normalize(vec3(-s*.35,1.));
 float f=dot(n,L)/L.z,sp=pow(max(dot(n,normalize(L+V)),0.),48.),rim=smoothstep(.25,.9,length(g));vec3 R=reflect(-V,n);
 vec3 o=c*mix(1.,clamp(f,.35,1.6),.72);
 o+=(mix(c,vec3(1.),.55)*sp*.62+c*rim*smoothstep(.1,.7,R.y)*.45)*(.12+.88*smoothstep(.02,.35,l));
 vec3 gl=max((a.rgb+b.rgb+d.rgb+e.rgb)*.15+(a2.rgb+b2.rgb+d2.rgb+e2.rgb)*.10-.42,0.);o+=gl*.26;
 o=o*(1.+.30*o)/(1.+.34*o*o);o=mix(vec3(dot(o,vec3(.3,.59,.11))),o,1.10);
 return mix(c,o,K_SHINE);}

// Backdraft: flying backwards through a twisting tunnel whose spikes are slices of the spectrum.
const float TAU=6.2831853,N=15.;
float z0,gTw,gSpin,gRad,gShock,gF;
vec3 A,C,T,ro;
float h1(vec2 p){p=fract(p*vec2(.1031,.1130));p+=dot(p,p.yx+33.33);return fract((p.x+p.y)*p.x*7.13);}
vec2 path(float z){return vec2(1.7*sin(z*.105)+.5*sin(z*.23),1.4*sin(z*.083+1.)+.4*sin(z*.19));}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.1;}
float wall(float a,float z,float near){
 a+=(z-z0)*gTw+gSpin;
 float h=.16*sin(a*TAU*3.+z*.55)+.10*sin(a*TAU*5.-z*.9);
 vec2 u=vec2(a*N,z*.95),id=floor(u),f=fract(u)-.5;id.x=mod(id.x,N);id.y=mod(id.y,977.);
 float r=h1(id+3.7);
 float edge=smoothstep(.5,.22,abs(f.x))*smoothstep(.5,.22,abs(f.y));
 f-=vec2(r-.5,h1(id.yx+9.1)-.5)*.30;
 float d=length(f*vec2(1.,.9)),m=band(.004+.34*r*r);
 h+=edge*near*(exp(-5.2*d)*(.16+4.3*m*(.45+.55*r))+.16*exp(-16.*d));
 float s=abs(z-z0)-gShock;
 h+=.40*smoothstep(.02,.35,H_k)*exp(-s*s*1.4)*near;
 return h;
}
float map(vec3 p,out float hh,out float a){
 vec2 q=p.xy-path(p.z);
 a=atan(q.y,q.x)/TAU+.5;
 hh=wall(a,p.z,smoothstep(.35,2.1,length(p-ro)));
 return gRad-hh-length(q);
}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float px=2./min(u_resolution.x,u_resolution.y);
 vec4 v=vec4(-.125,-.95,3.14159,0.),w=vec4(.25,2.4,0.,.88);
 A=mix(vec3(.04,.20,1.),vec3(.0,.62,1.),.5+.5*sin(H_t*.23));C=mix(vec3(1.,.06,.38),vec3(.85,.05,1.),.5+.5*sin(H_t*.17+2.));T=vec3(1.,.72,.38);
 gF=0.;gTw=v.x*(1.+.75*sin(H_t*.63))+.05*sin(H_t*.27);gRad=w.y;gSpin=.050*H_t+.05*sin(H_t*.9);
 z0=H_t*4.6;
 float age=-.17*log(max(H_k,.0025));
 gShock=13.-age*34.;
 float roll=v.y*H_t*.55+1.1*sin(H_t*.41)+.45*sin(H_t*.9);
 vec3 fw=normalize(vec3(path(z0+3.)-path(z0-1.),4.));
 vec3 rt=normalize(cross(vec3(0,1,0),fw)),up=cross(fw,rt);
 vec2 off=(w.x+.45)*vec2(sin(H_t*.80),-cos(H_t*.80));
 ro=vec3(path(z0)+off,z0);
 float yw=v.z+.10*sin(H_t*.37),pt=v.w+.08*sin(H_t*.29);
 vec3 f2=normalize(cos(yw)*fw+sin(yw)*rt);f2=normalize(cos(pt)*f2+sin(pt)*up);
 vec3 r2=normalize(cross(up,f2)),u2=cross(f2,r2);
 float cr=cos(roll),sr=sin(roll);uv=mat2(cr,sr,-sr,cr)*uv;
 vec3 rd=normalize(uv.x*r2+uv.y*u2+(w.w-.13*H_k)*f2);
 float t=.12,hh=0.,a=0.,d=1.;bool hit=false;vec3 gc=vec3(0.),ink=A;
 for(int i=0;i<64;i++){
  vec3 p=ro+rd*t;
  d=map(p,hh,a);
  float st=clamp(d*.55,.02,.9);
  ink=mix(A,C,.5+.5*sin(a*TAU+p.z*(.16+.62*gF)));
  gc+=ink*exp(-d*7.)*st*exp(-t*.09)*(.05+max(hh,0.)*max(hh,0.)*.45);
  if(d<.0025*t+.002){hit=true;break;}
  t+=st;
  if(t>44.)break;
 }
 vec3 col=vec3(0.);
 if(hit){
  vec3 p=ro+rd*t;
  float ep=.012+.002*t,x,y;
  vec3 nn=normalize(vec3(map(p+vec3(ep,0,0),x,y)-d,map(p+vec3(0,ep,0),x,y)-d,map(p+vec3(0,0,ep),x,y)-d));
  float wd=t*px/w.w,q=.5+.5*sin(a*TAU+p.z*(.16+.62*gF));
  vec3 hot=mix(ink,mix(vec3(.80,.95,1.),T,q),smoothstep(.45,1.15,hh));
  float ta=a+(p.z-z0)*gTw+gSpin,circ=TAU*(gRad-.3);
  float la=abs(fract(ta*240.)-.5)/240.*circ,lz=abs(fract(p.z*3.)-.5)/3.;
  la=circ/480.-la;lz=1./6.-lz;
  float ww=.0032+wd*.7,fa=smoothstep(.040,.008,wd),
   L1=ww*ww/(la*la+ww*ww)*fa,L2=ww*ww/(lz*lz+ww*ww)*fa;
  float hgt=smoothstep(-.1,1.1,hh);
  vec3 lp=vec3(path(p.z+3.),p.z+3.),L=normalize(mix(lp,ro+rd*t*.4,.35)-p);
  float dif=max(dot(nn,L),0.),sp=pow(max(dot(reflect(rd,nn),L),0.),20.),fr=pow(1.-max(dot(nn,-rd),0.),3.);
  col=ink*(.02+.55*dif*dif)+hot*sp*.55*smoothstep(.4,4.,t)+ink*fr*.42;
  col+=hot*(L1*(.16+2.3*hgt*hgt)+L2*(.05+.25*hgt)+L1*L2*(1.2+4.*hgt))*(.75+1.3*H_l);
  col+=hot*pow(hgt,5.)*.75*smoothstep(.6,5.,t);
  float s=abs(p.z-z0)-gShock;
  col+=(ink*1.6+hot*.4)*smoothstep(.01,.3,H_k)*(.10+1.5*L1+1.2*L2)*exp(-s*s*2.2)*.8*smoothstep(1.,7.,t);
  col*=mix(.45,1.,smoothstep(-.35,.35,hh))*exp(-t*.055)*(.45+.55*smoothstep(.4,3.5,t));
 }
 col+=gc*1.2;
 // sparks rushing past
 for(int i=0;i<3;i++){
  float k=float(i),tt=H_t*.55+k/3.,q=fract(tt);
  vec2 s=uv*(2.6-2.3*q)*3.+k*7.7,id=floor(s);
  float h=h1(id+floor(tt)*3.1);
  vec2 f=fract(s)-.5-.3*vec2(h-.5,h1(id.yx)-.5);
  col+=step(.80,h)*mix(A,vec3(1.),.5)*.0016/(dot(f,f)+.0016)*q*(1.-q)*3.*(.35+1.6*H_h);
 }
 col=1.-exp(-col*(1.5+.4*H_l));
 float lum=dot(col,vec3(.3,.5,.2));col=max(mix(vec3(lum),col,1.22),0.);
 H_out=vec4(min(col,1.),1.);
}

void main(){
 H_t=u_time*K_SPEED;H_b=clamp(.5+(u_bass-.5)*K_PUNCH,0.,1.);H_groove();H_m=min(u_mid+.15*min(K_SHAKE,2.)*u_move.w,1.);H_h=u_treble;H_l=u_level;H_k=clamp(u_beat*K_PUNCH,0.,1.5);
 vec2 s=(gl_FragCoord.xy-.5*u_resolution)*2./H_m2();
 vec2 p=H_in(H_fold(H_mv(s)));
 H_at=vec4(p*H_m2()*.5+.5*u_resolution,0.,1.);
 H_look();
 vec3 c=H_hue(clamp(H_out.rgb,0.,1.),H_turn(s));
 fragColor=vec4(clamp(H_shine(c,s),0.,1.),dot(c,vec3(.3,.59,.11)));
}
