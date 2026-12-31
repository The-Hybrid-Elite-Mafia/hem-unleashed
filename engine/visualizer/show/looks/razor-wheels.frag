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
// Razor Wheels: rings of steel blades spinning through each other, throwing trails.
float tm;mat3 M[3];
float ring(vec3 p,int i,out float id){
 float f=float(i),R=1.72-.34*f+.10*sin(tm*.9+f*2.)+.10*H_k,n=30.-6.*f;
 float r=length(p.xy),sp=tm*(1.15+.35*f)*(i==1?-1.:1.)+.5*sin(tm*.7+f),w=TAU/n;
 float a=atan(p.y,p.x)+sp,s=floor(a/w);float q=(fract(a/w)-.5)*w;id=mod(s,n)+f*40.;
 float b=band(.006+.19*h1(id+3.));
 vec3 c=vec3(r*cos(q)-R-.10*b,r*sin(q),p.z);
 c.xy=rot(.62+.35*sin(tm*1.3+f))*c.xy;c.xz=rot(.55*sin(tm*.8+id*.21))*c.xz;
 float L=.27+.26*b;
 // a blade: long, thin, tapered to a point
 float k=clamp((c.x+L)/(2.*L),0.,1.),wd=.085*(1.-k*.85)+.006;
 vec3 d=abs(c)-vec3(L,wd,.030*(1.-.7*k));
 float bl=(length(max(d,0.))+min(max(d.x,max(d.y,d.z)),0.)-.006)*.8;
 float hub=length(vec2(r-R+.18,p.z))-.036;
 if(hub<bl){id=-1.-f;return hub;}
 return bl;
}
float map(vec3 p,out float id){
 float d=99.,k;id=0.;
 for(int i=0;i<3;i++){vec3 q=M[i]*p;float f=float(i);q.x+=(f-1.)*.42*sin(tm*.5);
  float bd=abs(length(q)-1.65)-1.0;
  if(bd>.6){if(bd<d){d=bd;}continue;}
  float e=ring(q,i,k);if(e<d){d=e;id=k;}}
 return d;
}
mat3 rx(float a){float c=cos(a),s=sin(a);return mat3(1,0,0,0,c,s,0,-s,c);}
mat3 ry(float a){float c=cos(a),s=sin(a);return mat3(c,0,-s,0,1,0,s,0,c);}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;
 for(int i=0;i<3;i++){float f=float(i);M[i]=rx(.95*sin(tm*(.52+.09*f)+f*2.1))*ry(1.05*sin(tm*(.44+.07*f)+f*1.4+.5));}
 float asp=u_resolution.y/u_resolution.x;
 uv=rot(tm*.16)*uv;
 vec3 ro=vec3(.25*sin(tm*.6),.25*cos(tm*.5),-2.55+.50*sin(tm*.37)+.10*H_k),rd=normalize(vec3(uv,.92));
 float t=.15,d=1.,id=0.;bool hit=false;
 for(int i=0;i<60;i++){d=map(ro+rd*t,id);if(d<.0016*t){hit=true;break;}t+=clamp(d*.80,.006,.8);if(t>7.5)break;}
 float dr=tm*.035;
 // everything already drawn is dragged outward and round
 vec2 s0=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);float rr=length(s0);
 vec2 q=rot((.020+.022*H_m)*sin(tm*.31+.6)+.012*sin(rr*4.-tm))*s0*(.972-.012*H_b);
 vec3 pv=H_prev(q*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;
 vec3 k3=vec3(.57735);pv=pv*.9995+cross(k3,pv)*.030;
 vec3 col=max(pv*.955-.006,0.);
 if(hit&&t<7.5){
  vec3 p=ro+rd*t;float e=.0015+.0008*t,w;
  vec3 n=normalize(vec3(map(p+vec3(e,0,0),w)-d,map(p+vec3(0,e,0),w)-d,map(p+vec3(0,0,e),w)-d)),R=reflect(rd,n);
  float f=id<0.?-id-1.:floor(id/40.),b=id<0.?H_l:band(.006+.19*h1(id+3.));
  vec3 base=hue(dr+.36+.17*f+.10*h1(id));base=mix(base*base,vec3(.62,.70,.78),.22);
  float st=pow(.5+.5*sin(R.x*5.+R.y*4.+tm*1.6),10.),up=smoothstep(.45,.95,R.y),fr=pow(1.-max(dot(n,-rd),0.),4.);
  float df=max(dot(n,normalize(vec3(-.5,.7,-.6))),0.);
  col=base*(.06+.50*df)+base*st*1.6+vec3(.9,1.,.95)*pow(st,3.)*.7+(base+.3)*up*.55+hue(dr+.85)*fr*.8+base*b*b*1.1;
  col*=exp(-(t-1.6)*.22);col=1.-exp(-col*1.7);
 }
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
