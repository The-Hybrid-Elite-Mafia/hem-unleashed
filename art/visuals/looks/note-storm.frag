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
// Note Storm: metal music notes in a tornado around a twisting road of sheet music.
float tm,z0,tw0;
vec2 path(float z){return vec2(1.5*sin(z*.13)+.5*sin(z*.29),1.2*sin(z*.11+1.)+.4*sin(z*.23));}
float twist(float z){return 2.6*sin(z*.125)+.9*sin(z*.27+2.);}
float low(float z){float q=max(z-z0-.8,0.);return .80+.024*q*q;}   // the road corkscrews wider the further off it is
float cap(vec3 p,float x,float a,float b,float r){p.x-=x;p.y-=clamp(p.y,a,b);return length(p)-r;}
float head(vec3 p){p.xy=rot(-.42)*p.xy;float k=length(p/vec3(1.3,.88,.66));return (k-.34)*.68;}
float note(vec3 p,float ty){
 p+=vec3(.55*step(.45,ty)+.12,.72,0.);
 float d=min(head(p),cap(p,.38,.08,1.55,.055));
 if(ty<.45){vec3 q=p-vec3(.40,1.52,0.);float k=clamp(-q.y/1.05,0.,1.);q.x-=.52*sin(k*2.3);d=min(d,(length(vec2(q.x*(1.-.35*k),q.z*1.4))+max(abs(q.y+.52)-.52,0.)-.085*(1.15-k))*.7);}
 else{vec3 q=p-vec3(1.25,.18,0.);d=min(d,min(head(q),cap(q,.38,.08,1.55,.055)));
  vec3 b=p-vec3(1.005,1.60,0.);b.y-=b.x*.145;b=abs(b)-vec3(.68,.13,.09);float bm=length(max(b,0.))+min(max(b.x,max(b.y,b.z)),0.)-.02;d=min(d,bm);
  if(ty>.78){b=p-vec3(1.005,1.24,0.);b.y-=b.x*.145;b=abs(b)-vec3(.66,.09,.08);d=min(d,length(max(b,0.))-.02);}}
 return d;
}
const float DZ=1.25;
float map(vec3 p,out vec3 id){
 vec2 c=p.xy-path(p.z);id=vec3(0);
 // the tornado
 float k=floor(p.z/DZ),r=length(c),n=9.;
 float a=atan(c.y,c.x)+tm*(1.15+.45*h1(k+3.))+k*.83+.25*sin(tm*.6+k*.4);
 float w=TAU/n,s=floor(a/w),f=(fract(a/w)-.5)*w;s=mod(s,n);
 float h=h2(vec2(s,k)+.7),hh=h2(vec2(k,s)+4.1);
 float lo=band(.006+.22*h);
 float R=1.40+1.9*hh*hh+.35*h-.30*lo+.25*sin(tm*1.7+k+s*2.);
 float sz=(.25+.13*h+.11*lo)*(.72+.17*R);
 R*=1.+.050*max((k+.5)*DZ-z0,0.);sz*=1.+.030*max((k+.5)*DZ-z0,0.);
 vec3 q=vec3(r*sin(f),r*cos(f)-R,p.z-(k+.5)*DZ);
 float far=length(q)-1.45*sz,gap=min(.5*DZ-abs(p.z-(k+.5)*DZ),r*(.5*w-abs(f)))+.10,d;
 if(far>.45)d=far;else{
 float a1=tm*(.8+h)+h*9.,a2=.8*sin(tm*(.9+.5*hh)+hh*20.);
 q.xz=rot(a1)*q.xz;q.xy=rot(a2+s)*q.xy;
 d=note(q/sz,h2(vec2(k*1.3,s*2.1)))*sz;}
 d=min(d,max(gap,.10));
 if(h1(s*3.1+k*7.7)<.10)d=max(gap,.12);
 id=vec3(1.,s,k);
 // the road
 vec2 e=rot(twist(p.z)-tw0)*c;
 float wv=.05*sin(p.z*2.1-tm*5.)*(.4+1.6*H_m);
 vec2 b=abs(vec2(e.x,e.y+low(p.z)+wv))-vec2(1.02,.018);
 float rd=(length(max(b,0.))+min(max(b.x,b.y),0.))*.62;
 if(rd<d){d=rd;id=vec3(2.,e.x,0.);}
 return d;
}
vec3 sky(vec3 d){
 float r=length(d.xy),a=atan(d.y,d.x+1e-5);
 float s=a*2.+tm*.8+2.4/(r+.25);
 float v=.5+.5*sin(s+1.6*sin(r*5.-tm)),w=.5+.5*sin(s*1.5-tm*.6+3.*r+1.3*sin(a*3.));
 vec3 c=mix(vec3(.10,.01,.30),vec3(.0,.13,.34),w);c=mix(c,vec3(.62,.05,.20),v*v*.7);
 return c*(.16+.95*v*w)*(.45+1.1*H_l)*smoothstep(.0,.25,r);
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*4.4;tw0=twist(z0+1.2);
 vec3 ro=vec3(path(z0)+vec2(.18*sin(tm*.7),.10*cos(tm*.9)+.05),z0);
 vec3 f=normalize(vec3(path(z0+3.2)-path(z0-.6),3.8)+vec3(0.,-.18,0.)),r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);
 uv=rot(.30*sin(tm*.41)+.16*sin(tm*.9))*uv;
 vec3 rd=normalize(uv.x*r+uv.y*u+(1.02-.10*H_k)*f);
 float t=.15,d=1.;vec3 id=vec3(0);bool hit=false;vec3 g=vec3(0);
 for(int i=0;i<64;i++){d=map(ro+rd*t,id);if(d<.0016*t+.0012){hit=true;break;}
  if(id.x>1.5&&abs(id.y)<1.02)g+=vec3(.1,.5,1.)*exp(-d*14.)*.010;
  t+=clamp(d*.90,.014,.95);if(t>20.)break;}
 vec3 bg=sky(rd),col=bg;
 if(hit&&t<20.){
  vec3 p=ro+rd*t;vec3 w;float e=.0025+.001*t;
  vec3 n=normalize(vec3(map(p+vec3(e,0,0),w)-d,map(p+vec3(0,e,0),w)-d,map(p+vec3(0,0,e),w)-d));
  vec3 R=reflect(rd,n);float fr=pow(1.-max(dot(n,-rd),0.),4.);
  if(id.x<1.5){
   float pk=h2(id.yz+2.3),snd=band(.006+.22*h2(id.yz+.7));
   vec3 b=pk<.17?vec3(1.,.55,.07):pk<.34?vec3(.02,.55,1.):pk<.5?vec3(1.,.05,.30):pk<.66?vec3(.42,.12,1.):pk<.83?vec3(1.,.22,.03):vec3(.05,1.,.50);
   float L1=smoothstep(.80,.98,dot(R,normalize(vec3(-.45,.75,-.45)))),L2=smoothstep(.70,.95,dot(R,normalize(vec3(.75,.15,-.5)))),L3=smoothstep(.55,.95,-R.y);
   float hz=smoothstep(-.12,.10,R.y)*smoothstep(.55,.10,R.y);
   col=b*(.05+.30*max(dot(n,normalize(vec3(-.4,.7,-.6))),0.))+(b+.25)*L1*1.9+b*L2*1.3+b.zxy*L3*.45+b*hz*.55+b*fr*.9;
   col+=b*(snd*snd*.9+.35*H_k*snd);
  }else{
   vec2 c=p.xy-path(p.z);float x=(rot(twist(p.z)-tw0)*c).x,px=t*2./min(u_resolution.x,u_resolution.y);
   float l=abs(fract(x/.40+.5)-.5)*.40,lw=.011+px*.55;
   float ln=smoothstep(lw+px,lw-px*.3,l)*step(abs(x),.95);
   float br=smoothstep(.022+px,.012,abs(fract(p.z/5.)-.5)*5.)*step(abs(x),.82);
   float ed=smoothstep(.05,.02,abs(abs(x)-.98));
   // notes printed on the road, lit when their pitch plays
   float zc=floor(p.z/.85),ho=h1(zc+5.),yy=(floor(ho*8.)-3.5)*.20;vec2 q=vec2(x-yy,(fract(p.z/.85)-.5)*.85);
   vec2 q2=rot(.45)*q.yx;float hd=smoothstep(1.+px*9.,.86,length(q2/vec2(.145,.098)));
   float st=step(abs(q.y-.12),.014+px*.5)*step(0.,q.x*sign(-yy+.01))*step(abs(q.x),.52);
   float hot=band(.01+.2*ho);
   vec3 nc=hue(ho*1.3+.05*tm);nc=mix(nc,nc*nc,.5);
   vec3 li=mix(vec3(.10,.55,1.),vec3(1.,.20,.55),.5+.5*sin(p.z*.35-tm*1.4));
   float pulse=pow(.5+.5*sin(p.z*1.3-tm*7.),8.);
   col=vec3(.008,.010,.030)+bg*.35+sky(R)*.35;
   col+=li*ln*(.75+.9*H_l+1.5*pulse*H_b*smoothstep(2.,7.,t))*mix(.45,1.,smoothstep(.5,3.5,t))+li*br*.7*smoothstep(.8,4.,t)+li*ed*1.3+(nc*(.7+2.4*hot)+.12)*max(hd,st*.8)*mix(.35,1.,smoothstep(.6,3.5,t))+vec3(.5,.7,1.)*fr*.25;
  }
  col=mix(col,bg*.7,1.-exp(-t*t*.0055));
 }
 col+=g*(.5+.8*H_l);
 // sparks spun round by the storm
 for(int i=0;i<2;i++){float k=float(i),q=fract(tm*.38+k*.5);vec2 s=rot(tm*.7+k)*uv*(3.4-3.*q)*2.6+k*9.;vec2 c=floor(s);float h=h2(c+floor(tm*.38+k*.5)*7.);vec2 o=fract(s)-.5-.3*vec2(h-.5,h2(c.yx)-.5);
  col+=step(.86,h)*hue(h*9.)*.0018/(dot(o,o)+.0018)*q*(1.-q)*2.6*(.25+2.*H_h);}
 col=1.-exp(-col*1.75);float l=dot(col,vec3(.3,.5,.2));col=max(mix(vec3(l),col,1.2),0.);
 H_out=vec4(min(col,1.),1.);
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
