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
// Shroom Trip: flying between giant glowing mushrooms, under their caps and over their tops, with spores pouring off on every hit.
float tm,z0;const float CX=4.3,CZ=3.7;
float road(float z){return 1.5*sin(z*.16)+.6*sin(z*.37);}
float smin(float a,float b,float k){float h=max(k-abs(a-b),0.)/k;return min(a,b)-h*h*k*.25;}
float ground(vec2 p){return -1.55+.32*sin(p.x*.7+1.)*sin(p.y*.55)+.12*sin(p.x*1.9+p.y*1.3);}
// one mushroom standing on y=0. part: 1 stem, 2 cap top, 3 gills
float shroom(vec3 p,float H,float R,float h,float b,out float part,out vec2 q){
 float y=clamp(p.y/H,0.,1.1);vec2 bend=vec2(sin(h*40.),cos(h*31.))*.22*H*y*y+.07*H*y*vec2(sin(tm*.9+h*20.),cos(tm*.7+h*17.));
 vec3 c=p;c.xz-=bend;float r=length(c.xz);
 float w=R*(.15+.10*exp(-y*4.)+.05*y*y)+.012*sin(atan(c.z,c.x)*9.);
 float st=max(abs(r-0.)-w,max(-p.y-.4,p.y-H));
 // skirt
 float sy=(c.y-H*.70);st=smin(st,length(vec2(max(r-w*1.25,0.),sy+.35*max(r-w,0.)))-.035,.08);
 // cap: a dome cut off underneath, squashed when its note hits
 float sq=1.+.20*b;vec3 k=c-vec3(0.,H-.06*R,0.);k.y/=(.70+.25*fract(h*7.3))/sq;k.xz/=sq;
 float lip=.05*R*sin(atan(k.z,k.x)*(5.+floor(h*4.))+h*9.);float dome=length(k)-R;float under=-(k.y-lip+.10*R-.22*(r/R)*(r/R)*R*.6);
 float cap_=max(dome,under)*.72;
 q=vec2(atan(c.z,c.x),r/R);part=1.;if(cap_<st){part=under>dome?3.:2.;}
 return min(st,cap_);
}
float map(vec3 p,out vec4 id,out vec2 q){
 float g=p.y-ground(p.xz);id=vec4(0.);q=p.xz;float best=g*.8;
 vec2 c=floor(p.xz/vec2(CX,CZ));
 for(int j=0;j<2;j++)for(int i=0;i<2;i++){
  vec2 o=c+vec2(i,j)-step(fract(p.xz/vec2(CX,CZ)),vec2(.5));float h=h2(o+3.),m=h2(o.yx+17.);
  vec2 ce=(o+.5+vec2(h-.5,m-.5)*.30)*vec2(CX,CZ);float H=1.1+4.9*h*h+.6*m,R=(.62+.75*m)*(.75+.65*h);
  float lane=ce.x-road(ce.y);ce.x+=sign(lane+.001)*max(R*1.0+.55-abs(lane),0.);
  vec3 s=p-vec3(ce.x,ground(ce),ce.y);float bound=length(vec2(max(length(s.xz)-R*1.35,0.),max(s.y-H-R*1.1,0.)));
  if(bound>.5){best=min(best,bound+.05);continue;}
  float pt;vec2 qq;float b=band(.006+.20*h);float d=shroom(s,H,R,h,b,pt,qq);if(d<best){best=d;id=vec4(pt,h,b,m);q=qq;}
 }
 return best;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*2.3;
 float up=.15+2.3*(.5+.5*sin(tm*.29))+.2*sin(tm*.71);
 vec3 ro=vec3(road(z0),up,z0),ta=vec3(road(z0+3.5)+.5*sin(tm*.4),1.75+1.35*sin(tm*.29+.7),z0+3.5),f=normalize(ta-ro),r=normalize(cross(vec3(.30*sin(tm*.37),1.,0.),f)),u=cross(f,r);
 vec3 rd=normalize(uv.x*r+uv.y*u+.92*f);
 vec3 cA=hue(tm*.02+.55),cB=hue(tm*.02+.85),cC=hue(tm*.02+.15);
 // breathing sky
 float sa=atan(rd.x,rd.y+.4),sr=length(rd.xy);float wv=sin(sa*5.+4.*n2(rd.xy*3.+tm*.15)-tm*.6)+sin(sr*13.-tm*1.6+3.*n2(rd.xy*4.-tm*.1));
 vec3 sky=mix(cA,cB,.5+.25*wv);sky=sky*sky*(.22+.18*H_l)+cC*.10*smoothstep(.5,-.2,rd.y);
 vec2 sp=rd.xy/max(rd.z,.25)*17.;vec2 si=floor(sp);float sh=h2(si);sky+=hue(sh*5.)*step(.84,sh)*smoothstep(.13,.0,length(fract(sp)-.5))*(.5+.5*sin(tm*2.5+sh*60.))*smoothstep(.0,.3,rd.y);
 float t=.15,d=1.;vec4 id=vec4(0.);vec2 q=vec2(0.);bool hit=false;vec3 gl=vec3(0.);
 for(int i=0;i<74;i++){d=map(ro+rd*t,id,q);if(d<.0022*t+.001){hit=true;break;}
  if(id.x>1.5)gl+=hue(id.y*2.7+tm*.03)*exp(-d*6.)*.022*(.25+1.5*id.z);
  t+=clamp(d*.88,.012,1.1);if(t>24.)break;}
 vec3 fog=mix(cA,cB,.5+.5*sin(tm*.2+rd.x*2.));fog=fog*fog*.30+sky*.45;vec3 col=sky;
 if(hit){vec3 p=ro+rd*t;float e=.003+.0015*t;vec4 w;vec2 z;
  vec3 n=normalize(vec3(map(p+vec3(e,0,0),w,z)-d,map(p+vec3(0,e,0),w,z)-d,map(p+vec3(0,0,e),w,z)-d));
  vec3 L=normalize(vec3(.45*sin(tm*.3),.85,-.35));float df=max(dot(n,L),0.),fr=pow(1.-max(dot(n,-rd),0.),3.),sp2=pow(max(dot(reflect(rd,n),L),0.),30.);
  vec3 K=hue(id.y*2.7+tm*.03),K2=hue(id.y*2.7+.36+tm*.03);K=mix(K,K*K,.6);K2=mix(K2,K2*K2,.4);float b=id.z;
  if(id.x<.5){ // moss with rings of light running through it
   float rg=.5+.5*sin(length(p.xz-vec2(road(z0+4.),z0+4.))*3.2-tm*4.);vec3 m=mix(cA,cC,n2(p.xz*1.3));m=m*m;
   col=m*(.10+.28*df)*(.6+.6*n2(p.xz*7.))+mix(cB,cC,rg)*pow(rg,8.)*(.14+.45*H_b);
   vec2 g=p.xz*3.2;vec2 gi=floor(g);float gh=h2(gi);col+=hue(gh*6.)*step(.80,gh)*smoothstep(.20,.04,length(fract(g)-.5))*(.25+.7*H_h)*exp(-t*.2);
  }else if(id.x<1.5){ // stem
   float st=.5+.5*sin(q.x*14.+p.y*1.5);col=mix(vec3(.95,.90,.82),K2,.45)*(.16+.55*df)*(.75+.25*st)+K*.22*(1.+2.*b)+K2*fr*.45;
  }else if(id.x<2.5){ // cap top: spots and slow liquid stripes
   float v=q.y,sw=sin(v*9.+2.*sin(q.x*3.+tm*.6)-tm*1.2);vec3 c=mix(K,K2,smoothstep(-.25,.25,sw)*.65);
   float rr=floor(v*4.2),nn=max(rr*5.+1.,1.),aa=q.x/TAU*nn+rr*.37;vec2 s=vec2((fract(aa)-.5)*TAU*max(v,.08)/nn,(fract(v*4.2)-.5)/4.2);float sz=.050+.030*h1(floor(aa)+rr*7.+id.y*50.);float spt=smoothstep(sz+.012,sz-.012,length(s));
   c=mix(c,vec3(1.,.97,.90),spt*.92);col=c*(.16+.75*df)+vec3(1.)*sp2*.45+K2*fr*.65+c*(.18+b*.85);
  }else{ // gills, lit from inside
   float gi=.5+.5*sin(q.x*46.);col=mix(K2*.35,mix(K2,vec3(1.,.9,.7),.45),gi*gi)*(.60+1.35*b+.25*H_k)*(.50+.65*q.y);
  }
  col=mix(fog,col,exp(-t*t*.0060));
 }
 col+=gl;
 // spores drifting past
 for(int i=0;i<3;i++){float k=float(i);vec2 s=rot(.4*k)*uv*(3.2+2.2*k)+vec2(.5*sin(tm*.3+k*2.)+f.x*2.,-tm*(.35+.18*k));vec2 si2=floor(s);float h=h2(si2+k*13.);vec2 o=fract(s)-.5-.34*vec2(sin(tm*.9+h*40.),cos(tm*.7+h*23.));float R=.018+.030*h1(h*77.);col+=mix(hue(h*4.),vec3(1.,.95,.7),.35)*step(.52,h)*(smoothstep(R,R*.3,length(o))*.65+exp(-length(o)*15.)*.20)*(.30+.9*band(.02+.15*h));}
 col=1.-exp(-col*1.95);H_out=vec4(clamp(col,0.,1.),1.);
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
