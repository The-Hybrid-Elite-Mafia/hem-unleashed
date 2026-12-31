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
vec4 H_prev(vec2 s){vec2 p=(s-.5)*u_resolution*2./H_m2();p=H_vm(H_un(p));vec2 q=p*H_m2()*.5/u_resolution+.5;return vec4(H_hue(texture(u_previous,q).rgb,-H_turn(p)),1.);}

const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
// Pink Cathedral: flying through mirrored walls of glowing fibre that keep folding into each other.
float tm;vec3 gA;mat2 Ma[5],Mb[5];
float map(vec3 p,out float o){
 p.xy=rot(.22*sin(p.z*.16+tm*.3)+.18*tm)*p.xy;
 p.z=mod(p.z+2.6,5.2)-2.6;
 float s=1.;o=9.;
 for(int i=0;i<5;i++){
  p=abs(p)-gA;
  if(p.x<p.y)p.xy=p.yx;
  if(i<3&&p.x<p.z)p.xz=p.zx;
  p.xy=Ma[i]*p.xy;p.yz=Mb[i]*p.yz;
  p*=1.36;s*=1.36;o=min(o,length(p.xy)/s);
 }
 return (max(abs(p.x),abs(p.y))-.035-.10*H_m)/s;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;gA=vec3(.78+.10*sin(tm*.51),.62+.14*sin(tm*.67+1.)+.05*H_k,.72+.10*cos(tm*.39));
 for(int i=0;i<5;i++){Ma[i]=rot(.31+.20*sin(tm*.43+float(i)));Mb[i]=rot(.17*cos(tm*.37+float(i)*1.7));}
 vec2 k=abs(rot(.12*sin(tm*.33))*uv);          // mirrored left to right and top to bottom
 vec3 ro=vec3(.0,.0,tm*2.3),rd=normalize(vec3(k,.80+.18*sin(tm*.29)-.08*H_k));
 rd.xz=rot(.10*sin(tm*.4))*rd.xz;
 float t=.25,o=1.;vec3 col=vec3(0);float dr=tm*.030;
 for(int i=0;i<52;i++){
  vec3 p=ro+rd*t;float d=map(p,o);
  float ca=.5+.5*sin(p.z*.9-tm*1.5+3.*o);
  vec3 c=mix(vec3(1.,.02,.34),vec3(.50,.02,1.),ca);c=mix(c,vec3(1.,.05,.12),smoothstep(.45,1.,.5+.5*sin(dr*TAU+p.z*.25))*.8);
  float fb=.45+.55*pow(.5+.5*sin((p.x*5.+p.y*3.-p.z*4.)*3.+tm*3.),6.);
  float hot=band(.008+.20*fract(p.z*.19));
  float at=exp(-t*.17)*smoothstep(.0,.9,t);
  col+=c*at*fb*.0068/(.007+abs(d)*1.7)*(.50+.30*H_l+.50*hot);
  col+=vec3(1.,.86,.93)*at*.00024/(.00024+d*d*4.)*(.26+.55*hot+.06*H_k)*fb*.62;
  t+=max(abs(d)*.80,.026);if(t>12.)break;
 }
 col=1.-exp(-col*.85);
 col=mix(col,col*col*(3.-2.*col),.65);
 vec2 q=rot(.010*sin(tm*.6))*uv*.976;vec3 pv=H_prev(q*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;
 col=max(col,pv*.70-.015);
 H_out=vec4(clamp(col,0.,1.),1.);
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
