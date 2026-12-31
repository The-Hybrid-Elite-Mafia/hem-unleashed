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
// Crystal Cave: flying through a cave packed with giant glowing gems that light up from the inside.
float tm;
vec2 path(float z){return vec2(.9*sin(z*.23)+.4*sin(z*.51),.7*sin(z*.19+1.)+.3*sin(z*.43));}
float gem(vec3 p,float L,float R){ // a pointed six sided stone growing along +y
 vec3 q=p;q.xz=abs(q.xz);float hx=max(q.x*.866+q.z*.5,q.z)-R;float tip=(max(q.x*.866+q.z*.5,q.z)*.80+(p.y-L)*.60);return max(max(hx,tip),-p.y-.6);}
float map(vec3 p,out vec3 id){
 vec2 c=p.xy-path(p.z);float r=length(c),a=atan(c.y,c.x);float wall=2.15+.28*sin(a*3.+p.z*.8)+.18*sin(a*5.-p.z*1.3)-r;id=vec3(0.);float best=wall*.75;
 for(int j=0;j<2;j++){float fj=float(j),DZ=1.25-.45*fj,N=7.+4.*fj,k=floor(p.z/DZ+fj*.5),w=TAU/N;float a2=a+k*.9+fj*.4,s=floor(a2/w);float h=h2(vec2(mod(s,N),k+fj*41.)),g=h2(vec2(k,mod(s,N)+fj*23.));
  float ca=(s+.5)*w-k*.9-fj*.4+.25*(h-.5)*w;vec2 dir=vec2(cos(ca),sin(ca));vec3 q=vec3(c,p.z-(k+.5-fj*.5)*DZ-(g-.5)*.25);vec2 l=vec2(dot(q.xy,dir),dot(q.xy,vec2(-dir.y,dir.x)));
  float lv=band(.006+.20*h);vec3 e=vec3(l.y,2.35-l.x,q.z);float t1=(g-.5)*1.0,t2=(h-.5)*1.1;e.xy=rot(t1)*e.xy;e.zy=rot(t2)*e.zy;e.xz=rot(h*6.)*e.xz;float L=(.55+1.05*g*g)*(1.-.35*fj)*(1.+.16*lv),R=(.13+.15*h)*(1.-.25*fj);
  float d=gem(e,L,R)*.80;float sw=min(.5*DZ-abs(q.z),r*(.5*w-abs(fract(a2/w)-.5)*w))+.16;d=min(d,max(sw,.10));if(d<best){best=d;id=vec3(1.+fj,h,e.y/L);}}
 return best;}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float z0=tm*1.45;vec3 ro=vec3(path(z0),z0),f=normalize(vec3(path(z0+2.2)-path(z0-.4),2.6)),r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);uv=rot(.4*sin(tm*.21)+.05*tm)*uv;vec3 rd=normalize(uv.x*r+uv.y*u+.92*f);
 float t=.1,d=1.;vec3 id=vec3(0.);bool hit=false;vec3 gl=vec3(0.);for(int i=0;i<68;i++){d=map(ro+rd*t,id);if(d<.0016*t+.001){hit=true;break;}if(id.x>.5)gl+=hue(id.y*2.3+tm*.03)*exp(-d*9.)*.012*(.3+2.2*band(.006+.20*id.y));t+=clamp(d*.92,.010,.6);if(t>15.)break;}
 vec3 fog=mix(hue(.60+tm*.02),hue(.85+tm*.02),.5+.5*sin(tm*.3));fog=fog*fog*.16;vec3 col=fog;
 if(hit){vec3 p=ro+rd*t,w;float e=.002+.001*t;vec3 n=normalize(vec3(map(p+vec3(e,0,0),w)-d,map(p+vec3(0,e,0),w)-d,map(p+vec3(0,0,e),w)-d));vec3 L=normalize(ro+f*2.+u*.6-p);float df=max(dot(n,L),0.),fr=pow(1.-max(dot(n,-rd),0.),3.);vec3 R=reflect(rd,n);
  if(id.x<.5){float k=n2(p.xy*3.+p.z)*.6+n2(p.yz*7.)*.4;col=mix(vec3(.05,.045,.07),fog*2.2,.5)*(.25+.9*df)*(.4+k)+hue(p.z*.12+tm*.03)*.10*(.4+1.5*H_b)*k;}
  else{float lv=band(.006+.20*id.y);vec3 K=hue(id.y*2.3+tm*.03),K2=hue(id.y*2.3+.16+tm*.03);K=mix(K,K*K,.55);K2=mix(K2,K2*K2,.4);
   // what you see bent through the stone
   vec3 T=refract(rd,n,.66);float in1=.5+.5*sin(dot(p+T*.7,vec3(7.,5.,6.))),in2=.5+.5*sin(dot(p+T*1.3,vec3(-5.,9.,4.))+1.);float fc=pow(in1*in2,2.);
   col=mix(K,K2,in1)*(.13+.35*df+.75*fc)+K*lv*(1.1+.7*id.z)+K2*fr*.95+vec3(1.)*(smoothstep(.90,.97,dot(R,L))*.95+smoothstep(.86,.95,dot(R,normalize(r+u)))*.35)+K*.30*smoothstep(.4,1.,id.z);}
  col=mix(fog,col,exp(-t*t*.0135));}
 col+=gl;
 for(int i=0;i<2;i++){float k=float(i);vec2 s=uv*(5.+4.*k)*(1.)+vec2(tm*.2*(k-.5),-tm*.25);vec2 si=floor(s);float h=h2(si+k*9.);col+=mix(vec3(1.),hue(h*5.),.5)*step(.80,h)*smoothstep(.05,.0,length(fract(s)-.5-.3*vec2(sin(tm+h*30.),cos(tm*.7+h*20.))))*(.15+1.*H_h);}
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
