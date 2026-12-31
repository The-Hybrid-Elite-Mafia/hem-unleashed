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
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Live Wire: a spinning mine shaft of jagged neon beams. The whole colour scheme moves on every few seconds.
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,px=2./min(u_resolution.x,u_resolution.y);
 float ph=tm/4.,ci=floor(ph),cf=smoothstep(.0,.22,fract(ph));
 float ha=mix((ci-1.)*.381,ci*.381,cf);
 vec3 ink=hue(ha);ink=mix(ink,ink*ink,.4)*1.25;vec3 gr=hue(ha+.46);gr*=gr;vec3 ac=hue(ha+.22);
 vec2 mv=vec2(.55*sin(tm*.61),.55*cos(tm*.47));
 vec3 col=vec3(0);float cov=0.;
 float z=tm*1.55;
 for(int i=0;i<18;i++){
  float k=ceil(z)+float(i),dz=k-z;                 // frames of the shaft, nearest first
  float dep=.30+dz*.62,sc=1./dep;
  vec2 o=mv*(dz*.085)*vec2(sin(k*.31+1.),cos(k*.27));
  vec2 p=(uv-o)*dep*.80;
  float n=4.+mod(floor(k/9.),3.);
  float an=k*.21+tm*.42*(mod(floor(k/9.),2.)*2.-1.)+.9*sin(tm*.33+k*.05);
  p=rot(an)*p;
  float a=atan(p.y,p.x+1e-5),w=TAU/n,s=floor(a/w+.5);
  vec2 q=rot(s*w)*p;                              // flat side of the frame
  float side=mod(s,n),v=band(.006+.018*(side+mod(k,4.)*n));
  float jag=(n2(vec2(q.y*6.+k*7.,k*3.+tm*.8))-.5)*.16+(n2(vec2(q.y*21.+k*5.,k-tm*2.))-.5)*.05*(1.+3.*H_h);
  float R=1.02-.40*v-.06*H_k+jag;
  float wd=.034+.045*v,e=px*dep*1.1;
  float d=(q.x-R)/wd;
  float m=1.-smoothstep(1.-e/wd,1.+e/wd,abs(d));
  float nz=sqrt(max(1.-d*d,0.));
  // beams running from this frame to the next one
  float aw=TAU/(n*2.),st=(fract(a/aw)-.5)*aw*length(p);
  float inside=step(R,q.x);
  float sj=(n2(vec2(length(p)*9.,k*4.+s))-.5)*.07;
  float ws=.013+.02*H_m,ds=(st+sj)/ws,ms=(1.-smoothstep(1.-e/ws,1.+e/ws,abs(ds)))*inside;
  float fog=exp(-dz*.145)*smoothstep(-.15,.55,dz);
  d=clamp(d,-1.,1.);
  float lit=.16+1.0*pow(max(nz*.75-d*.55,0.),1.5),spc=pow(max(nz*.86-d*.40,0.),22.);
  vec3 base=mix(ink,ac,step(.72,h1(k*1.7+side)));
  vec3 c1=base*(lit*(.75+1.5*v)+.12)+vec3(1.)*spc*.8;
  vec3 c2=mix(ink,gr,.35)*(.30+.55*sqrt(max(1.-ds*ds,0.)))*.8;
  // wall panels between the beams
  float wall=inside*smoothstep(R+.75,R,q.x);
  float pan=n2(vec2(a*5.+k*3.,length(p)*5.-tm));
  vec3 c3=gr*(.05+.26*pan*pan)*(.6+.9*H_l);
  float am=m*fog,as=ms*fog*.9,aw3=wall*.16*fog;
  col+=(1.-cov)*am*c1;cov+=(1.-cov)*m*smoothstep(-.15,.55,dz);
  col+=(1.-cov)*as*c2;cov+=(1.-cov)*ms*.85*smoothstep(-.15,.55,dz);
  col+=(1.-cov)*aw3*c3*5.;cov+=(1.-cov)*wall*.10;
  col+=(1.-cov)*base*exp(-abs(q.x-R)*22.)*.10*fog*(.4+1.6*v);
 }
 col+=(1.-cov)*gr*.10*(.6+H_l);
 col=1.-exp(-col*1.75);
 vec2 q=rot(.014*sin(tm*.8))*uv*.968;vec3 pv=H_prev(q*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;
 col=max(col,pv*.66-.02);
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
