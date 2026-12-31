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
// Glow Woods: drifting through a dark forest where the mushrooms, eyes and fireflies all light up to the music.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,asp=u_resolution.y/min(u_resolution.x,u_resolution.y);
 vec3 cA=hue(tm*.016+.45),cB=hue(tm*.016+.78),cC=hue(tm*.016+.10);
 float ly=uv.y/asp;vec3 col=mix(cA*.50,cB*.34,.5+.5*sin(uv.x*1.2+tm*.2+ly))*(.55+.5*H_l)*exp(-pow(ly-.05,2.)*2.2)+vec3(.01,.02,.05);
 // big moon behind the trees
 vec2 mo=uv-vec2(.25*sin(tm*.11),.55*asp);float md=length(mo);col+=mix(cC,vec3(1.),.35)*(smoothstep(.36,.345,md)*(.75-.25*n2(mo*9.))+exp(-max(md-.34,0.)*3.5)*.35);
 for(int L=0;L<6;L++){float f=float(L),dp=(f+1.)/6.;float sc=mix(3.6,.62,dp),sp=tm*(.10+.42*dp*dp);
  vec2 p=uv*sc+vec2(sp*2.2+f*13.7,0.);p.y-=(.10+.10*dp)*sin(tm*.4+f);
  vec3 fog=mix(cA,cB,fract(f*.37))*(.42*(1.-dp)+.03);
  // trunks with bent limbs
  float best=0.,rim=0.;
  for(int j=-1;j<=1;j++){float id=floor(p.x/1.25)+float(j),h=h1(id*1.7+f*31.),g=h1(id*3.1+f*17.);if(h<.22)continue;float cx=(id+.2+.6*g)*1.25,y=p.y;
   float x=p.x-cx-.16*sin(y*.9+h*9.)-.05*sin(y*2.7+g*20.+tm*.5)-.03*n2(vec2(y*4.,id));float w=.10+.13*h+.20*exp(-(y+2.3*asp*sc*.42)*1.6);w=min(w,.5);
   float d=abs(x)-w;
   for(int b=0;b<4;b++){float bf=float(b),yb=-.6+bf*.85+h1(id+bf*7.+f)*.7,sd=mod(bf+floor(h*9.),2.)*2.-1.;vec2 q=vec2(x*sd,y-yb);if(q.x>0.){float lean=q.x*(.65+.4*h1(id*bf+2.))+.12*sin(q.x*5.+tm*.8+bf);d=min(d,max(abs(q.y-lean)-.075*exp(-q.x*1.1),q.x-1.5));}}
   float s=2.5*sc/min(u_resolution.x,u_resolution.y);best=max(best,smoothstep(s,-s,d));rim=max(rim,smoothstep(.055,.0,abs(d+.02))*step(d,.01)*step(0.,x*(cx*0.+1.)));}
  vec3 tree=fog*.45+vec3(.004,.006,.014);
  col=mix(col,tree+cC*rim*.20*dp,best);
  // eyes in the dark that blink
  vec2 e=vec2(p.x/1.9,p.y/1.5);vec2 ei=floor(e);float eh=h2(ei+f*5.);if(eh>.80&&L>1&&L<5){vec2 q=(fract(e)-.5)*vec2(1.9,1.5)-vec2(eh-.9,.0)*2.;float bl=smoothstep(.02,.15,abs(sin(tm*.7+eh*50.)));q.x=abs(q.x)-.085;q.y/=max(bl,.05);float ed=length(q*vec2(1.,1.35));vec3 ec=hue(eh*7.);col=mix(col,ec*1.5,smoothstep(.045,.035,ed));col=mix(col,vec3(0.),smoothstep(.016,.010,length(q*vec2(2.2,.7))));col+=ec*exp(-ed*16.)*.4;}
  // ground
  float gy=-asp*sc*(.96-.42*(1.-dp))+.16*sin(p.x*1.1+f)+.10*n2(vec2(p.x*3.,f));float gd=p.y-gy;float s=2.5*sc/min(u_resolution.x,u_resolution.y);
  float gm=smoothstep(s,-s,gd-.10*pow(abs(sin(p.x*17.+sin(p.x*5.)*3.)),5.)*(.6+.4*sin(p.x*3.+tm)));col=mix(col,fog*.35+vec3(.003,.008,.012),gm);
  // mushrooms
  for(int k=0;k<2;k++){float kf=float(k),c=p.x/.62+kf*.5,id=floor(c),h=h1(id*2.3+f*11.+kf*77.);if(h<.40)continue;float lv=band(.006+.22*h1(id*5.+f+kf*3.)),H=(.16+.40*h*h)*(1.+.12*lv),x=(fract(c)-.5)*.62;x-=.04*sin(tm+h*30.)*max(gd,0.)*3.;
   vec2 q=vec2(x,gd-H+.04);vec3 mc=hue(h*3.7+f*.13+tm*.02);mc=mix(mc,mc*mc,.45);
   float st=smoothstep(s,-s,abs(x)-.022-.02*exp(-gd*9.))*step(-.06,gd)*step(gd,H);col=mix(col,mc*.45+.18*dp,st);
   float cw=.10+.13*h;vec2 cq=q/vec2(cw,cw*.78);float cd=length(cq);float cap_=smoothstep(1.+s/cw,1.-s/cw,cd)*smoothstep(-.12,-.02,cq.y+.10*cos(cq.x*2.));
   float spot=smoothstep(.24,.16,length(fract(cq*1.9+h*5.)-.5));vec3 cc=mc*(.40+.55*cq.y+1.5*lv)+mix(mc,vec3(1.),.7)*spot*.55;
   col=mix(col,cc*(.45+.65*dp),cap_);col+=mc*exp(-length(q)*(7.5))*(.10+.95*lv)*dp;}
 }
 // fireflies
 for(int i=0;i<16;i++){float f=float(i),h=h1(f*3.3+1.),g=h1(f*7.7+2.);vec2 o=vec2(1.15*sin(tm*(.23+.3*h)+f*2.1)+.2*sin(tm*1.3+f),asp*(.95*sin(tm*(.17+.22*g)+f*1.3)-.1)+.1*cos(tm*1.7+f));float d=length(uv-o),gl=(.35+.65*sin(tm*(1.5+2.*h)+f*4.)*sin(tm*(1.5+2.*h)+f*4.))*(.45+1.6*band(.02+.012*f));vec3 c=mix(vec3(1.,.85,.35),hue(h*2.),.6);col+=c*(.00065/(d*d+.0003))*gl*.6;}
 col=1.-exp(-col*2.0);H_out=vec4(clamp(col,0.,1.),1.);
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
