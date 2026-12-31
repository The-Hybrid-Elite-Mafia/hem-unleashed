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
// Mushroom Drone 3D: a slow flight right up against giant mushrooms. Over the wet caps, down past the ring, under the glowing gills.
float tm,mt;vec4 gI;const float SP=2.7;
vec3 cA,cB,KL;
float gy(vec2 p){return .16*n2(p*.9)+.05*n2(p*3.3)-.10;}
// where the big ones stand: x, height, cap size, seed
vec4 big(float k){float s=h1(k*1.7+3.),q=h1(k*3.1+8.);return vec4((mod(k,2.)<1.?1.:-1.)*(.62+.25*q),1.15+.75*s,.62+.24*q,s);}
float kz(float k){return (k+.5)*SP+.5*(h1(k*5.3)-.5);}
float tri(float x){return abs(fract(x)-.5)*2.;}
float cap(vec3 p,float R,float s,float b,out float md,out vec2 uv){
 float r=length(p.xz),a=atan(p.z,p.x);float fl=.66+.16*s;vec3 q=vec3(p.x,p.y/fl,p.z);float l=length(q);float lip=.035*R*sin(a*5.+s*30.)+.018*R*sin(a*11.+s*9.);
 float dome=(l-R)*fl*.93;float u=r/R;float under=-(p.y-lip+.12*R-.30*R*(1.-u)*(1.-u)*step(u,1.));
 // blades of the gills, thick at the rim
 float g=tri(a*11.1408460);float gd=under+(.085*R*(g-.35))*smoothstep(.14,.35,u)*smoothstep(1.02,.90,u);
 float d=max(dome,gd*.62);md=gd*.62>dome-.004?3.:2.;uv=vec2(a,acos(clamp(q.y/max(l,1e-4),-1.,1.)));
 if(md<2.5&&d<.09){ // raised patches, fine lines toward the rim
  vec2 w=vec2(uv.x*(1.2+2.2*uv.y),uv.y*5.2);w.x=uv.x*3.8197186;vec2 c=floor(w+vec2(0.,s*7.)),f=fract(w+vec2(0.,s*7.))-.5;float h=h2(vec2(mod(c.x,24.),c.y)+s*40.);float sz=(.20+.24*h)*smoothstep(1.62,.5,uv.y);float e=length((f-.4*(vec2(h,fract(h*7.))-.5))*vec2(sin(uv.y)*1.25+.12,1.))-sz;float pt=smoothstep(.05,-.10,e+.10*(n2(w*7.)-.5))*step(.30,h);
  d-=pt*.028*R;d+=.004*R*(1.-pt)*sin(a*72.)*smoothstep(1.05,1.5,uv.y);md=2.+.95*pt;}
 return d;}
float stalk(vec3 p,float H,float R,float s,out float md){
 float y=clamp(p.y/H,0.,1.),r=length(p.xz),a=atan(p.z,p.x);float w=R*(.135+.13*exp(-y*6.)+.05*y*y);float d=r-w-.010*R*sin(a*22.+6.*n2(vec2(a*2.,p.y*3.)))-.045*R*exp(-y*7.)*tri(p.y*7./R+.3*sin(a*3.));d=max(d*.8,p.y-H);md=0.;
 // the torn ring round the neck
 float ry=p.y-H*.70+.55*max(r-w,0.)*(1.+.6*r/R)+.03*R*sin(a*7.+s*20.)+.012*R*sin(a*19.);float rg=max(abs(ry)-.010*R,r-w-.24*R-.035*R*sin(a*9.+s*11.))*.62;if(rg<d){d=rg;md=.6;}
 return d;}
