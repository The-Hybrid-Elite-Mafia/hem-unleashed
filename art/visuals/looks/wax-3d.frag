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
// Wax 3D: a heavy turntable, seen from a drone. Real grooves, a needle riding them, and the song standing up in lights round the plate.
float tm,mt;vec3 cA,cB,cC;vec4 gI;const float SPIN=3.49;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float cap(vec3 p,vec3 a,vec3 b,float r){vec3 q=p-a,d=b-a;return length(q-d*clamp(dot(q,d)/dot(d,d),0.,1.))-r;}
float cy(vec3 p,float r,float h,float k){vec2 d=vec2(length(p.xz)-r,abs(p.y)-h)+k;return min(max(d.x,d.y),0.)+length(max(d,0.))-k;}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
const vec3 PV=vec3(1.46,.0,-1.02);
// 1 deck 2 plate rim 3 record 4 chrome 5 lights 6 dark rubber 7 cartridge 8 button 9 lit needle lamp
float map(vec3 p){
 float d=p.y+.16,r=length(p.xz);mt=1.;
 d=min(d,bx(p-vec3(.28,-.30,-.08),vec3(1.78,.17,1.52),.07));
 if(r<1.75&&p.y<.75){
  float a=atan(p.z,p.x);U(d,cy(p-vec3(0.,-.035,0.),1.085,.075,.02)+.006*smoothstep(.35,.5,abs(fract(a*14.3239449)-.5))*step(1.06,r)*step(p.y,.02),2.);
  // the record, bowed a hair so it rides like a real one
  U(d,(cy(p-vec3(0.,.052+.006*sin(a-tm*SPIN),0.),1.02,.008,.006))*.95,3.);U(d,cy(p-vec3(0.,.09,0.),.022,.05,.012),4.);U(d,cy(p-vec3(0.,.075,0.),.085,.022,.012),4.);
  // light posts round the plate
  float n=48.,w=6.2831853/n,s=floor(a/w),b=(fract(a/w)-.5)*w;float lv=band(.006+.20*abs(fract((s+.5)/n+.25)*2.-1.));float H=.035+.46*lv;vec3 q=vec3(r*cos(b)-1.32,p.y+.13-H,r*sin(b));float e=bx(q,vec3(.030,H,.052),.014);if(e<d){d=e;mt=5.;gI=vec4(s/n,lv,(q.y+H)/(2.*H),H);}}
 // the arm
 {vec3 v=p-PV;if(length(v.xz)<2.3&&p.y<.7){float sw=.045*sin(tm*.11);vec3 tip=vec3(.565,.088+.006*sin(-tm*SPIN+.9),.40);tip.xz=rot(sw)*(tip.xz-PV.xz)+PV.xz;vec3 J=PV+vec3(0.,.34,0.),E=tip+vec3(0.,.055,0.),D=normalize(E-J);vec3 K=E-D*.20;vec3 M=mix(J,K,.52)+vec3(D.z,0.,-D.x)*-.085;
  U(d,cy(v-vec3(0.,.0,0.),.25,.05,.02),4.);U(d,cy(v-vec3(0.,.17,0.),.095,.15,.02),6.);U(d,cy(v-vec3(0.,.33,0.),.13,.035,.015),4.);
  float a1=cap(p,J,M,.022),a2=cap(p,M,K,.022);U(d,min(a1,a2)-.02*max(0.,1.-abs(a1-a2)*25.)*.0,4.);U(d,length(p-M)-.0235,4.);
  U(d,cap(p,J,J-D*.36,.024),4.);{vec3 w=p-(J-D*.34);float al=dot(w,D);float rr=length(w-D*al);vec2 z=abs(vec2(rr,al))-vec2(.085,.085)+.015;U(d,length(max(z,0.))+min(max(z.x,z.y),0.)-.015+.003*sin(atan(w.y,dot(w,vec3(D.z,0.,-D.x)))*40.),4.);}
  // headshell, cartridge, needle, lamp
  vec3 X=normalize(vec3(D.z,0.,-D.x)),Y=cross(X,D);vec3 h=p-(E-D*.05);h=vec3(dot(h,X),dot(h,Y)*sign(Y.y),dot(h,D));U(d,bx(h-vec3(0.,.02,0.),vec3(.045,.010,.11),.008),6.);U(d,bx(h-vec3(0.,-.012,.03),vec3(.034,.024,.055),.008),7.);U(d,cap(p,E-vec3(0.,.02,0.)-D*.01,tip+D*.035,.0045),4.);U(d,cap(h,vec3(.045,.028,.09),vec3(.12,.05,.12),.006),4.);U(d,length(h-vec3(0.,-.004,.092))-.014,9.);}}
 // knobs on the deck
 {vec3 q=p-vec3(-1.18,-.10,1.12);U(d,cy(q,.13,.05,.02)+.003*sin(atan(q.z,q.x)*22.),4.);U(d,bx(p-vec3(1.72,-.115,.62),vec3(.045,.015,.52),.01),6.);U(d,bx(p-vec3(1.72,-.075,.62+.30*sin(tm*.2)),vec3(.075,.035,.055),.015),4.);vec3 z=p-vec3(-.80,-.115,1.22);z.x-=clamp(floor(z.x/.21+.5),0.,2.)*.21;U(d,bx(z,vec3(.075,.025,.055),.015),8.);}
 return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy)+e.yyx*map(p+e.yyx)+e.yxy*map(p+e.yxy)+e.xxx*map(p+e.xxx));mt=m;gI=I;return n;}
