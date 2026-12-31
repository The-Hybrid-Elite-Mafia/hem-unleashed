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
// Bubble Vortex: a whirlpool of soap bubbles with oil-slick colours sliding round their skins.
float tm,z0;const float DZ=1.1;
vec2 path(float z){return vec2(.8*sin(z*.19),.7*sin(z*.23+1.));}
float map(vec3 p,out vec4 id){
 float best=9.;id=vec4(0);
 for(int j=0;j<1;j++){float fj=float(j);
  float k=floor(p.z/DZ+fj*.5),zc=(k+.5-fj*.5)*DZ;vec2 c=p.xy-path(zc);float n=7.,w=TAU/n,r=length(c);
  float an=tm*(.9-.35*fj)+k*.7+.3*sin(tm*.7+k*.6),a=atan(c.y,c.x)+an,s=floor(a/w);float h=h2(vec2(mod(s,n),k+fj*57.)),g=h2(vec2(k*1.7,mod(s,n)+fj*13.));
  float ca=(s+.5)*w-an,R=1.15+1.25*g+.18*sin(tm*1.6+h*20.),b=band(.006+.22*h);
  vec3 o=vec3(path(zc)+R*vec2(cos(ca),sin(ca)),zc+(h-.5)*.35);
  float rad=min(.18+.26*h*h+.18*b,.48);vec3 q=p-o;
  float d=length(q)-rad-.012*sin(q.x*14.+tm*5.)*sin(q.y*13.-tm*4.);
  float lim=max(min(.5*DZ-abs(p.z-zc),r*(.5*w-abs(fract(a/w)-.5)*w))+.16,.13);if(h1(h*91.+k)<.08)d=lim;d=min(d,lim);
  if(d<best){best=d;id=vec4(o,h);}
 }
 return best;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*3.2;
 vec3 ro=vec3(path(z0),z0),f=normalize(vec3(path(z0+3.)-path(z0-.5),3.5)),r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);
 uv=rot(.2*tm)*uv;vec3 rd=normalize(uv.x*r+uv.y*u+1.12*f);
 float rr=length(uv),an=atan(uv.y,uv.x+1e-5);
 vec3 bg=mix(hue(.55+tm*.02),hue(.80+tm*.02),.5+.5*sin(an*3.+4./(rr+.4)-tm*1.6));bg=bg*(.10+.42*smoothstep(0.,1.5,rr))*(.6+.7*H_l);
 float t=.15;vec4 id=vec4(0);vec3 col=vec3(0);float tr=1.;int hits=0;
 for(int i=0;i<48;i++){vec3 p=ro+rd*t;float d=map(p,id);
  if(d<.0025*t+.001){
   vec3 n=normalize(p-id.xyz),R=reflect(rd,n);float c=max(dot(n,-rd),0.),fr=pow(1.-c,2.);
   float film=id.w*3.+c*1.7+.35*sin(n.x*4.+tm*1.2)+.35*sin(n.y*5.-tm+n.z*3.)+tm*.10;
   vec3 k=hue(film);k=mix(k,k*k,.4);
   float w1=smoothstep(.86,.95,dot(R,normalize(vec3(-.5,.7,-.5)))),w2=smoothstep(.93,.98,dot(R,normalize(vec3(.6,-.5,-.4))));
   float fog=exp(-t*.10);
   col+=tr*fog*(k*(.16+1.25*fr+.7*band(.006+.22*id.w))+vec3(1.)*(w1*.9+w2*.5)+k.zxy*pow(max(R.y,0.),3.)*.30);
   tr*=.42*(1.-.5*fr);t+=.30+.12;if(++hits>1)break;continue;}
  t+=clamp(d*.92,.012,.8);if(t>14.)break;}
 col+=bg*tr;
 col=1.-exp(-col*1.6);H_out=vec4(clamp(col,0.,1.),1.);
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
