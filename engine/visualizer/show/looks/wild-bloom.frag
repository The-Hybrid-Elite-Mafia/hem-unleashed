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
void H_groove(){float g=min(K_SHAKE,2.);H_A=g*u_move.x;H_S=g*.60*u_move.y;H_Z=max(1.-g*(.12*u_move.z+.05*u_move.w),.5);}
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

const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Wild Bloom: petals of a giant flower that never stops opening. Each layer turns against the one behind it.
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,px=2./min(u_resolution.x,u_resolution.y);
 vec2 c=.13*vec2(sin(tm*.6),cos(tm*.8));uv-=c;
 float zz=tm*.95;vec3 col=vec3(0);float cov=0.;
 float r=length(uv),dr=tm*.018;
 for(int i=0;i<13;i++){
  // biggest petals are nearest and are drawn first
  float k=floor(zz)-float(i)+11.,ag=zz-k+11.;
  float sz=.085*exp(ag*.335);
  if(ag<0.)break;
  float n=5.+2.*mod(k,3.),dir=mod(k,2.)*2.-1.,w=TAU/n;
  float a0=atan(uv.y,uv.x+1e-5)+dir*tm*(.42+.25*h1(k))+k*1.1+.35*dir*sin(tm*.9+k);
  a0+=dir*.55*(r/sz);                                   // petals sweep like a turbine
  float s=floor(a0/w+.5),f=a0/w-s;
  float hs=h2(vec2(mod(s,n),k)),snd=band(.006+.20*hs);
  float len=sz*(1.05+.42*snd+.10*H_k+.10*sin(tm*2.+k+mod(s,n)*1.7));
  float x=r/len;                                        // 0 at the heart, 1 at the tip
  float wd=.50*pow(max(sin(3.1416*clamp(pow(x,.62),0.,1.)),0.),.62)*(1.+.08*sin(x*22.-tm*5.+hs*9.));
  float ed=(wd-abs(f))*w*r;
  float e=px*1.2;
  float m=smoothstep(-e,e,ed)*step(x,1.);
  // shadow this petal drops on the ones behind it
  float sh=smoothstep(-.16*sz,.05*sz,ed)*smoothstep(1.10,.92,x);
  float u=clamp(f/max(wd,.02),-1.,1.);
  // curled like a real petal: round across, rolled back at the tip
  vec3 nn=normalize(vec3(u*1.05*sign(1.),(x-.55)*1.25,.75));
  float an=atan(uv.y,uv.x+1e-5);vec2 er=vec2(cos(an),sin(an)),et=vec2(-er.y,er.x);
  vec3 N3=vec3(et*nn.x+er*nn.y,nn.z);
  vec3 L=normalize(vec3(-.5,.65,.62));
  float df=max(dot(N3,L),0.),sp=pow(max(dot(reflect(-L,N3),vec3(0,0,1)),0.),18.);
  float vein=.80+.20*sin(f*70./(.25+x)+4.*x)*smoothstep(.0,.3,x)+.12*(n2(vec2(f*30.,x*9.+k*5.))-.5);
  float pick=mod(k,4.);
  vec3 A=pick<.5?vec3(1.,.02,.34):pick<1.5?vec3(1.,.55,.02):pick<2.5?vec3(.85,.02,.05):vec3(.55,.03,.95);
  vec3 B=pick<.5?vec3(1.,.55,.12):pick<1.5?vec3(1.,.10,.25):pick<2.5?vec3(1.,.40,.02):vec3(1.,.10,.62);
  // slow walk round the wheel so it is never the same for long
  float sa=sin(dr*TAU)*1.1;vec3 k3=vec3(.57735);
  A=A*cos(sa)+cross(k3,A)*sin(sa)+k3*dot(k3,A)*(1.-cos(sa));B=B*cos(sa)+cross(k3,B)*sin(sa)+k3*dot(k3,B)*(1.-cos(sa));A=max(A,0.);B=max(B,0.);
  vec3 b=mix(A*.45,mix(A,B,smoothstep(.35,1.,x)),smoothstep(.0,.45,x))*vein;
  vec3 pc=b*(.10+1.15*df)+(b+.35)*sp*.55+b*pow(1.-nn.z,2.)*.5;
  pc+=mix(B,vec3(1.,.9,.7),.45)*smoothstep(.16,.0,abs(abs(u)-.94)*wd*6.)*.22*smoothstep(.2,.8,x);  // lit rims
  pc+=B*snd*snd*smoothstep(.3,1.,x)*1.1;
  float far=smoothstep(0.,2.5,ag);pc*=mix(.25,1.,far);
  float near=smoothstep(11.8,9.8,ag);m*=near;
  col+=(1.-cov)*m*pc;cov+=(1.-cov)*m;
  col+=(1.-cov)*0.;cov+=(1.-cov)*sh*.42*near*(1.-m);
  if(cov>.995)break;
 }
 vec3 bk=mix(vec3(.10,.0,.12),vec3(.02,.0,.05),smoothstep(0.,1.6,r));
 col+=(1.-cov)*bk;
 // pollen flung out
 for(int i=0;i<2;i++){float k=float(i),q=fract(tm*.45+k*.5);vec2 s=rot(tm*.5-k)*uv*(3.3-2.9*q)*2.3+k*5.;vec2 ci=floor(s);float h=h2(ci+floor(tm*.45+k*.5)*3.);vec2 o=fract(s)-.5-.3*vec2(h-.5,h2(ci.yx)-.5);
  col+=step(.84,h)*vec3(1.,.85,.35)*smoothstep(.055,.0,length(o))*q*(1.-q)*5.*(.2+1.8*H_h);}
 col=1.-exp(-col*1.65);float l=dot(col,vec3(.3,.5,.2));col=max(mix(vec3(l),col,1.12),0.);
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
