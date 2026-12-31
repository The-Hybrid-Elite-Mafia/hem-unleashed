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
// Glow Woods 3D: down in the wet moss with them. Every cap is lit from the inside, the light soaks through, and the fog carries it.
float tm,mt;vec4 gI;vec3 gG;
float n3(vec3 p){return mix(n2(p.xy+floor(p.z)*17.3),n2(p.xy+floor(p.z)*17.3+17.3),smoothstep(0.,1.,fract(p.z)));}
float path(float z){return 1.1*sin(z*.23)+.5*sin(z*.41+1.);}
float gnd(vec2 p){float s=smoothstep(.20,1.25,abs(p.x-path(p.y)));return s*(.30+.42*n2(p*.62))+.05*n2(p*3.1)*s-.10;}
float el(vec3 p,vec3 r){float k=length(p/r);return k*(k-1.)/max(length(p/(r*r)),1e-3);}
// one mushroom, foot at the origin, h tall
float shroom(vec3 p,float h,float s,float m0){
 float R=h*(.46+.26*fract(s*7.)),b=band(.006+.22*fract(s*13.)),up=clamp(p.y,0.,h*1.6);p.x-=.12*sin(s*40.)*up*up/h+.02*sin(tm*1.1+s*30.)*up/h;p.z-=.10*cos(s*50.)*up*up/h;float y=p.y-h;
 float a=atan(p.z,p.x),r=length(p.xz);float st=(r-h*(.055+.07*exp(-up/h*7.)+.035*smoothstep(.55,1.,p.y/h)));st=max(st,max(y-.02*h,-p.y-.12*h));
 float ring=length(vec2(r-h*.11,p.y-h*.66))-h*.022;
 vec3 q=vec3(p.x,y+R*.10,p.z);float cap=el(q,vec3(R,R*(.62+.22*fract(s*3.)),R));float und=el(q+vec3(0.,R*.30,0.),vec3(R*.93,R*(.52+.10*fract(s*3.)),R*.93));cap=max(cap,-und-R*.0);cap=max(cap,-y-R*.22);
 float d=min(st,ring);mt=m0;float md=0.;
 float gill=max(abs(y+R*.02+.26*R*(r/R)*(r/R))-R*.05,r-R*.90)+.012*R*sin(a*46.);if(gill<d){d=gill;md=1.;}
 vec2 u=vec2(a*2.6,acos(clamp(q.y/max(length(q),1e-3),-1.,1.))*3.2);vec2 c=floor(u*1.1+s*9.);vec2 f=fract(u*1.1+s*9.)-.5;float w=smoothstep(.30,.16,length(f-.25*(vec2(h2(c),h2(c+7.))-.5)))*step(.35,h2(c+3.));cap-=w*R*.030;
 if(cap<d){d=cap;md=2.+.9*w;}
 gI=vec4(s,b,h,R);mt=md;return d;}