// a dark studio: three long soft lights, colored walls
vec3 env(vec3 d){vec3 c=mix(cB*.05,cA*.10,smoothstep(-.2,.6,d.y));c+=cA*.22*exp(-abs(d.y-.06)*9.)+cB*.18*pow(max(dot(d,normalize(vec3(.8,.25,.5))),0.),5.);float y=max(d.y,.02);vec2 q=d.xz/y;float s=0.;for(int i=0;i<3;i++){float f=float(i)-1.;s+=smoothstep(.20,.10,abs(q.x-f*1.25-.3*sin(tm*.13)))*smoothstep(2.6,2.2,abs(q.y+.2));}c+=mix(vec3(1.,.95,.88),cA,.15)*s*1.25*smoothstep(.12,.35,d.y)*gI.w;return c;}
vec3 hu(float x){vec3 k=hue(x*1.+tm*.03);return mix(k,k*k,.65);}
vec3 shade(vec3 p,vec3 rd,float t,float cheap){
 map(p);vec3 n=N(p,.0008+.0009*t);float m=mt;vec4 I=gI;gI.w=1.;float r=length(p.xz),a=atan(p.z,p.x);float ao=cheap>.5?.8:.25+.75*clamp(map(p+n*.10)/.10,0.,1.);float nv=clamp(dot(n,-rd),0.,1.),fr=pow(1.-nv,5.);vec3 R=reflect(rd,n),L=normalize(vec3(.3,.9,.35)),c;
 // light from the posts nearest to here
 float s=floor(a/6.2831853*48.)/48.,lv=band(.006+.20*abs(fract(s+.27)*2.-1.));vec3 pl=hu(s)*(.05+1.5*lv)*exp(-abs(r-1.32)*5.)*exp(-max(p.y,0.)*3.);
 if(m<1.5){float br=n2(vec2(p.x*3.,p.z*160.))*.5+n2(vec2(p.x*9.,p.z*420.))*.5;vec3 al=vec3(.030,.032,.040)*(.7+.6*br);float edge=step(-.145,p.y);vec3 n2_=normalize(n+vec3(0.,0.,(br-.5)*.10));c=al*(.5+1.2*max(dot(n,L),0.))*ao+env(reflect(rd,n2_))*(.10+.8*fr)*ao;if(p.y<-.15&&n.y>.5){c=vec3(.006,.007,.010)+env(R)*(.05+.7*fr);}c+=pl*(.55+.5*br)*ao;}
 else if(m<2.5){float dt=smoothstep(.36,.24,length(vec2(fract(a*14.3239449+tm*.9)-.5,(p.y+.03)*18.)))*step(1.05,r);c=vec3(.16,.17,.19)*(.3+.8*max(dot(n,L),0.))*ao+env(R)*(.45+.5*fr)*ao;c=mix(c,vec3(1.,.42,.10)*(.8+.5*H_l),dt);c+=pl*.5;}
 else if(m<3.5){
  float t0=a-tm*SPIN;float gz=clamp((r-.36)/.64,0.,1.);float w=band(.006+.24*gz);vec2 q=r*vec2(cos(t0),sin(t0));
  float mv=sin(q.x*5.+2.5*sin(q.y*4.+1.))+sin(q.y*6.-2.*sin(q.x*5.));vec3 wx=mix(cA,cB,smoothstep(-.8,.9,mv));wx=mix(wx,cC,smoothstep(.9,1.7,mv));wx=wx*wx;
  // grooves: the light smears into the two bright wedges every record has
  vec3 rad=normalize(vec3(p.x,0.,p.z)),tg=vec3(-rad.z,0.,rad.x);float gap=smoothstep(.004,.0,abs(r-.60))+smoothstep(.004,.0,abs(r-.79));float gr=sin(r*620.+w*7.*sin(t0*34.)),fine=smoothstep(2.0,.7,t);vec3 sh=vec3(0.);
  for(int i=0;i<5;i++){float f=float(i)/4.-.5;vec3 nn=normalize(n+rad*(f*1.15+.10*gr*fine)+tg*.015*sin(t0*50.));sh+=env(reflect(rd,nn));}sh*=.2;
  c=wx*(.10+.55*max(dot(n,L),0.)*.35+.75*w)*(1.+.25*gr*fine)+sh*(.34+.6*fr)*(.75+.5*wx)+wx*w*w*1.2;c*=1.-.5*gap;c+=wx*exp(-pow((r-.36-(1.-H_k)*.62)*18.,2.))*.6*H_k;
  if(r<.345){float seg=smoothstep(-.12,.12,sin(t0*6.));vec3 lb=mix(cC*cC,cB*cB*.9,seg*smoothstep(.10,.12,r));lb=mix(lb,vec3(1.,.93,.75),smoothstep(.006,.0,abs(r-.315)-.003)+smoothstep(.006,.0,abs(r-.115)-.003));vec2 z=q*5.;z.x+=.35*z.y;float bolt=max(abs(z.x-.22*sign(z.y))-.24*(1.-abs(z.y)/1.15),abs(z.y)-1.1);lb=mix(lb,vec3(1.,.97,.85),smoothstep(.06,.0,bolt));lb*=.75+.25*n2(q*90.);c=lb*(.16+.62*max(dot(n,L),0.))*ao+env(R)*(.05+.5*fr);}
  c*=mix(1.,ao,.7);c+=pl*.35;}
 else if(m<4.5){c=vec3(.03)+env(R)*(.80+.2*fr)*vec3(.93,.96,1.)*mix(.5,1.,ao)+pl*.7+pow(max(dot(R,L),0.),90.)*.9;}
 else if(m<5.5){vec3 k=hu(I.x);float seg=smoothstep(.10,.22,abs(fract(I.z*I.w*22.)-.5)*-1.+.5);c=mix(k,vec3(1.),.12)*(.22+1.55*smoothstep(.0,1.,I.z)*(.3+I.y))*seg+env(R)*(.05+.5*fr);}
 else if(m<6.5)c=vec3(.012)+env(R)*(.05+.45*fr)+pl*.25;
 else if(m<7.5)c=cC*cC*(.15+.7*max(dot(n,L),0.))*ao+env(R)*(.06+.6*fr);
 else if(m<8.5)c=mix(cA,vec3(1.),.2)*(.30+.9*H_l)*smoothstep(.2,.9,n.y)+env(R)*.1;
 else c=vec3(1.,.55,.2)*2.2;
 return c;}
