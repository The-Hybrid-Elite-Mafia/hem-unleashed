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

// Silk Riot: Liquid Silk with the action turned up. The folds snap open on the low end and never sit still.
const float TAU=6.2831853;
float tm,z0;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
vec3 warp(vec3 p){
 p.xy=rot((p.z-z0)*(.30*sin(tm*.47)+.10)+.62*tm+.5*sin(tm*.8))*p.xy;
 p+=.34*sin(p.yzx*1.3+vec3(tm*1.5,tm*1.15,tm*1.3));
 p+=.13*sin(p.zxy*3.1-vec3(tm*1.9,tm*2.3,tm*1.7))*(.6+1.6*H_m);
 return p;
}
float map(vec3 p){
 vec3 q=warp(p)*1.12;
 float g=dot(sin(q),cos(q.yzx));
 float open=.40+.42*sin(tm*.83)+.16*(H_b-.5)+.10*H_k;
 float d=abs(g-open*.55)-.075;
 float hole=.52-length(p.xy);          // clear way through the middle
 return max(d*.40,hole);
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*2.1;
 float fold=TAU/(4.+2.*step(.5,fract(tm/20.)));
 float a=atan(uv.y,uv.x+1e-5)+.38*sin(tm*.55)+.2*tm*.5,rr=length(uv);
 a=abs(mod(a+.25*TAU,fold)-.5*fold);
 vec2 k=vec2(cos(a),sin(a))*rr;
 vec3 ro=vec3(0.,0.,z0),rd=normalize(vec3(k,.95-.07*H_k+.12*sin(tm*.29)));
 float t=.12,d=1.;bool hit=false;vec3 g=vec3(0);float drift=tm*.085;
 for(int i=0;i<60;i++){vec3 p=ro+rd*t;d=map(p);if(d<.0012*t+.001){hit=true;break;}
  g+=hue(drift+.45+.05*p.z)*exp(-abs(d)*22.)*.012;t+=clamp(d*.85,.008,.5);if(t>13.)break;}
 vec3 col=vec3(0);
 if(hit){
  vec3 p=ro+rd*t;vec2 e=vec2(.003+.001*t,0);
  vec3 n=normalize(vec3(map(p+e.xyy)-d,map(p+e.yxy)-d,map(p+e.yyx)-d));if(dot(n,rd)>0.)n=-n;
  vec3 q=warp(p),R=reflect(rd,n);
  float m=.5+.5*sin(q.x*1.3+q.y*1.7+q.z*.6);
  vec3 base=mix(hue(drift+.07*p.z),hue(drift+.30+.05*q.y),m);base*=base;
  float dif=max(dot(n,normalize(vec3(-p.xy,-.6))),0.),fr=pow(1.-max(dot(n,-rd),0.),3.);
  float strips=pow(.5+.5*sin(R.x*8.+R.y*6.+tm),12.)+.6*pow(.5+.5*sin(R.z*9.-tm*1.4),18.);
  float px=t*2./min(u_resolution.x,u_resolution.y);
  float w=abs(fract((q.x+q.y*.6-q.z*.35)*5.5)-.5)/5.5,lw=.006+px;
  float thread=lw*lw/(pow(.0909-w,2.)+lw*lw)*smoothstep(.03,.006,px);
  float snd=band(.01+.22*m);
  col=base*(.05+.55*dif)+base*strips*1.5+vec3(1.,.97,.93)*pow(strips,3.)*.18+hue(drift+.55)*fr*.7;
  col+=mix(base,vec3(1.),.45)*thread*(.12+1.5*snd+.3*H_k);
  float s=t-(-.17*log(max(H_k,.003)))*14.;
  col+=hue(drift+.12)*H_k*exp(-s*s*.8)*.25*smoothstep(.3,2.5,t);
  col*=exp(-t*.17)*(.35+.65*smoothstep(.25,1.7,t));
 }
 col+=g*(.5+.3*H_k);
 col=1.-exp(-col*1.9);col=mix(col,col*col*(3.-2.*col),.4);
 float asp=u_resolution.x/u_resolution.y;
 vec2 pv=H_at.xy/u_resolution-.5;pv.x*=asp;pv=rot(.006)*pv*(.982-.01*H_k);pv.x/=asp;
 col=max(col,H_prev(pv+.5).rgb*.74-.010);
 float l=dot(col,vec3(.3,.5,.2));col=max(mix(vec3(l),col,1.15),0.);
 H_out=vec4(min(col,1.),1.);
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
