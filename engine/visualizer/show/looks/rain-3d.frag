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
// Rain Street 3D: a drone drifting down a neon back street in a downpour. Every sign is a slice of the song and the wet road throws it all back.
float tm,mt;vec3 cA,cB,cC;vec4 gI;const float BL=3.4;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float sg(vec2 p,vec2 a,vec2 b){vec2 q=p-a,d=b-a;return length(q-d*clamp(dot(q,d)/dot(d,d),0.,1.));}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
vec3 nk(float h){vec3 k=hue(h*1.+tm*.012);return mix(k,k*k,.7);}
float lvl(float h){return .16+1.25*band(.006+.20*h);}
// what a sign shows: note, bolt, star, crown, ring, arrow
float glyph(vec2 p,float h){float k=floor(h*6.),d;if(k<1.){d=min(length((p-vec2(-.10,-.24))*vec2(.8,1.))-.10,sg(p,vec2(-.02,-.22),vec2(-.02,.28))-.012);d=min(d,sg(p,vec2(-.02,.28),vec2(.16,.12))-.022);return abs(d)-.006;}
 if(k<2.){d=min(sg(p,vec2(.10,.32),vec2(-.13,.0)),min(sg(p,vec2(-.13,0.),vec2(.12,.02)),sg(p,vec2(.12,.02),vec2(-.10,-.32))));return d-.016;}
 if(k<3.){float a=atan(p.x,p.y),r=length(p);a=mod(a+.6283,1.2566)-.6283;vec2 q=r*vec2(sin(abs(a)),cos(a));return sg(q,vec2(0.,.27),vec2(.066,.092))-.014;}
 if(k<4.){p.x=abs(p.x);d=min(sg(p,vec2(0.,-.16),vec2(.22,-.16)),min(sg(p,vec2(.22,-.16),vec2(.25,.16)),min(sg(p,vec2(.25,.16),vec2(.11,-.02)),sg(p,vec2(.11,-.02),vec2(0.,.22)))));return d-.015;}
 if(k<5.){d=abs(length(p)-.22);return min(d,abs(length(p)-.12))-.013;}
 p.x=abs(p.x);return min(sg(p,vec2(0.,-.28),vec2(.18,-.08)),min(sg(p,vec2(0.,-.06),vec2(.18,.14)),sg(p,vec2(0.,.16),vec2(.18,.36))))-.015;}
