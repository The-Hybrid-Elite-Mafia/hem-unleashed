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

const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Six String: riding down the neck of a giant guitar while every string shakes with its own part of the song.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t;uv=rot(.16*sin(tm*.31)+.25)*uv;float tl=.55+.10*sin(tm*.23);
 // look down the neck
 vec3 rd=normalize(vec3(uv.x,uv.y-.62,1.05));vec3 ro=vec3(.25*sin(tm*.37),1.10+.22*sin(tm*.29),0.);
 vec3 cA=hue(tm*.02+.05),cB=hue(tm*.02+.55),cC=hue(tm*.02+.80);vec3 col;
 float sa=atan(uv.x,uv.y+.4);vec3 sky=mix(cB,cC,.5+.5*sin(sa*3.+tm*.4));sky=sky*sky*.22;for(int i=0;i<5;i++){float f=float(i),a=sa-.85*sin(tm*(.35+.08*f)+f*1.5);sky+=hue(f*.2+tm*.04)*exp(-abs(a)*17.)*(.22+.55*band(.01+.04*f))*smoothstep(-.3,1.,uv.y);}
 col=sky;float px=2./min(u_resolution.x,u_resolution.y);
 if(rd.y<-.01){float t=-ro.y/rd.y;vec2 p=ro.xz+rd.xz*t;float z=p.y+tm*1.55,W=1.02,w=px*t;float fog=exp(-t*.085);
  // wood
  float gr=n2(vec2(p.x*24.+2.*n2(vec2(p.x*3.,z*.8)),z*1.1))*.6+n2(vec2(p.x*70.,z*3.))*.4;vec3 wd=mix(vec3(.16,.055,.03),vec3(.36,.15,.07),gr)*(.8+.4*cA);wd*=1.+.35*H_l;
  // frets
  float fz=fract(z*.62)-.5,fr=abs(fz)/.62;float id=floor(z*.62);vec3 fc=vec3(.70,.72,.78)*(.35+.9*smoothstep(.05,.0,abs(fz/.62+.012)));wd*=1.-.5*smoothstep(.13,.03,abs(fz/.62-.05));wd=mix(wd,fc,smoothstep(.042+w,.042-w,fr));
  // pearl inlays that light on their note
  float iz=fract(z*.62+.5)-.5;float ii=floor(z*.62+.5);vec2 q=vec2(p.x,iz/.62);float lv=band(.006+.035*mod(ii,6.));float L=mod(ii,2.)<.5?abs(q.x)*1.1+abs(q.y)*1.0-.26:min(length(q-vec2(.42,0.)),length(q+vec2(.42,0.)))-.13;
  vec3 pe=mix(hue(q.x*1.2+q.y*2.+ii*.23+tm*.08),vec3(1.),.42);wd=mix(wd,pe*(.45+1.3*lv),smoothstep(w,-w,L));wd+=pe*exp(-max(L,0.)*9.)*.38*lv;
  float ed=smoothstep(W+w,W-w,abs(p.x));vec3 out_=sky*.4+cB*.05;float bind=smoothstep(.03+w,.03-w,abs(abs(p.x)-W+.03));wd=mix(wd,vec3(.95,.90,.78)*.8,bind);
  out_+=cC*exp(-(abs(p.x)-W)*3.)*(.10+.55*H_b);
  // string shadows
  for(int i=0;i<6;i++){float f=float(i);wd*=1.-.42*smoothstep(.05,.0,abs(p.x-(f-2.5)*.325-.05));}
  col=mix(sky,mix(out_,wd,ed),fog);}
 // strings, a little above the wood
 for(int i=0;i<6;i++){float f=float(i),H=.115,t=-(ro.y-H)/min(rd.y,-.006);if(rd.y>-.006)break;vec2 p=ro.xz+rd.xz*t;float z=p.y+tm*1.55;float b=band(.006+.022*f),am=(.016+.105*b);
  float vib=am*sin(z*(1.7+.35*f)-tm*(9.+2.*f))*sin(z*.62*3.14159*.5+f);float x=p.x-(f-2.5)*.325-vib,th=.020-.0021*f,w=px*t;float d=abs(x);vec3 K=hue(f*.16+tm*.03);
  float bl=smoothstep(am+th+w,am*.3,abs(p.x-(f-2.5)*.325));float fog=exp(-t*.07);
  float wrap_=f<3.?.72+.28*sin(z*140.):1.;float nz=sqrt(max(1.-d*d/(th*th),0.));vec3 st=mix(vec3(.88,.80,.62),vec3(.88,.90,.95),step(2.5,f))*wrap_*(.25+.85*nz)+K*(.25+1.6*b);
  col+=K*bl*(.05+.50*b)*fog+K*exp(-d*24.)*(.05+.65*b)*fog;col=mix(col,st,smoothstep(th+w,th-w*.3,d)*fog);
  float pu=fract(z*.09-tm*(.45+.07*f)+f*.17);col+=(K+.3)*exp(-d*55.)*exp(-abs(pu-.5)*40.)*1.0*fog*(.3+H_m);}
 // notes of light flying up
 for(int i=0;i<14;i++){float f=float(i),h=h1(f*3.1),y=fract(tm*(.10+.08*h)+h*7.);vec2 o=vec2((h1(f*7.)-.5)*1.9+.12*sin(tm+f*3.),-1.3+3.3*y);float d=length(uv-o);col+=hue(h*3.+tm*.04)*.0009/(d*d+.0005)*sin(y*3.14)*(.25+1.2*band(.01+.014*f));}
 col=1.-exp(-col*1.8);H_out=vec4(clamp(col,0.,1.),1.);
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
