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
void H_groove(){float g=min(K_SHAKE,2.);H_A=0.;H_S=g*0.*u_move.y;H_Z=max(1.-g*(.045*u_move.z),.5);}
vec2 H_mv(vec2 p){return H_rot(p,H_A+H_S*exp(-length(p)*.9))*H_Z;}
vec2 H_vm(vec2 p){p/=H_Z;return H_rot(p,-H_A-H_S*exp(-length(p)*.9));}
vec2 H_in(vec2 p){p=H_rot(p,K_SPIN*H_t)*K_ZOOM;return H_rot(p,K_TWIST*exp(-length(p)*.9));}
vec2 H_un(vec2 p){p=H_rot(p,-K_TWIST*exp(-length(p)*.9));return H_rot(p/K_ZOOM,-K_SPIN*H_t);}
vec3 H_hue(vec3 c,float s){float v=max(c.r,max(c.g,c.b)),n=min(c.r,min(c.g,c.b)),d=v-n;if(d<.002)return c;
 float h=v==c.r?(c.g-c.b)/d:v==c.g?2.+(c.b-c.r)/d:4.+(c.r-c.g)/d;h=mod(h/6.+s,1.);
 vec3 k=clamp(abs(fract(h+vec3(1.,.6666667,.3333333))*6.-3.)-1.,0.,1.);return n+d*k;}
float H_turn(vec2 p){return K_HUE+K_SPREAD*length(p)+K_DRIFT*H_t;}


const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Butterfly Garden 3D: drifting low through a flower meadow at sundown with a cloud of painted butterflies all round. Their wings beat with the song.
float tm,mt;vec3 cA,cB,KL;vec4 gI;
vec4 wing(vec2 p,float h,float lv){ // p.x>=0 is out from the body
 float a=atan(p.y,p.x+1e-4),r=length(p);float up=.92*pow(max(cos((a-.70)*1.35),0.),.55)*(1.+.05*sin(a*17.+h*9.)),lo=.66*pow(max(cos((a+.78)*1.55),0.),.6)*(1.+.08*sin(a*13.+h*5.));
 bool U=r<up;float R=max(up,lo);if(r>R||p.x<0.)return vec4(0.);float x=U&&a>-.12?r/up:r/max(lo,.01);if(x>1.){x=r/up;}
 vec3 A=hue(h*5.1+tm*.02),B=hue(h*5.1+.22+.25*fract(h*7.)+tm*.02),C=hue(h*5.1+.55+tm*.02);A=mix(A,A*A,.5);
 vec3 c=mix(B,A,smoothstep(.15,.75,x));float v=abs(sin(a*(U?11.:9.)+.6*sin(r*6.)));c*=.35+.75*smoothstep(.02,.22,v);
 float ey=length(p-(a>-.12?vec2(.50,.44):vec2(.34,-.30)));c=mix(c,C,smoothstep(.14,.12,ey));c=mix(c,vec3(.02),smoothstep(.09,.075,ey));c=mix(c,vec3(1.),smoothstep(.04,.03,length(p-(a>-.12?vec2(.48,.47):vec2(.32,-.28)))));
 float ed=smoothstep(.80,.90,x);float dt=smoothstep(.30,.2,length(vec2(fract(a*5.5)-.5,(x-.93)*7.)));c=mix(c,vec3(.015,.012,.03),ed);c=mix(c,mix(vec3(1.),C,.4),ed*dt);
 return vec4(c*(.55+.55*x+1.1*lv),smoothstep(1.,.985,x));}

float gy(vec2 p){return .30*n2(p*.45)+.07*n2(p*1.7)-.18;}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
vec3 fc(float h){vec3 k=hue(.88+.62*fract(h*3.7+tm*.003));return mix(k,k*k,.6);}
// one flower head, opening a little when its note plays. s picks the kind
float head(vec3 q,float R,float s,float o,out float part){
 float r=length(q.xz),a=atan(q.z,q.x),n=floor(5.+4.*fract(s*7.));float d=1e3;part=0.;
 for(int i=0;i<2;i++){float f=float(i);float w=abs(cos(a*n*.5+f*1.5708+s*9.));float L=R*(1.-.22*f)*(.42+.58*pow(w,.38+.4*fract(s*3.)));float cup=mix(.95,.25,o)*(1.+.7*f);float y=q.y-cup*r*r/R-.05*R*f+.035*R*(1.-w)+.03*R*sin(r/R*9.+a*n);float e=max(abs(y)-.012*R-.004,r-L)*.62;if(e<d){d=e;part=1.+f*.3;}}
 float e=length(q-vec3(0.,.05*R,0.))-.20*R-.018*R*sin(a*17.+r*90.)*sin(q.y*90./R*.3);if(e<d){d=e;part=2.;}return d;}
