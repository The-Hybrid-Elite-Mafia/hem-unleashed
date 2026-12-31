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
void H_groove(){float g=min(K_SHAKE,2.);H_A=.07*g*sin(u_move.x*1.3);H_S=g*.14*u_move.y;H_Z=max(1.-g*(.12*u_move.z+.05*u_move.w),.5);}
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
// Alien Planet 3D: skimming a molten world. Real rock, lava running in the cracks, a ringed giant hanging over the ridge.
float tm;vec3 cA,cB,cC,SL,GP,PL;
float fb(vec2 p){float s=0.,a=.5;for(int i=0;i<4;i++){s+=a*n2(p);p=mat2(1.6,1.2,-1.2,1.6)*p+3.1;a*=.5;}return s;}
float cpath(float z){return 2.2*sin(z*.11)+1.1*sin(z*.23+1.);}
// height without the fine stuff; river of lava down the middle
float hg(vec2 p){float x=abs(p.x-cpath(p.y));float w=smoothstep(.7,5.5,x);float r=1.-abs(2.*n2(p*.23)-1.);float r2=1.-abs(2.*n2(p*.55+9.)-1.);float h=w*(2.9*r*r+.85*r2*r2*r+.9*w)-.32;return h+.16*n2(p*2.1)*(.25+w);}
float hf(vec2 p){float r=1.-abs(2.*n2(p*4.3+3.)-1.);return hg(p)+.055*r*r+.022*n2(p*13.);}
vec3 space(vec3 d,vec3 ro){
 vec3 c=mix(cA*.24+cB*.05,cB*.035+vec3(.003,.004,.016),smoothstep(-.02,.55,d.y));
 float nb=fb(d.xy*2.3/(.6+abs(d.z))+vec2(tm*.004,0.)),nb2=fb(d.yx*4.1+7.);c+=mix(cC,cB,nb2)*pow(max(nb-.34,0.)*2.2,2.)*.55*(.7+.8*H_m);
 vec2 s=d.xy/(.4+abs(d.z))*46.;vec2 id=floor(s);float h=h2(id);c+=vec3(1.)*step(.91,h)*smoothstep(.13,.0,length(fract(s)-.5-.5*(vec2(fract(h*57.),fract(h*91.))-.5)))*(.4+.6*sin(tm*1.7+h*90.)*.5+.5)*.8;
 float sd=max(dot(d,SL),0.);c+=mix(cA,vec3(1.,.95,.85),.6)*(pow(sd,900.)*6.+pow(sd,24.)*.22);
 // the giant
 float R=.62;float b=dot(GP,d),q=b*b-dot(GP,GP)+R*R;vec3 rn=normalize(vec3(.42,1.,-.36));float tr=dot(GP,rn)/dot(d,rn);vec3 rp=d*tr-GP;float rr=length(rp);float ring=0.;vec3 rc=vec3(0.);
 if(tr>0.&&rr>R*1.28&&rr<R*2.25){float u=(rr/R-1.28)/.97;float bn=.45+.55*n2(vec2(u*38.,1.))*(.6+.4*n2(vec2(u*110.,4.)));bn*=smoothstep(.0,.05,u)*smoothstep(1.,.90,u)*(1.-.92*smoothstep(.03,.0,abs(u-.60)));float lt=band(.006+.20*u);float sh=1.;{float sb=dot(rp,PL);vec3 pp=rp-PL*sb;if(sb<0.)sh=smoothstep(R*.93,R*1.04,length(pp));}ring=bn*.92;rc=mix(mix(cC,cA,u),vec3(1.,.93,.82),.45)*(.10+.95*sh)*(.62+1.3*lt);}
 float tp=1e3;vec3 pc=vec3(0.);float pa=0.;
 if(q>0.){tp=b-sqrt(q);vec3 n=(d*tp-GP)/R;float la=dot(n,rn);float lo=atan(dot(n,normalize(cross(rn,vec3(0.,0.,1.)))),-n.z)+tm*.03;float wv=fb(vec2(lo*2.2,la*7.));float bd=la*8.+wv*1.7;float a=n2(vec2(bd,2.)),a2=n2(vec2(bd*2.7+wv*3.,lo*.8+5.));vec3 al=mix(mix(cB,cC,a),vec3(1.,.88,.72),a2*.55);float st=smoothstep(.17,.05,length((vec2(lo-.35,la+.28))*vec2(.7,1.6)));al=mix(al,cA*1.3,st*.8);
  float df=max(dot(n,PL),0.);float rs=1.;{float t2=-dot(n*R,rn)/dot(PL,rn);if(t2>0.){float l=length(n*R+PL*t2)/R;if(l>1.28&&l<2.25)rs=.38;}}
  float rim=pow(1.-max(dot(n,-d),0.),3.);pc=al*al*(1.7*df*rs+.018)+cA*rim*(.12+1.2*df)*.9;pa=1.;}
 {float l=length(GP-d*b);c+=cA*exp(-max(l-R,0.)*7.)*.22*step(q,0.);}
 if(ring>0.&&tr>tp)ring=0.;
 c=mix(c,pc,pa);c=mix(c,rc,ring);
 // small moon
 {vec3 M=normalize(vec3(-.52,.52,1.))*3.;float mb=dot(M,d),mq=mb*mb-9.+.018;if(mq>0.){vec3 n=(d*(mb-sqrt(mq))-M)/.134;float cr=n2(n.xy*5.+3.)*.6+n2(n.xy*13.)*.4;c=mix(vec3(.75,.72,.70),cC,.35)*(.25+.9*cr)*(max(dot(n,PL),0.)*1.1+.015);}}
 return c;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.011+.04);cB=hue(tm*.011+.64);cC=hue(tm*.011+.84);SL=normalize(vec3(-.62,.40,.46));PL=normalize(vec3(-.72,.42,-.42));GP=vec3(.30+.10*sin(tm*.05),1.02,2.25);
 float z=tm*1.25;vec2 g=vec2(cpath(z)+.5*sin(tm*.21),z);vec3 ro=vec3(g.x,max(hg(g)+.75,1.05)+.18*sin(tm*.27),z);vec3 ta=vec3(cpath(z+6.)*.8+g.x*.2+.7*sin(tm*.13),ro.y+.42+.22*sin(tm*.17),z+6.);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.16*sin(tm*.19)+.05*cos(z*.11),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.5*f);
 float t=.15,hit=-1.;for(int i=0;i<84;i++){vec3 p=ro+rd*t;float h=p.y-hg(p.xz);if(h<.003*t){hit=t;break;}if(p.y>4.3&&rd.y>0.)break;t+=max(h*.42,.012*t);if(t>46.)break;}
 vec3 sk=space(rd,ro),col=sk;float T=hit>0.?hit:60.;float ly=-.20;float tl=rd.y<0.?(ly-ro.y)/rd.y:1e3;
 vec3 hot=mix(vec3(1.,.30,.04),cA,.28);
 if(tl<T+.05&&tl>0.&&tl<46.){ // the lava river: black crust floating on bright melt
  T=tl;vec3 p=ro+rd*tl;vec2 q=p.xz*vec2(1.,.8)+vec2(0.,tm*.35);vec2 w=vec2(fb(q*.8),fb(q*.8+5.));vec2 v=q*1.6+w*1.6;vec2 id=floor(v),fr=fract(v);float d1=9.,d2=9.;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){vec2 o=vec2(float(i),float(j));vec2 h=vec2(h2(id+o),h2(id+o+19.));float d=length(o+h-fr);if(d<d1){d2=d1;d1=d;}else d2=min(d2,d);}
  float ck=d2-d1,cr=smoothstep(.02,.20,ck);float pu=band(.004+.05*h2(id))*.9+.45*H_b;vec3 melt=mix(hot*.95,mix(vec3(1.,.62,.16),cA,.25)*1.5,smoothstep(.10,.0,ck))*(.42+.95*pu);float gr=n2(p.xz*17.+vec2(0.,tm*.35*17./.8));vec3 crust=vec3(.018,.014,.016)*(1.+2.*gr);vec3 n=normalize(vec3((n2(p.xz*7.)-.5)*.5,1.,(n2(p.xz*7.+9.)-.5)*.5));float f5=pow(1.-max(dot(n,-rd),0.),5.);crust+=space(reflect(rd,n),p)*(.04+.5*f5)+hot*exp(-ck*9.)*.35*(.4+pu);col=mix(melt,crust,cr);}
 else if(hit>0.){vec3 p=ro+rd*hit;float e=.004+.0016*hit;vec2 k=vec2(e,0.);float h0=hf(p.xz);vec3 n=normalize(vec3(h0-hf(p.xz+k.xy),e,h0-hf(p.xz+k.yx)));
  float sh=1.;{float s=.08;for(int i=0;i<14;i++){vec3 q=p+SL*s;float h=q.y-hg(q.xz);sh=min(sh,9.*h/s);if(sh<.02||q.y>4.3)break;s+=clamp(h*.7,.07,.6);}sh=clamp(sh,0.,1.);}
  float ao=clamp(.35+.65*(p.y-hg(p.xz+n.xz*.5)+.35)*1.6,.15,1.);float ly2=n2(vec2(p.y*7.+n2(p.xz*1.2)*3.,1.));vec3 al=mix(vec3(.060,.050,.055),mix(cC,vec3(.30,.22,.20),.72)*.42,ly2*.7+.2*n2(p.xz*9.));al=mix(al,al*.5+cB*.05,smoothstep(.7,.3,n.y));
  float df=max(dot(n,SL),0.);vec3 r=reflect(rd,n);float fz=pow(1.-max(dot(n,-rd),0.),4.);col=al*(mix(cA,vec3(1.,.92,.80),.62)*2.9*df*sh+(cB*.16+cA*.07)*(.5+.5*n.y)*ao);col+=vec3(1.,.9,.8)*pow(max(dot(r,SL),0.),36.)*sh*.40+(cA*.12+cB*.10)*fz*ao;
  // lava light on the banks, and glowing veins that follow the notes
  float x=abs(p.x-cpath(p.z));col+=al*hot*exp(-max(x-1.0,0.)*1.0)*exp(-max(p.y+.2,0.)*1.5)*(2.2+7.*H_b)*(.55-.45*n.y+.3);
  float vn=abs(fb(p.xz*.55+3.)-.47);float w=.006+.0012*hit;float b=band(.01+.16*fract(p.z*.05));float gl=smoothstep(.55,.9,n2(p.xz*.4+11.));col+=(hot*smoothstep(w*2.4,.0,vn)+vec3(1.,.8,.4)*smoothstep(w,.0,vn))*gl*(.15+2.3*b);}
 vec3 fog=mix(cA*.16+cB*.05,mix(cA,vec3(1.,.8,.6),.4)*.55,pow(max(dot(rd,SL),0.),5.));if(T<59.)col=mix(fog,col,exp(-T*T*.0017));
 // heat haze off the river and embers riding up
 for(int i=0;i<22;i++){float k=float(i),h=h1(k*3.1+1.),g2=h1(k*7.3+2.),a=fract(tm*(.10+.12*h)+g2);float zz=z+1.4+9.*fract(g2*7.+k*.37-tm*.05*(1.+h));vec3 L=vec3(cpath(zz)+(h-.5)*3.2+.35*sin(tm*1.4+k),-.2+a*(1.6+1.5*g2),zz);vec3 q=L-ro;float b=dot(q,rd);if(b>0.&&b<T){float e2=length(q-rd*b);col+=mix(hot,vec3(1.,.8,.4),.4)*(.00006/(e2*e2+.00010))*(1.-a)*(.35+1.6*H_h+.5*H_l);}}
 col*=1.15;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.1);col*=1.-.14*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
