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
vec4 H_prev(vec2 s){vec2 p=(s-.5)*u_resolution*2./H_m2();p=H_vm(H_un(p));vec2 q=p*H_m2()*.5/u_resolution+.5;return vec4(H_hue(texture(u_previous,q).rgb,-H_turn(p)),1.);}

const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Fire Dancer: ropes of coloured flame whipping round the dark, leaving burning trails that rise and curl.
vec3 pv(vec2 p){return H_prev(p*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,px=2./min(u_resolution.x,u_resolution.y);
 // the old picture rises, curls and cools
 vec2 w=vec2(n2(uv*3.2+vec2(0.,-tm*1.3))-.5,n2(uv*3.2+vec2(7.,-tm*1.1))-.5)+.5*vec2(n2(uv*8.+vec2(3.,-tm*2.4))-.5,n2(uv*8.+vec2(11.,-tm*2.))-.5);
 vec2 q=rot(.006*sin(tm*.3))*uv*.994+w*.034-vec2(0.,.0115);
 vec2 e=vec2(1.6*px,0.);vec3 o=pv(q)*.72+.07*(pv(q+e)+pv(q-e)+pv(q+e.yx)+pv(q-e.yx));
 vec3 c=max(o*.984-.0016,0.);c=max(c,hue(tm*.03+.6+.25*uv.y)*.05*(.6+n2(uv*2.+tm*.2)));
 // five whips
 for(int i=0;i<8;i++){float f=float(i),b=band(.006+.024*f);vec2 a0=vec2(0.);float best=9.,bt=0.;
  for(int j=0;j<11;j++){float s=float(j)/10.,t=tm*(.85+.07*f)-s*1.25+f*2.39;
   vec2 a=vec2((.80+.12*sin(tm*.3+f))*sin(t*1.3+f*1.7),(1.55+.2*sin(tm*.23+f))*cos(t*.93+f*2.1));
   if(j>0){vec2 A=uv-a0,B=a-a0;float h=clamp(dot(A,B)/max(dot(B,B),1e-5),0.,1.),d=length(A-B*h);float th=(1.-s*.85);d/=th;if(d<best){best=d;bt=s;}}a0=a;}
  float wd=.013+.030*b;vec3 k=hue(f*.125+tm*.045+bt*.22);k=mix(k,k*k,.35);
  c+=k*wd*wd/(best*best+wd*wd)*(.13+.34*b)*(1.-bt*.6);c+=vec3(1.,.93,.8)*smoothstep(wd*.55,0.,best)*.30*(1.-bt);}
 // sparks
 for(int i=0;i<2;i++){float f=float(i);vec2 g=uv*(7.+4.*f)+vec2(.6*sin(uv.y*2.+tm+f),-tm*(2.6+f));vec2 id=floor(g);float h=h2(id+f*9.);vec2 d=fract(g)-.5-.3*vec2(sin(h*40.+tm*3.),h-.5);c+=hue(h*3.+tm*.05)*step(.90,h)*smoothstep(.07,.0,length(d))*(.10+H_h*1.3);}
 float m=max(c.r,max(c.g,c.b));if(m>1.)c=mix(c/m,vec3(1.),clamp((m-1.)*.10,0.,.30));
 H_out=vec4(clamp(c,0.,1.),1.);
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