float map(vec3 p,float full){
 float d=p.y>.9?(p.y-.45)*.9:(p.y-gnd(p.xz))*.8;float m=0.;vec4 I=vec4(0.);
 // three sizes, each on its own grid
 for(int L=0;L<3;L++){float top=L==0?2.75:L==1?1.45:.85;if(full<.5&&L==2)continue;if(p.y>top){d=min(d,p.y-top+.12);continue;}float f=float(L),c=L==0?3.1:L==1?1.45:.62;vec2 id=floor(p.xz/c+f*.37);vec2 k=(id-f*.37+.5)*c;float s=h2(id+f*31.);if(L<2||p.y<.45){vec2 w=.5*c-abs(p.xz-k);d=min(d,max(min(w.x,w.y),0.)+.13*c);}if(s<(L==0?.30:L==1?.28:.42))continue;vec2 o=k+(vec2(h2(id+5.+f),h2(id+9.+f))-.5)*c*.20;float px=abs(o.x-path(o.y));float h=c*(L==0?.56:.54)*(.45+.55*h2(id+13.+f));if(px<.24+h*.42)continue;
  vec3 q=vec3(p.x-o.x,p.y-gnd(o),p.z-o.y);float bo=length(vec3(q.xz,max(q.y-h*1.35,0.)))-h*.80;if(bo>.35*c){d=min(d,bo);continue;}float e=shroom(q,h,fract(s*91.7),0.);vec4 J=gI;float mm=mt;if(e<d){d=e;m=10.+mm;I=J;}}
 // trees
 {float c=5.2;vec2 id=floor(p.xz/c);float s=h2(id+71.);vec2 o=(id+.5)*c+(vec2(h2(id+3.),h2(id+4.))-.5)*1.6;if(abs(o.x-path(o.y))>1.9&&s>.12){vec2 q=p.xz-o-vec2(.22*sin(p.y*.6+s*9.),.2*cos(p.y*.5+s*7.));float r=length(q),a=atan(q.y,q.x);float R=.30+.28*s+.65*exp(-max(p.y,0.)*1.7)*(1.+.35*sin(a*5.+s*20.));float e=r-R;if(e<.3)e+=.05*abs(sin(a*9.+2.*n2(vec2(a*3.,p.y*1.5))+p.y*.7))+.03*n2(vec2(a*8.,p.y*5.));e*=.72;if(e<d){d=e;m=5.;I=vec4(s,0.,0.,0.);}}}
 mt=m;gI=I;return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
vec3 cA,cB,cC,ML;
vec3 mcol(float s){vec3 k=hue(s*2.7+tm*.02);return mix(k,k*k,.55);}
vec3 sky(vec3 d){float y=max(d.y,0.);vec3 c=mix(cA*.17+cB*.07,cB*.045+vec3(.003,.006,.020),smoothstep(0.,.7,y));c+=mix(cA,vec3(.8,.9,1.),.55)*(pow(max(dot(d,ML),0.),22.)*.30+smoothstep(.9980,.9984,dot(d,ML))*(.55+.75*n2(d.xy*60.)));return c;}
vec3 lit(vec3 p,vec3 rd,float t,float cheap){
 vec3 n=N(p,.0012+.0012*t);float m=mt;vec4 I=gI;float ao=1.;if(cheap<.5){ao=.25+.75*clamp(map(p+n*.22,1.)/.22,0.,1.);}
 float fr=pow(1.-clamp(dot(n,-rd),0.,1.),5.),mo=max(dot(n,ML),0.);vec3 r=reflect(rd,n);float sp=pow(max(dot(r,ML),0.),90.);vec3 mc=mix(cA,vec3(.75,.85,1.),.6),c;
 if(m<4.){ // moss, wet
  float w=n2(p.xz*9.)*n2(p.xz*31.);c=mix(vec3(.010,.022,.012),vec3(.03,.085,.035)+cA*.03,w*1.8)*(.5+1.6*mo*ao);c+=mc*sp*.5*w;c*=ao;c+=gG*.16*(.5+.5*n.y)*(.4+1.6*w);c+=sky(r)*fr*.3;}
 else if(m<9.){float g=n2(vec2(atan(n.z,n.x)*7.,p.y*3.));c=vec3(.030,.022,.024)*(.35+1.7*mo)*ao+vec3(.02,.05,.02)*smoothstep(.45,.8,g)*(.4+mo);c+=mc*pow(1.-clamp(dot(n,-rd),0.,1.),3.)*.10*ao;c+=gG*.14*ao+mc*sp*.12;}
 else{float md=m-10.;vec3 k=mcol(I.x);float gl=.18+1.25*I.y;
  if(md<.5){c=mix(vec3(.62,.60,.55),k,.45)*(.10+.38*mo*ao)+k*gl*.42*smoothstep(-.4,1.,-n.y+.8);c+=vec3(1.)*sp*.4;}
  else if(md<1.5){c=k*(.30+1.55*gl)*(.55+.45*ao);}
  else{float sw=smoothstep(2.05,2.8,md);vec3 b=mix(k*(.16+.55*mo*ao),vec3(.92,.88,.80)*(.18+.6*mo*ao),sw);
   // light soaking through: strongest at the thin edge and where the cap turns away
   float th=pow(1.-clamp(dot(n,-rd),0.,1.),1.6),ed=smoothstep(.75,-.10,n.y);c=b+mix(k,vec3(1.),.12)*gl*(.20+.95*ed+.55*th)*(1.-.35*sw);
   c+=(sky(r)*1.7+gG*.10)*(.05+.95*fr)*(.4+.6*ao);c+=vec3(1.)*(pow(max(dot(r,ML),0.),260.)*2.6+pow(max(dot(r,normalize(vec3(-.5,.75,-.45))),0.),70.)*.55);
   // beads of water on it
   vec2 u=p.xz*(9./I.w*.35)+p.y*3.;vec2 f=fract(u)-.5;float h=h2(floor(u));float dr=length(f-(h-.5)*.4);c+=vec3(1.)*smoothstep(.05,.0,length(f-(h-.5)*.4-vec2(-.05,.05)))*step(.55,h)*.8+k*.25*smoothstep(.16,.10,dr)*smoothstep(.08,.13,dr)*step(.55,h);}}
 return c;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.013+.50);cB=hue(tm*.013+.72);cC=hue(tm*.013+.1);ML=normalize(vec3(.42+.12*sin(tm*.1),.62,.80));gG=vec3(0.);
 float z=tm*.62;vec3 ro=vec3(path(z)+.28*sin(tm*.31),.47+.17*sin(tm*.23),z);vec3 ta=vec3(path(z+3.2)+.9*sin(tm*.17),.52+.16*sin(tm*.19+1.),z+3.2);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.10*sin(tm*.2),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.75*f);
 float t=.05,hit=-1.;vec3 vg=vec3(0.);
 for(int i=0;i<72;i++){vec3 p=ro+rd*t;float h=map(p,1.);if(gI.z>0.&&mt>9.){float dd=max(h,.0);vg+=mcol(gI.x)*(.02+.30*gI.y)*gI.z*exp(-dd*5.)*min(h*.85,.5)*.60;}
  if(h<.0016*t){hit=t;break;}t+=h*(.88+.012*t);if(t>14.)break;}
 // light the mushrooms throw around them
 float wy=-.045;float tw=rd.y<0.?(wy-ro.y)/rd.y:1e3;vec3 col;float T=hit>0.?hit:14.;gG=vg*2.2;
 if(tw<T&&tw>0.){ // still water down the middle of the path
  vec3 p=ro+rd*tw;T=tw;vec2 q=p.xz;float rp=0.;for(int i=0;i<3;i++){vec2 c=floor(q*.9+float(i)*3.7);vec2 g=fract(q*.9+float(i)*3.7)-.5;float h=h2(c+float(i)*9.),a=fract(tm*.45+h);float d=length(g-(h-.5)*.4);rp+=sin((d-a*.55)*70.)*exp(-abs(d-a*.55)*26.)*(1.-a)*step(.35,h);}
  vec3 n=normalize(vec3(.05*(n2(q*4.+tm*.4)-.5)+.05*rp,1.,.05*(n2(q*4.3-tm*.35+7.)-.5)+.03*rp));vec3 r=reflect(rd,n);r.y=abs(r.y)+.01;float s=.03,h2_=-1.;for(int i=0;i<24;i++){float h=map(p+r*s,0.);if(h<.003*(1.+s)){h2_=s;break;}s+=h;if(s>8.)break;}
  vec3 rc=h2_>0.?mix(cA*.05,lit(p+r*h2_,r,h2_+tw,1.),exp(-h2_*.12)):sky(normalize(r+vec3(0.,.35,0.)))*.55+mix(cA,vec3(.8,.9,1.),.5)*pow(max(dot(normalize(vec3(r.x,r.y*.35,r.z)),normalize(vec3(ML.x,ML.y*.35,ML.z))),0.),60.)*.30*(.6+.8*n2(vec2(q.x*7.,q.y*26.)+tm*.5));float fr=.06+.94*pow(1.-max(dot(n,-rd),0.),5.);col=vec3(.004,.010,.012)+rc*(.30+.70*fr);}
 else if(hit>0.)col=lit(ro+rd*hit,rd,hit,0.);else col=sky(rd);
 vec3 fog=cA*.040+cB*.035;col=mix(fog+sky(rd)*.35,col,exp(-T*T*.0105));col+=vg;
 // moon shafts through the leaves
 {float s=0.,j=h2(H_at.xy+fract(tm)*37.),dt=min(T,11.)/7.;for(int i=0;i<7;i++){vec3 p=ro+rd*(float(i)+.25+.5*j)*dt;vec2 q=p.xz-ML.xz*(p.y/ML.y);s+=smoothstep(.52,.80,n2(q*1.25+vec2(tm*.05,0.)))*smoothstep(-.1,1.2,p.y+.6);}col+=mix(cA,vec3(.8,.9,1.),.55)*s*dt*.0150*(.30+2.2*pow(max(dot(rd,ML),0.),3.))*(.8+.5*H_l);}
 // fireflies, some close enough to blur
 for(int i=0;i<14;i++){float k=float(i),h=h1(k*3.3+1.),g=h1(k*7.7+2.);vec3 L=ro+f*(1.2+4.*h)+rr*(1.4*sin(tm*(.2+.2*g)+k*2.)*(.5+h))+uu*(.9*sin(tm*(.17+.2*h)+k*1.3)+.1);vec3 q=L-ro;float b=dot(q,rd);if(b<T){float e=length(q-rd*b),r=.010+.030*smoothstep(1.2,.0,b-1.2);float bl=.30+.70*pow(.5+.5*sin(tm*(1.3+2.*h)+k*4.),2.);col+=mix(vec3(1.,.86,.40),hue(h*2.),.35)*(.00030/(e*e+r*r*.35)*.55)*bl*(.4+1.5*band(.02+.012*k));}}
 col*=1.35;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.12);col*=1.-.14*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