// 1 wall 2 road 3 neon 4 sign box 5 metal 6 lit window 7 cloth 8 lantern
float map(vec3 p,float fine){
 float sd=p.x<0.?-1.:1.;vec3 q=vec3(abs(p.x),p.y,p.z);float d=p.y+.012*n2(p.xz*1.7)-.02*smoothstep(1.15,1.28,q.x)*0.;mt=2.;
 // kerb and walls
 U(d,bx(vec3(q.x-2.0,p.y-.03,0.),vec3(.62,.07,1e3),.02),5.);
 float off=sd*.9;float b=floor((p.z+off)/BL),h=h2(vec2(b,sd)),z=(fract((p.z+off)/BL)-.5)*BL;float wx=2.02+.32*h;
 float w=wx-q.x;if(w<.7){float flr=1.25,yy=p.y-.35,fy=(fract(yy/flr)-.5)*flr,fi=floor(yy/flr);vec2 v=vec2((fract(z/1.133+.5)-.5)*1.133,fy);float wi=floor(z/1.133+.5);
   float wd=max(abs(v.x)-.33,abs(v.y)-.40);float e=w+.0;if(fi>=0.){e=max(w,-(max(wd,-(w+.16))));e=min(e,max(abs(wd)-.035,w-.03+.0));float bar=min(abs(v.x),abs(v.y-.08))-.012;e=min(e,max(max(bar,wd),w+.12));}
   if(fine>.5&&w<.12)e-=.010*smoothstep(.10,.02,min(abs(fract(p.y*6.5)-.5),abs(fract(p.z*2.6+.5*mod(floor(p.y*6.5),2.))-.5))*-1.+.5);
   if(e<d){d=e;mt=(wd<-.02&&w<-.10)?6.:1.;gI=vec4(b,fi*3.+wi,sd,h);}
   // ledges, boxes, pipes
   U(d,bx(vec3(q.x-wx,abs(p.y-.38-flr*floor(p.y/flr))-.0,0.),vec3(.07,.045,1e3),.015),5.);
   if(h2(vec2(b*3.+wi,fi))>.62&&fi>=0.){vec3 a=vec3(q.x-wx+.15,fy+.50,v.x);U(d,bx(a,vec3(.17,.15,.24),.02)+.008*step(.5,fract(a.y*26.)),5.);}
   U(d,length(vec2(q.x-wx+.07,z-1.55))-.045,5.);U(d,length(vec2(q.x-wx+.06,z-1.42))-.022,5.);
 }else d=min(d,w-.35);
 // signs that stick out into the street
 {float c=1.7,k=floor(p.z/c),g=h2(vec2(k,sd*3.+1.));if(g>.22){vec3 s=vec3(q.x-(1.62-.16*g),p.y-(1.55+1.35*fract(g*7.)),p.z-(k+.5)*c-.4*(fract(g*13.)-.5));float tall=.36+.30*step(.6,fract(g*5.));float e=bx(s,vec3(.27,tall,.055),.02);if(e<.25){U(d,e,4.);if(mt==4.)gI=vec4(g,s.x*sd,s.y,tall);
   if(fine>.5){float gl=glyph(vec2(s.x*sd,s.y)/ (tall*1.25)*.95,fract(g*17.))*tall*1.2;float nd=length(vec2(max(gl,0.),abs(s.z)-.075))-.012;U(d,nd*.8,3.);if(mt==3.)gI=vec4(g,0.,0.,0.);float fr=length(vec2(bx(vec3(s.xy,0.),vec3(.245,tall-.025,1.),.03),abs(s.z)-.07))-.010;U(d,fr*.8,3.);if(mt==3.)gI=vec4(fract(g+.37),0.,0.,0.);}}else d=min(d,e);
   U(d,max(length(s.yz-vec2(tall*.7,0.))-.014,abs(s.x-.45)-.30),5.);}else d=min(d,.55+max(0.,1.1-q.x));{float zz=c*.5-abs(p.z-(k+.5)*c);d=min(d,max(zz,0.)+.18);}}
 // striped cloth over the doors
 {vec3 a=vec3(q.x-1.88,p.y-1.42+.45*(q.x-1.88),z);if(h>.35){float e=max(max(abs(a.y)-.015,abs(a.x)-.36),abs(a.z+.2)-.85)*.85;U(d,e,7.);if(mt==7.)gI=vec4(h,z,0.,0.);}}
 // strings of lanterns over the street
 {float c=2.9,k=floor(p.z/c);vec2 a=vec2(p.x,p.z-(k+.5)*c);float sag=2.75+.30*h1(k)+.10*a.x*a.x+.02*sin(tm*.8+k);if(abs(p.y-sag+.1)<.6){U(d,length(vec2(p.y-sag,a.y))-.008,5.);float i=clamp(floor(a.x/.52+.5),-3.,3.);vec3 l=vec3(a.x-i*.52,p.y-(2.75+.30*h1(k)+.10*i*i*.27+.02*sin(tm*.8+k))+.16,a.y);l.x+=.10*sin(tm*1.1+i+k)*l.y;float e=length(l*vec3(1.,.85,1.))-.10+.006*sin(l.y*110.);U(d,e*.85,8.);if(mt==8.)gI=vec4(h2(vec2(i,k)),0.,0.,0.);}else d=min(d,abs(p.y-sag+.1)-.35);}
 return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
vec3 sky(vec3 d){float c=n2(d.xz/(d.y+.25)*1.4+tm*.03)*.6+n2(d.xz/(d.y+.25)*3.7-tm*.02)*.4;return mix(cB*.10+cA*.05,vec3(.006,.008,.022),smoothstep(0.,.8,d.y))+(cB*.10+cA*.08)*c*c;}
// light from the signs near by
vec3 glowAt(vec3 p,vec3 n){vec3 s=vec3(0.);float c=1.7,k0=floor(p.z/c);for(int i=-1;i<2;i++)for(int j=0;j<2;j++){float k=k0+float(i),sd=j==0?-1.:1.,g=h2(vec2(k,sd*3.+1.));if(g<.22)continue;vec3 L=vec3(sd*(1.42-.16*g),1.55+1.35*fract(g*7.),(k+.5)*c-.4*(fract(g*13.)-.5))-p;float d2=dot(L,L);s+=nk(fract(g+.37))*lvl(fract(g+.37))*(.3+.7*max(dot(n,normalize(L)),0.))/(d2+.18);}float kk=floor(p.z/2.9);vec3 L=vec3(0.,2.7,(kk+.5)*2.9)-p;s+=vec3(1.,.45,.16)*.75*(.3+.7*max(dot(n,normalize(L)),0.))/(dot(L,L)*.5+.5);return s*1.45;}
vec3 lit(vec3 p,vec3 rd,float t,float cheap){
 map(p,1.);vec3 n=N(p,.0011+.0012*t);float m=mt;vec4 I=gI;float ao=cheap>.5?.75:.25+.75*clamp(map(p+n*.14,0.)/.14,0.,1.);float fr=pow(1.-clamp(dot(n,-rd),0.,1.),5.);vec3 R=reflect(rd,n),c,g=glowAt(p,n)*ao;float wet=.35+.65*n2(p.yz*vec2(1.5,3.)+p.x);
 if(m<1.5){float r=n2(p.zy*vec2(2.,.7))*.6+n2(p.zy*13.)*.4;vec3 al=mix(vec3(.13,.10,.10),vec3(.24,.20,.19),r)*mix(vec3(1.),.6+.8*hue(I.w*2.),.35);c=al*(g*1.25+vec3(.018,.022,.04))+(sky(R)*.4+g*.35)*(.05+.6*fr)*wet;}
 else if(m<2.5)c=vec3(.012,.013,.018)+g*.035;
 else if(m<3.5){vec3 k=nk(I.x);c=mix(k,vec3(1.),.42)*(.35+2.1*lvl(I.x));}
 else if(m<4.5){vec3 k=nk(fract(I.x+.37));c=k*.05*lvl(fract(I.x+.37))+vec3(.012)+g*.05+(sky(R)+g*.3)*(.06+.7*fr);}
 else if(m<5.5){c=vec3(.05,.052,.06)*(.3+g*2.)+(sky(R)+g*.45)*(.18+.7*fr)*ao;c+=vec3(1.)*pow(max(n.y,0.),8.)*.012*wet;}
 else if(m<6.5){float h=h2(vec2(I.x*7.+I.z,I.y));vec3 k=mix(vec3(1.,.62,.28),nk(h),.45);float on=step(.38,h);float bl=n2(p.zy*vec2(5.,2.)+h*30.);float sh=smoothstep(.45,.55,fract(p.z*9.))*.25;c=k*on*(.16+.85*band(.006+.18*h))*(.55+.6*bl)*(1.-sh)+vec3(.01,.012,.02)+(sky(R)+g*.5)*(.08+.8*fr);}
 else if(m<7.5){float s=step(.5,fract(I.y*2.4));vec3 k=nk(I.x*3.);c=mix(k*.55,vec3(.75,.72,.68),s)*(g*1.2+.02)+(sky(R)+g*.4)*(.06+.5*fr);}
 else{float l=lvl(I.x);vec3 k=mix(vec3(1.,.38,.10),nk(I.x),.35);c=k*(.35+1.35*l)*(.55+.45*clamp(dot(n,-rd),0.,1.))+vec3(1.,.8,.5)*.25*l;}
 return c;}
float march(vec3 o,vec3 d,float t,float mx,int n,float fd){for(int i=0;i<90;i++){if(i>=n)break;float h=map(o+d*t,step(t,fd));if(h<.0012*t+.0003)return t;t+=h*.90;if(t>mx)break;}return -1.;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.010+.42);cB=hue(tm*.010+.16);cC=hue(tm*.010+.90);
 float z=tm*.62;vec3 ro=vec3(.62*sin(tm*.16),1.18+.62*sin(tm*.13+.6),z),ta=vec3(.85*sin(tm*.16+1.1),1.40+.42*sin(tm*.11+1.5),z+3.);
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.07*sin(tm*.15),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.30*f);
 float t=march(ro,rd,.04,20.,82,7.);vec3 col=sky(rd);float T=t>0.?t:20.;
 if(t>0.){vec3 p=ro+rd*t;col=lit(p,rd,t,0.);map(p,1.);
  if(mt>1.5&&mt<2.5){ // the road: rough wet tar with puddles, rings where the rain lands
   float pud=smoothstep(.38,.60,n2(p.xz*vec2(1.1,.7))),lod=exp(-t*.25);vec2 rp=vec2(0.);for(int i=0;i<3;i++){float fi=float(i);vec2 q=p.xz*(3.2+fi)+fi*5.3;vec2 id=floor(q),g=fract(q)-.5;float h=h2(id+fi*7.),a=fract(tm*(1.1+.3*fi)+h);g-=.4*(vec2(h,fract(h*9.))-.5);float l=length(g);rp+=g/max(l,.02)*sin((l-a*.45)*75.)*exp(-abs(l-a*.45)*30.)*(1.-a);}
   vec2 tar=(vec2(n2(p.xz*31.),n2(p.xz*31.+9.))-.5)*lod;vec3 n=normalize(vec3(rp*.045*lod+tar*mix(.13,.008,pud),1.).xzy);vec3 r=reflect(rd,n);r.y=abs(r.y)+.01;float q=march(p+vec3(0.,.02,0.),r,.02,11.,42,1.5);vec3 c2=q>0.?lit(p+r*q,r,q+t,1.)*exp(-q*.10):sky(r);float fr=.05+.95*pow(1.-max(dot(n,-rd),0.),5.);col+=c2*mix(.55,1.10,pud)*(.55+.45*fr);}
  vec3 fog=(cA*.045+cB*.06)*(.8+.6*H_l);col=mix(fog,col,exp(-t*t*.0085));}
 // glow hanging in the wet air round the signs
 {float c=1.7,k0=floor(ro.z/c);for(int i=0;i<7;i++)for(int j=0;j<2;j++){float k=k0+float(i),sd=j==0?-1.:1.,g=h2(vec2(k,sd*3.+1.));if(g<.22)continue;vec3 L=vec3(sd*(1.62-.16*g),1.55+1.35*fract(g*7.),(k+.5)*c-.4*(fract(g*13.)-.5))-ro;float b=dot(L,rd);if(b<.1||b>T+.4)continue;float e=dot(L,L)-b*b;float fg=fract(g+.37);col+=nk(fg)*lvl(fg)*.034/(e+.07)*exp(-b*.16);}}
 // rain, three curtains deep, picking up the neon
 for(int k=0;k<3;k++){float fk=float(k),D=1.1+1.5*fk;if(D>T+.5)continue;vec3 v=ro+rd*(D/max(dot(rd,f),.2));vec2 q=vec2(dot(v,rr)*(7.+2.*fk),v.y*.55+tm*(3.4-.3*fk));q.x+=.12*q.y;float cx=floor(q.x),h=h1(cx*1.7+fk*31.+3.);q.y+=h*9.;float cy=floor(q.y),g=h2(vec2(cx,cy+fk*5.));float x=abs(fract(q.x)-.5-.3*(g-.5)),y=fract(q.y);float s=smoothstep(.055,.0,x)*smoothstep(.0,.35,y)*smoothstep(.75,.40,y)*step(.42,g);col+=(vec3(.30,.36,.46)*.35+glowAt(v,vec3(0.,1.,0.))*.32)*s*(.55-.12*fk);}
 // drops on the glass of the drone
 {vec2 q=uv*vec2(2.3,2.3)+vec2(0.,tm*.03);vec2 id=floor(q);float h=h2(id+3.),lf=fract(tm*(.05+.05*h)+h*7.);vec2 g=fract(q)-.5-.5*(vec2(h,fract(h*13.))-.5);float R=.055+.07*fract(h*5.);float l=length(g*vec2(1.,.88))/R;if(l<1.&&h>.93){float a=smoothstep(1.,.85,l)*smoothstep(0.,.05,lf)*smoothstep(1.,.8,lf);vec3 r2=normalize(rd-(rr*g.x+uu*g.y)/R*.9);vec3 c=glowAt(ro+r2*2.4,-r2)*.9+sky(r2)*.7;c+=vec3(1.)*pow(max(1.-length(g/R-vec2(-.35,.42)),0.),6.)*.5;col=mix(col,c*(1.-.5*l*l*l),a*.85);}}
 col*=2.35;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.14);col*=1.-.16*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