// 1 grass 2 stem 3 petal 4 heart 5 earth 6 leaf
float map(vec3 p,float fine){
 float g=p.y-gy(p.xz),d=g*.8;mt=5.;gI=vec4(0.);
 if(g>1.75)return g-1.55;
 {float c=.78;vec2 id=floor(p.xz/c);float s=h2(id+3.);vec2 o=(id+.5+.30*(vec2(h2(id+7.),h2(id+13.))-.5))*c;vec2 b2=.5*c-abs(p.xz-(id+.5)*c);float edge=max(min(b2.x,b2.y),0.)+.07;
  if(s>.14){float H=.45+.85*h2(id+19.),R=.15+.13*fract(s*11.);float b=band(.006+.20*fract(s*17.));vec3 q=vec3(p.x-o.x,p.y-gy(o),p.z-o.y);float y=clamp(q.y/H,0.,1.3);vec2 bn=vec2(sin(s*40.),cos(s*31.))*.16*H+.035*H*vec2(sin(tm*.9+o.y*2.+s*9.),cos(tm*.7+o.x*2.));q.xz-=bn*y*y;
   U(d,max(length(q.xz)-.013,q.y-H)*.9,2.);
   {vec3 l=q-vec3(0.,H*.38,0.);l.xz=rot(s*30.)*l.xz;float u=clamp(l.x/.26,0.,1.);float e=max(abs(l.y-.20*u+.22*u*u)-.004,abs(l.z)-.055*sin(3.14159*pow(u,.7))-.001);e=max(e,max(-l.x,l.x-.26))*.7;U(d,e,6.);if(mt==6.)gI=vec4(s,u,l.z,0.);}
   vec3 h=q-vec3(0.,H,0.);h.yz=rot(.45*sin(s*50.)-.25)*h.yz;h.xy=rot(.4*sin(s*70.))*h.xy;float bo=length(h)-R*1.25;if(bo<.12){float pt;float e=head(h,R*(1.+.16*b),s,.25+.75*min(b*1.3,1.),pt);if(e<d){d=e;mt=pt<1.8?3.:4.;gI=vec4(s,length(h.xz)/R,atan(h.z,h.x),b);}}else d=min(d,bo);}
  d=min(d,edge+max(g-1.45,0.));}
 if(fine>.5&&g<.34){for(int j=0;j<2;j++){float f=float(j);float fr=7.5+3.*f;vec2 w=rot(.5+f)*p.xz*fr+f*3.3;vec2 c=floor(w),q=fract(w)-.5;float h=h2(c+f*9.);q-=.5*(vec2(h,h2(c+5.))-.5);float H=.10+.20*h;float u=clamp(g/H,0.,1.);vec2 le=.55*vec2(sin(h*40.),cos(h*31.))*H+.03*vec2(sin(tm*1.1+p.x*2.),cos(tm+p.z*2.));q=q/fr-le*u*u;q=rot(h*6.)*q;float e=length(vec2(max(abs(q.x)-.0085*(1.-u),0.),q.y))-.0028;e=max(e,g-H)*.55;if(e<d){d=e;mt=1.;gI=vec4(h,u,0.,0.);}}}
 return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
vec3 sky(vec3 d){float y=d.y,k=max(dot(d,KL),0.);vec3 c=mix(mix(cA,vec3(1.,.50,.18),.55)*.62,mix(cB,vec3(.05,.08,.30),.45)*.30,smoothstep(-.02,.65,y));float cl=n2(d.xz/(y+.22)*1.1+tm*.02)*.6+n2(d.xz/(y+.22)*2.9-tm*.015)*.4;c+=mix(cA,vec3(1.,.55,.35),.6)*smoothstep(.45,.85,cl)*.38*smoothstep(0.,.25,y);c+=vec3(1.,.70,.36)*(.85*pow(k,22.)+.28*pow(k,4.))+vec3(1.,.88,.62)*smoothstep(.9965,.9985,k)*2.;
 float hl=.055+.045*n2(vec2(atan(d.x,d.z)*5.,1.))+.025*n2(vec2(atan(d.x,d.z)*17.,4.));c=mix(c,mix(cB*.10,vec3(.42,.22,.16),.45)*.5,smoothstep(hl+.004,hl-.004,y));return c;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.009+.05);cB=hue(tm*.009+.25);KL=normalize(vec3(.30+.12*sin(tm*.06),.17,.92));
 float z=tm*.36;vec2 g0=vec2(.5*sin(tm*.13),z);vec3 ro=vec3(g0.x,gy(g0)+1.22+.30*sin(tm*.12+.4),z),ta=vec3(.75*sin(tm*.13+1.),gy(g0+vec2(0.,2.))+1.05+.30*sin(tm*.10+1.3),z+2.6);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.06*sin(tm*.15),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.50*f);
 float t=.04,hit=-1.;for(int i=0;i<72;i++){vec3 p=ro+rd*t;float h=map(p,step(t,2.1));if(h<.0012*t+.0002){hit=t;break;}t+=h*(.90+.04*t);if(t>12.||p.y>3.&&rd.y>0.)break;}
 vec3 sk=sky(rd),col=sk;float T=hit>0.?hit:30.;vec3 lc=mix(cA,vec3(1.,.72,.38),.72)*1.6;
 if(hit>0.){vec3 p=ro+rd*hit;map(p,1.);vec3 n=N(p,.0009+.0010*hit);float m=mt;vec4 I=gI;if(dot(n,rd)>0.)n=-n;float ao=.25+.75*clamp(map(p+n*.12,0.)/.12,0.,1.);float sh=1.;{float s=.05;for(int i=0;i<5;i++){float h=map(p+KL*s,0.);sh=min(sh,6.*h/s);if(sh<.03)break;s+=clamp(h,.06,.45);}sh=clamp(sh,0.,1.);}
  float nv=clamp(dot(n,-rd),0.,1.),fr=pow(1.-nv,5.),df=max(dot(n,KL),0.)*sh,tr=max(dot(-n,KL),0.)*(.35+.65*sh)+.25*pow(max(dot(rd,KL),0.),4.);vec3 R=reflect(rd,n),am=(mix(cB,vec3(.4,.5,.9),.5)*.16)*(.5+.5*n.y)+vec3(.02),al;
  if(m<1.5){al=mix(vec3(.05,.14,.03),vec3(.34,.48,.10),I.y*(.5+.5*I.x));col=al*(am*2.*ao*(.3+.7*I.y)+lc*(df*.7+tr*1.3)*(.25+.75*I.y));}
  else if(m<2.5){al=vec3(.10,.22,.06);col=al*(am*2.*ao+lc*(df+tr*.5));}
  else if(m<3.5){vec3 k=fc(I.x),k2=fc(I.x+.09);al=mix(mix(k2,vec3(1.,.9,.6),.35),k,smoothstep(.15,.75,I.y));al*=.72+.28*smoothstep(.0,.25,abs(sin(I.z*17.+I.y*3.)));al=mix(al,mix(k,vec3(1.),.55),smoothstep(.85,1.05,I.y)*.6);col=al*(am*1.9*ao+lc*(df*.85+tr*1.15))+al*(.06+1.25*I.w)*(.35+.65*smoothstep(1.,.1,I.y));col+=lc*pow(max(dot(R,KL),0.),24.)*.22*sh+sk*fr*.2;}
  else if(m<4.5){al=mix(vec3(.75,.38,.05),vec3(1.,.80,.22),n2(p.xz*160.));col=al*(am*1.8*ao+lc*(df+tr*.4))+al*I.w*.9;}
  else if(m<5.5){al=vec3(.030,.045,.016)*(.6+n2(p.xz*9.));col=al*(am*2.*ao+lc*df);}
  else{al=vec3(.10,.27,.07)*(.8+.4*smoothstep(.004,.0,abs(I.z)-.001));col=al*(am*2.*ao+lc*(df*.8+tr*1.2))+lc*pow(max(dot(R,KL),0.),30.)*.25*sh;}
  col=mix(mix(cA,vec3(1.,.55,.28),.6)*.34+sk*.25,col,exp(-pow(hit*.115,1.7)));}
 // butterflies: flat painted wings on hinges, far ones first
 for(int i=0;i<11;i++){float k=10.-float(i),h=h1(k*3.7+1.),q=h1(k*8.3+2.),D=.95+k*.34;float ph=k*2.4;vec3 b=vec3(ro.x*.6+(.35+.28*D)*sin(tm*(.21+.15*h)+ph)+.10*sin(tm*1.1+k),0.,ro.z+f.z*D+.28*sin(tm*(.33+.1*q)+k));b.y=gy(b.xz)+1.12+.62*q+(.16+.06*D)*sin(tm*(.5+.25*q)+ph*1.7);
  vec3 vel=normalize(vec3((.35+.28*D)*(.21+.15*h)*cos(tm*(.21+.15*h)+ph)*2.2,.18*cos(tm*(.5+.25*q)+ph*1.7),.42+.3*cos(tm*(.33+.1*q)+k)));vec3 sd=normalize(cross(vec3(0.,1.,0.),vel)),up=normalize(cross(vel,sd)+vel*.55);vec3 fw=normalize(cross(sd,up));
  float lv=band(.006+.20*h),S=.235+.075*q;vec3 o=ro-b;float bb=dot(o,rd),cc=dot(o,o)-S*S*1.7;if(bb*bb-cc<0.||-bb<.15)continue;float fl=sin(tm*(5.5+3.5*q)+k*2.),an=.30+.85*fl*(.75+.35*lv);
  float ca=cos(an),sa=sin(an);vec4 best=vec4(0.);float bt=1e3;
  for(int j=0;j<2;j++){float s2=j==0?-1.:1.;vec3 w=sd*s2*ca+up*sa,nn=cross(w,fw);float dn=dot(rd,nn);if(abs(dn)<.02)continue;float tt=-dot(o,nn)/dn;if(tt<.1||tt>T||tt>bt)continue;vec3 v=o+rd*tt;vec2 e=vec2(dot(v,w),dot(v,fw))/S;vec4 c=wing(e,h+.01,lv*.6);if(c.a<.02)continue;if(dn>0.)nn=-nn;
   float dfw=max(dot(nn,KL),0.),trw=max(dot(-nn,KL),0.);vec3 rf=reflect(rd,nn);float ir=dot(rf,vec3(.3,.6,.2));vec3 cc2=c.rgb*(vec3(.22)+lc*(dfw*.55+trw*.75))+c.rgb*lv*.7;cc2+=(.5+.5*cos(6.2831853*(ir*1.6+vec3(.0,.33,.67))))*c.rgb*.45*pow(1.-abs(dn),1.5);cc2+=lc*pow(max(dot(rf,KL),0.),26.)*.55;best=vec4(cc2,c.a);bt=tt;}
  // body and feelers
  {vec3 a0=b-fw*S*.42,a1=b+fw*S*.30;vec3 u1=a1-a0,w0=ro-a0;float A=dot(u1,u1),B=dot(u1,rd),C=dot(u1,w0),Dd=dot(rd,w0),den=max(A-B*B,1e-4);float s=clamp((C-B*Dd)*-1./den*1.,0.,1.);s=clamp((B*Dd-C)/den,0.,1.);float tt=dot(a0+u1*s-ro,rd);float e=length(ro+rd*tt-a0-u1*s),r=S*(.052+.030*sin(s*3.14159)+.018*smoothstep(.85,1.,s));if(tt>.1&&tt<min(T,bt+.03)&&e<r){float nz=sqrt(max(1.-e*e/(r*r),0.));best=vec4(vec3(.05,.035,.03)*(.5+nz)+lc*pow(nz,6.)*.10*(.6+.4*sin(s*40.)),1.);bt=tt;}}
  float fg=exp(-pow(bt*.115,1.7));col=mix(col,mix(sk*.5+col*.2,best.rgb,fg),best.a);}
 // sun haze and pollen
 col+=vec3(1.,.62,.28)*pow(max(dot(rd,KL),0.),7.)*(.12+.10*H_l);
 for(int i=0;i<26;i++){float k=float(i),h=h1(k*3.3+1.),g=h1(k*7.7+2.),j=h1(k*5.1+4.);vec3 v=f*(.4+3.2*h)+rr*((g-.5)*(1.2+2.4*h)+.15*sin(tm*.3+k))+uu*(mod(j*4.+tm*(.02+.03*g),2.)-1.)*(.8+.9*h);float b=dot(v,rd);if(b>.1&&b<T){float e=length(v-rd*b)/b,cc=abs(b-1.7),R=.0016+.013*smoothstep(.5,1.5,cc)*step(b,1.7)+.0025*cc;col+=vec3(1.,.82,.48)*smoothstep(R,R*.7,e)*(.0000075/(R*R+.000009))*(.35+.6*pow(max(dot(rd,KL),0.),3.)+.4*H_h);}}
 col*=1.45;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.13);col*=1.-.14*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