float map(vec3 p,float fine){
 float g=(p.y-gy(p.xz));float d=g*.82;float m=20.;vec4 I=vec4(0.);
 if(fine>.5&&g<.17){ // moss: little stalks with a drop on some
  for(int j=0;j<2;j++){float f=float(j);vec2 w=p.xz*(9.+5.*f)+f*3.3;vec2 c=floor(w),q=fract(w)-.5;float h=h2(c+f*9.);q-=.45*(vec2(h,h2(c+5.))-.5);float sc=1./(9.+5.*f),H=(.015+.13*h*n2(w*.23+7.))*(1.-.35*f);q=q*sc-.35*vec2(sin(h*40.),cos(h*31.))*max(g,0.)*.6;float e=length(vec3(q.x,g-clamp(g,0.,H),q.y))-.0065*(1.4-g/H);float b=length(vec3(q.x,g-H,q.y))-.013*step(.72,h);e=min(e,b)*.62;if(e<d){d=e;m=b*.62<=e+.0005&&h>.72?22.:21.;I=vec4(h,0.,0.,0.);}}}
 float k0=floor(p.z/SP);for(int i=-1;i<2;i++){float k=k0+float(i);vec4 B=big(k);vec2 o=vec2(B.x,kz(k));float sw=.02*sin(tm*.5+B.w*20.);vec3 q=vec3(p.x-o.x,p.y-gy(o),p.z-o.y);float bo=length(vec3(q.xz,max(abs(q.y-B.y*.55)-B.y*.55,0.)))-B.z*1.12;if(bo>.30){d=min(d,bo);continue;}
  float y=clamp(q.y/B.y,0.,1.2);q.x-=(.16*sin(B.w*40.)+sw)*y*y*B.y;q.z-=.12*cos(B.w*31.)*y*y*B.y;float md,m2;vec2 uv;float e=stalk(q,B.y,B.z,B.w,md);if(e<d){d=e;m=md;I=vec4(B.w,B.z,q.y/B.y,0.);}
  vec3 c=q-vec3(0.,B.y-.04*B.z,0.);c.xy=rot(.16*sin(B.w*50.))*c.xy;e=cap(c,B.z,B.w,0.,m2,uv);if(e<d){d=e;m=m2;I=vec4(B.w,B.z,uv);}
  // something small walking over it
  if(h1(k*9.1)>.35){float a=tm*.09+B.w*40.,t=.55+.25*sin(tm*.13+B.w*9.),fl=.66+.16*B.w;vec3 n=vec3(sin(t)*cos(a),cos(t),sin(t)*sin(a));vec3 at=n*vec3(B.z,B.z*fl,B.z)+normalize(n/vec3(1.,fl,1.))*.012;vec3 z=c-at;float lb=length(z)-.034;if(lb<.05){vec3 up=normalize(n/vec3(1.,fl,1.)),fw=normalize(cross(up,vec3(0.,1.,.01)));vec3 v=vec3(dot(z,cross(up,fw)),dot(z,up),dot(z,fw));float bd=(length(v/vec3(.030,.024,.036))-1.)*.022,hd=length(v-vec3(0.,-.004,.034))-.012;lb=min(bd,hd);if(lb<d){d=lb;m=hd<bd?31.:30.;I=vec4(v/vec3(.030,.024,.036),0.);}}else d=min(d,lb);}}
 // young ones round their feet
 {float c=.74;vec2 id=floor(p.xz/c);float s=h2(id+31.);if(s>.40&&p.y<.75){vec2 o=(id+.5+.42*(vec2(h2(id+3.),h2(id+7.))-.5))*c;float H=.16+.30*h2(id+11.),R=H*(.34+.18*s);if(abs(o.x)>.16){vec3 q=vec3(p.x-o.x,p.y-gy(o),p.z-o.y);q.x-=.25*sin(s*50.)*q.y*q.y/H;float bo=length(q-vec3(0.,H*.6,0.))-H*.85;if(bo>.12)d=min(d,bo);else{float e=max(length(q.xz)-R*(.16+.12*exp(-max(q.y,0.)/H*5.)),q.y-H)*.9;if(e<d){d=e;m=0.;I=vec4(s,R,q.y/H,0.);}vec3 v=q-vec3(0.,H-.05*R,0.);float r=length(v.xz);float cd=max((length(v/vec3(1.,.8,1.))-R)*.85,-(v.y+.12*R-.25*R*max(1.-r/R,0.))+.03*R*tri(atan(v.z,v.x)*4.7746));if(cd<d){d=cd;m=v.y<-.02*R&&r<R*.94?3.:2.;I=vec4(s,R,atan(v.z,v.x),1.2);}}}}
  vec2 w=.5*c-abs(p.xz-(id+.5)*c);d=min(d,max(min(w.x,w.y),0.)+.05+max(p.y-.80,0.));}
 mt=m;gI=I;return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
vec3 mcol(float s){vec3 k=hue(.87+.56*fract(s*2.7+tm*.004));return mix(k,k*k,.75);}
// far away everything melts into soft discs of light
vec3 back(vec3 d){float y=d.y;vec3 c=mix(cA*.09+cB*.05,vec3(.004,.006,.020)+cB*.035,smoothstep(-.1,.8,y));float kl=max(dot(d,KL),0.);c+=mix(cA,vec3(1.,.62,.24),.85)*(.50*pow(kl,16.)+.09*pow(kl,3.));
 vec2 p=vec2(atan(d.x,d.z),d.y)*3.;for(int i=0;i<3;i++){float f=float(i);vec2 q=p*(1.3+.7*f)+f*5.1+vec2(tm*.01*(1.+f),0.);vec2 id=floor(q),g=fract(q)-.5;float h=h2(id+f*13.);g-=.4*(vec2(h,fract(h*9.))-.5);float R=.15+.17*fract(h*5.),l=length(g);float ds=smoothstep(R,R-.05,l)*(.55+.45*smoothstep(R-.10,R,l));c+=mix(hue(h*3.+tm*.012),vec3(1.,.9,.7),.35)*ds*step(.48,h)*(.05+.26*band(.01+.16*h))*smoothstep(.95,.1,abs(y-.10));}
 return c;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=mix(hue(.43+.05*sin(tm*.05)),vec3(.1,.45,.6),.3);cB=hue(.24+.05*sin(tm*.04+1.));KL=normalize(vec3(.40+.15*sin(tm*.07),.46,.74));
 // the drone: it always looks at a mushroom, circles in close, then drifts on to the next
 float w=tm*.105,k=floor(w),f=fract(w);vec4 A=big(k),B=big(k+1.);float za=kz(k),zb=kz(k+1.),e=smoothstep(.30,1.,f);
 float od=mod(k,2.);float hi=mix(1.32,.74,od),hj=mix(1.32,.74,1.-od);
 vec3 ro=vec3(mix(A.x-sign(A.x)*(A.z+.40),B.x-sign(B.x)*(B.z+.40),e),mix(gy(vec2(A.x,za))+A.y*hi,gy(vec2(B.x,zb))+B.y*hj,e),mix(za-1.05,zb-1.05,mix(f,e,.55)));ro.x+=.10*sin(tm*.23);ro.y+=.05*sin(tm*.31);
 vec3 a1=vec3(A.x+.10*sin(A.w*40.),gy(vec2(A.x,za))+A.y*(od<.5?1.02:.94),za),b1=vec3(B.x+.10*sin(B.w*40.),gy(vec2(B.x,zb))+B.y*(od<.5?.94:1.02),zb);vec3 ta=mix(a1,b1,smoothstep(.22,.80,f));
 vec3 fw=normalize(ta-ro),rr=normalize(cross(vec3(.05*sin(tm*.17),1.,0.),fw)),uu=cross(fw,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.62*fw);
 float t=.03,hit=-1.;vec3 vg=vec3(0.);for(int i=0;i<70;i++){vec3 p=ro+rd*t;float h=map(p,step(t,1.5));if(mt>1.5&&mt<3.5)vg+=mcol(gI.x)*exp(-max(h,0.)*9.)*min(h,.3)*gI.y*.16;if(h<.0013*t+.0002){hit=t;break;}t+=h*(.94+.05*t);if(t>9.)break;}
 vec3 bk=back(rd),col=bk;float T=hit>0.?hit:9.;
 if(hit>0.){vec3 p=ro+rd*hit;float en=.0007+.0009*hit;map(p,1.);vec3 n=N(p,en);float m=mt;vec4 I=gI;
  float ao=clamp(map(p+n*.13,0.)/.13,0.,1.);float sh=1.;{float s=.03;for(int i=0;i<8;i++){float h=map(p+KL*s,0.);sh=min(sh,7.*h/s);if(sh<.02)break;s+=clamp(h,.05,.40);if(s>2.4)break;}sh=clamp(sh,0.,1.);}
  vec3 lc=mix(cA,vec3(1.,.84,.58),.80)*1.15,r=reflect(rd,n);float df=max(dot(n,KL),0.)*sh,nv=clamp(dot(n,-rd),0.,1.),fr=pow(1.-nv,5.),tr=pow(clamp(dot(rd,KL)*.5+.5,0.,1.),3.);float up=.5+.5*n.y;vec3 amb=(cB*.10+cA*.13)*up+vec3(.03);vec3 K=mcol(I.x);float b=band(.006+.20*fract(I.x*13.)),gl=.10+.85*b;
  if(m<.5){float fb=n2(vec2(atan(n.z,n.x)*14.,p.y*5.));vec3 al=mix(vec3(.80,.74,.64),K,.22+.3*smoothstep(.4,.0,I.z))*(.62+.55*fb);al*=mix(.45,1.,smoothstep(0.,.35,I.z));col=al*(amb*ao*1.5+lc*df*.95)+al*K*gl*.55*smoothstep(.45,1.,I.z)+al*lc*tr*.22*ao+lc*pow(1.-nv,3.)*.10*ao;}
  else if(m<1.){vec3 al=vec3(.86,.80,.70);col=al*(amb*ao*1.6+lc*df*.8+lc*tr*.35)+K*gl*.30;}
  else if(m<2.99){float pt=smoothstep(2.1,2.8,m),e1=smoothstep(.25,1.55,I.w);vec3 al=mix(K*.55,mix(K,vec3(1.,.82,.55),.28),e1*.75);al*=.72+.45*n2(vec2(I.z*9.,I.w*22.))+.14*sin(I.z*72.)*smoothstep(1.,1.5,I.w);al=mix(al,vec3(.95,.90,.80)*(.80+.3*n2(p.xz*60.)),pt);
   // dew: round beads that bend the light
   vec3 nd=n;float bead=0.;for(int j=0;j<2;j++){float q=float(j);vec2 w2=vec2(I.z*(3.8197186*(1.+q)),I.w*(6.5+6.*q)*I.y*1.4);vec2 c=floor(w2),g=fract(w2)-.5;float h=h2(c+q*17.+floor(I.x*90.));g-=.45*(vec2(h,fract(h*13.))-.5);vec2 g2=g*vec2(sin(I.w)*I.y/(3.8197186*(1.+q)),.71/(6.5+6.*q));float R=(.010+.018*fract(h*31.))*(1.-.45*q);float l=length(g2)/R;if(l<1.&&h>.52){vec3 tx=normalize(vec3(-sin(I.z),0.,cos(I.z))),ty=normalize(cross(tx,n));nd=normalize(n*sqrt(1.-l*l)+(tx*g2.x-ty*g2.y)/R);bead=1.;}}
   float sss=.35*pow(1.-nv,2.)+.65*smoothstep(.55,-.15,n.y);col=al*(amb*ao*1.5+lc*df*1.15)+mix(K,vec3(1.,.9,.7),.15)*(gl*(.16+.75*sss)+tr*.30*sss)*(1.-.5*pt);
   vec3 rb=reflect(rd,nd);float s1=pow(max(dot(rb,KL),0.),mix(38.,420.,bead))*mix(.42,5.,bead)*mix(sh,1.,.35*bead);col+=lc*s1;col+=back(rb)*(mix(.05,.10,bead)+.9*pow(1.-clamp(dot(nd,-rd),0.,1.),5.))*(.4+.6*ao)*(1.-.6*pt);if(bead>.5)col+=K*.16*(1.-clamp(dot(nd,-rd),0.,1.))+lc*pow(max(dot(-nd,KL),0.),6.)*.25;}
  else if(m<3.5){float g=tri(I.z*11.1408460);vec3 al=mix(vec3(.92,.80,.62),K,.55);col=al*(amb*ao*1.1+lc*tr*.45)+mix(K,vec3(1.,.85,.6),.25)*(.09+1.15*gl)*mix(.30,1.,g)*(.35+.65*ao);}
  else if(m<20.5){float w1=n2(p.xz*14.);col=mix(vec3(.018,.026,.012),vec3(.05,.085,.03),w1)*(amb*3.*ao+lc*df*1.5+vec3(.05));}
  else if(m<21.5){vec3 al=mix(vec3(.05,.13,.035),vec3(.26,.42,.09),I.x)*(1.+.3*cA);col=al*(amb*2.2*ao+lc*df*1.7+lc*tr*1.1)+lc*fr*.12;}
  else if(m<25.){col=vec3(.03,.06,.03)+back(r)*(.25+.75*fr)+lc*pow(max(dot(r,KL),0.),180.)*4.+cA*.14*pow(1.-nv,2.);}
  else if(m<30.5){vec3 v=I.xyz;float sp=min(min(length(v.xz-vec2(.42,.35)),length(v.xz-vec2(-.42,.35))),min(length(v.xz-vec2(.45,-.30)),length(v.xz-vec2(-.45,-.30))))-.17;vec3 al=mix(vec3(.02),vec3(.85,.05,.02),smoothstep(0.,.04,sp)*smoothstep(.02,.06,abs(v.x)));col=al*(amb*1.6*ao+lc*df*1.3+.06)+lc*pow(max(dot(r,KL),0.),70.)*1.6+back(r)*(.05+.9*fr);}
  else col=vec3(.015)+lc*pow(max(dot(r,KL),0.),50.)*.7+back(r)*(.05+.6*fr);
  col=mix(bk*.85+cA*.02,col,exp(-pow(max(T-1.2,0.)*.22,1.6)));}
 col+=vg*(.35+.5*H_l);
 // spores and pollen, the close ones out of focus
 for(int i=0;i<20;i++){float q=float(i),h=h1(q*3.3+1.),g=h1(q*7.7+2.),j=h1(q*5.1+4.);vec3 L=ro+fw*(.35+2.6*h)+rr*((g-.5)*(1.1+2.2*h)+.12*sin(tm*.3+q))+uu*(mod(j*4.+tm*(.018+.03*g),2.)-1.)*(.75+.9*h);vec3 v=L-ro;float b=dot(v,rd);if(b>0.&&b<T){float e=length(v-rd*b)/b,c=abs(b-1.35),R=.0022+.020*smoothstep(.45,1.3,c)*step(b,1.35)+.004*c;float ds=smoothstep(R,R*.72,e);col+=mix(vec3(1.,.90,.66),mcol(g),.35)*ds*(.0000105/(R*R+.000012))*(.35+.65*band(.01+.01*q)+.25*H_h);}}
 col*=2.1;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.22);col=mix(col,col*col*(3.-2.*col),.45);col*=1.-.17*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