float march(vec3 o,vec3 d,float t,float mx,int n){for(int i=0;i<90;i++){if(i>=n)break;float h=map(o+d*t);if(h<.0010*t+.0002)return t;t+=h*.90;if(t>mx)break;}return -1.;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.013+.40);cB=hue(tm*.013+.14);cC=hue(tm*.013+.92);
 // low sweeps along the grooves, up over the arm, and round again
 float an=.9+tm*.115,lo=.5+.5*sin(tm*.17+.4),ds=mix(1.72,1.95,lo),hh=mix(.42,2.35,lo*lo*(3.-2.*lo));vec3 ro=vec3(cos(an)*ds,hh,sin(an)*ds);vec3 ta=mix(vec3(.50,.05,.22),vec3(.12,.02,0.),lo)+vec3(.10*sin(tm*.21),0.,.10*cos(tm*.17));
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.05*sin(tm*.2),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+mix(1.35,1.50,lo)*f);
 float t=march(ro,rd,.05,14.,90);gI.w=0.;vec3 col=env(rd)*.8;if(t>0.){vec3 p=ro+rd*t;col=shade(p,rd,t,0.);float m=mt;vec4 I=gI;map(p);
  // one real bounce off the shiny parts
  if(mt>1.5&&mt<4.5||p.y>-.2&&mt<1.5){float mm=mt;vec3 n=N(p,.001+.001*t);vec3 r=reflect(rd,n);float q=march(p+n*.006,r,.02,2.2,34);if(q>0.){vec3 c2=shade(p+n*.006+r*q,r,q+t,1.);float k=(mm<1.5?.16:mm<3.5?.30:.62)+.45*pow(1.-clamp(dot(n,-rd),0.,1.),5.);col=mix(col,c2+col*.25,k*exp(-q*.6));}}
  col=mix(cB*.03+cA*.03,col,exp(-t*t*.010));}
 // haze lit by the posts, dust in the beam
 {float b=dot(-ro,rd);vec3 q=ro+rd*clamp(b,0.,t>0.?t:9.);float a=atan(q.z,q.x),s=a/6.2831853,l=band(.006+.20*abs(fract(s+.25)*2.-1.));col+=hu(s)*(.03+.30*l*H_l)*exp(-abs(length(q.xz)-1.3)*2.4)*exp(-abs(q.y-.12)*3.2)*.55;}
 // beams standing on the posts
 {float A=dot(rd.xz,rd.xz),B=dot(ro.xz,rd.xz),C=dot(ro.xz,ro.xz)-1.7424,D=B*B-A*C;if(D>0.){D=sqrt(D);for(int i=0;i<2;i++){float q=(-B+(i==0?-D:D))/A;if(q>0.&&(t<0.||q<t)){vec3 v=ro+rd*q;float a=atan(v.z,v.x)/6.2831853*48.,s=floor(a),lv=band(.006+.20*abs(fract((s+.5)/48.+.25)*2.-1.)),x=abs(fract(a)-.5),top=-.13+.07+.92*lv,y=v.y-top;float g=smoothstep(.0,.08,y)*exp(-max(y,0.)*mix(2.6,.75,min(lv*1.4,1.)));float n=.65+.55*n2(vec2(s*3.+a*.3,v.y*2.2-tm*.9));col+=hu((s)/48.)*g*n*(exp(-x*x*70.)*1.1+.10)*(.05+1.15*lv)*(i==0?.75:1.);}}}}
 for(int i=0;i<16;i++){float k=float(i),h=h1(k*3.3+1.),g=h1(k*7.7+2.);vec3 L=vec3(1.6*sin(tm*(.05+.05*g)+k*2.),.15+fract(h*5.+tm*.02)*1.0,1.6*cos(tm*(.04+.05*h)+k*1.3));vec3 v=L-ro;float b=dot(v,rd);if(b>0.&&(t<0.||b<t)){float e=length(v-rd*b)/b,R=.0016+.010*abs(b-2.)*.3;col+=vec3(1.,.93,.82)*smoothstep(R,R*.6,e)*.000010/(R*R+.00001)*(.4+H_h);}}
 col*=1.45;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.12);col*=1.-.17*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
