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
// Neon City: two cities face to face, one on the ground and one hanging from the sky. Every tower is a slice of the song.
float tm;
float tall(vec2 id,float s){float h=h2(id+s*31.7),g=h2(id.yx+s*11.3);return .25+1.0*g*g+1.3*band(.006+.24*h*h)*(.35+.65*g);}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;
 vec3 ro=vec3(2.2*sin(tm*.23),.7*sin(tm*.31),tm*1.9);
 vec3 rd=normalize(vec3(uv*vec2(1.,1.)*.62,.78-.06*H_k));
 rd.xy=rot(.55*sin(tm*.27)+.22*tm)*rd.xy;rd.yz=rot(.28*sin(tm*.37))*rd.yz;rd.xz=rot(.55*sin(tm*.19))*rd.xz;
 vec2 id=floor(ro.xz),st=sign(rd.xz),iv=1./max(abs(rd.xz),1e-4),sd=(st*(id-ro.xz)+st*.5+.5)*iv;
 float t=0.,L=2.55;vec3 col=vec3(0),n=vec3(0);bool hit=false;float hh=0.,sg=1.;vec2 hid=id;
 // clear street down the middle where the camera flies
 for(int i=0;i<44;i++){
  float t1=min(sd.x,sd.y);
  for(int k=0;k<2;k++){
   float s=k==0?1.:-1.,h=tall(id,s),top=-L+h,y0=s*(ro.y+rd.y*t),y1=s*(ro.y+rd.y*t1);
   if(y0<top){if(t>.05){hit=true;hh=h;sg=s;hid=id;}break;}
   if(y1<top){float tt=(top*s-ro.y)/rd.y;if(tt>=t&&tt<=t1){t=tt;n=vec3(0,s,0);hit=true;hh=h;sg=s;hid=id;break;}}
  }
  if(hit)break;
  t=t1;if(sd.x<sd.y){sd.x+=iv.x;id.x+=st.x;n=vec3(-st.x,0,0);}else{sd.y+=iv.y;id.y+=st.y;n=vec3(0,0,-st.y);}
  if(t>34.)break;
 }
 vec3 fog=mix(vec3(.30,.0,.42),vec3(.0,.10,.40),.5+.5*sin(rd.y*3.+tm*.4));
 if(hit){
  vec3 p=ro+rd*t;float px=t*2.4/min(u_resolution.x,u_resolution.y);
  vec3 b=hue(h2(hid*.37+sg)*.55+hid.y*.021+tm*.03+(sg>0.?0.:.5));b=mix(b,b*b,.75);
  vec2 f=fract(p.xz)-.5;float y=sg*p.y+L;
  if(abs(n.y)>.5){float e=max(abs(f.x),abs(f.y)),q=smoothstep(.40-px,.47,e);col=b*(.25+.9*hh*.4)+b*q*2.4+vec3(1.)*q*q*.2*H_k;float ring=smoothstep(.06+px,.02,abs(length(f)-.22));col+=(b.zxy)*ring*1.5;}
  else{
   float u=abs(n.x)>.5?f.y:f.x;vec2 w=vec2((u+.5)*5.,y*5.),wi=floor(w),wf=abs(fract(w)-.5);
   float on=step(.45,h2(wi+hid*7.+floor(tm*.35+h2(hid)*5.))),win=smoothstep(.36+px*3.,.28,max(wf.x,wf.y))*on*smoothstep(.10,.03,px);
   float edge=smoothstep(.44-px,.49,abs(u))+smoothstep(.10+px,.02,hh-y);
   float lvl=y/max(hh,.01);
   col=b*(.05+.25*lvl)+mix(b.yzx+.15,vec3(1.,.8,.4),.35)*win*(.7+.8*lvl)+b*edge*1.8;
  }
  float r=exp(-t*.075);col=mix(fog*.5,col,r);
 }else col=fog*.5;
 // light rushing through the streets
 float a=.5+.5*sin((ro.z+rd.z*t)*.5-tm*9.);col+=hue(tm*.05+.2)*a*a*a*a*.07*H_b*step(0.,t-1.);
 col=1.-exp(-col*1.7);H_out=vec4(clamp(col,0.,1.),1.);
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
