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
// Guitar 3D: a drone skimming a flame top electric guitar under stage lights. Each string shakes with its own part of the song.
float tm,mt;vec3 cA,cB,cC;vec4 gI;const float BR=-1.62,NUT=6.30;
float bx(vec3 p,vec3 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float cy(vec3 p,float r,float h,float k){vec2 d=vec2(length(p.xz)-r,abs(p.y)-h)+k;return min(max(d.x,d.y),0.)+length(max(d,0.))-k;}
float sm(float a,float b,float k){float h=max(k-abs(a-b),0.)/k;return min(a,b)-h*h*k*.25;}
void U(inout float d,float e,float m){if(e<d){d=e;mt=m;}}
// outline seen from above: two horns, a waist, a big round end. Our own shape
float shape(vec2 p){float d=length((p-vec2(0.,-1.55))*vec2(1.,1.12))-1.36;d=sm(d,length((p-vec2(0.,.35))*vec2(1.,1.05))-.98,.75);
 vec2 h=p-vec2(-.78,1.02);h=rot(.32)*h;d=sm(d,length(vec2(h.x,h.y-clamp(h.y,-.4,.52)))-.27+.10*h.y,.35);h=p-vec2(.80,.88);h=rot(-.42)*h;d=sm(d,length(vec2(h.x,h.y-clamp(h.y,-.4,.34)))-.25+.12*h.y,.35);
 return max(d,-(length((p-vec2(0.,1.62))*vec2(1.,.72))-.42));}
float sx(float i,float z){return (i-2.5)*mix(.150,.112,clamp((z-BR)/(NUT-BR),0.,1.));}
float vibe(float i,float z){float u=clamp((z-BR)/(NUT-BR),0.,1.);float b=band(.006+.022*i);return (.004+.052*b)*sin(3.14159*u)*sin(u*3.14159*(2.+i)+0.)*sin(tm*(31.+5.*i));}
float neckW(float z){return mix(.455,.335,clamp((z-1.2)/(NUT-1.2),0.,1.));}
// 1 top 2 fretboard 3 chrome 4 string 5 black 6 cream edge 7 knob 8 back wood 9 pearl 10 stage 11 headstock
float map(vec3 p,float fine){
 float d=p.y+1.05;mt=10.;float ax=abs(p.x);
 if(p.z<2.4){float s=shape(p.xz);float arch=.085*smoothstep(0.,-.75,s);vec2 w=vec2(s,abs(p.y+.19)-.19-arch*step(-.19,p.y))+.07;float b=min(max(w.x,w.y),0.)+length(max(w,0.))-.07;b*=.86;
  if(b<d){d=b;mt=p.y<-.10?8.:1.;}U(d,length(vec2(s+.012,p.y+.055))-.030,6.);
  float ty=.085*smoothstep(0.,-.75,s);
  // pickups
  for(int i=0;i<2;i++){float z=i==0?.62:-.72;vec3 q=p-vec3(0.,ty+.055,z);if(length(q)<1.0){U(d,bx(q-vec3(0.,-.03,0.),vec3(.56,.035,.25),.03),6.);U(d,bx(q-vec3(0.,.035,0.),vec3(.46,.055,.155),.03),i==0?3.:5.);vec3 r=q-vec3(0.,.09,.075);r.x-=clamp(floor(r.x/.140+.5),-2.5,2.5)*0.+(floor(clamp(r.x/.140+3.,0.,5.99))-2.5)*.140;U(d,cy(r,.034,.012,.006),3.);}}
  // bridge and tail
  {vec3 q=p-vec3(0.,ty+.10,BR);U(d,bx(q,vec3(.52,.055,.075),.02),3.);vec3 r=q;r.x-=(floor(clamp(r.x/.150+3.,0.,5.99))-2.5)*.150;U(d,bx(r-vec3(0.,.06,0.),vec3(.035,.030,.045),.012),3.);r=q;r.x=abs(r.x)-.60;U(d,cy(r+vec3(0.,.05,0.),.075,.07,.015)+.003*step(.5,fract(atan(r.z,r.x)*5.)),3.);
   q=p-vec3(0.,ty+.09,BR-.48);U(d,length(vec3(q.x-clamp(q.x,-.52,.52),q.y,q.z*.85))-.070,3.);}
  // knobs and the switch
  for(int i=0;i<4;i++){vec2 k=vec2(i%2,i/2);vec3 q=p-vec3(.72+.30*k.x-.10*k.y,ty*.4+.075,-1.42-.42*k.y+.13*k.x);if(length(q)<.4){float a=atan(q.z,q.x);U(d,cy(q,.118+.012*smoothstep(.02,-.07,q.y),.085,.02)+.004*smoothstep(-.2,.2,sin(a*24.)),7.);if(mt==7.)gI=vec4(float(i),a,length(q.xz),q.y);}}
  {vec3 q=p-vec3(-.83,.05,.98);if(length(q)<.4){U(d,cy(q,.115,.012,.005),6.);vec3 r=q-vec3(0.,.02,0.);float h=clamp(r.y/.16,0.,1.);U(d,length(r-vec3(.05,.16,0.)*h)-.018-.018*h*h,3.);}}
 }
 // neck, board, frets, inlays
 if(p.z>.98&&p.z<NUT+1.7){float nw=neckW(p.z);if(p.z<NUT+.05){vec2 q=vec2(p.x/nw,(p.y-.02)/.23);float nk_=p.y>.02?max(ax-nw,p.y-.06):(length(q)-1.)*.21;nk_=max(nk_,max(.98-p.z,p.z-NUT));U(d,nk_*.9,8.);
   float rad=.115-.09*p.x*p.x;float fb=max(max(abs(p.y-.06)-.055-(rad-.115),ax-nw),max(1.02-p.z,p.z-NUT));U(d,fb*.9,2.);
   // each fret sits where a real one does
   float L=NUT-BR,fn=floor(clamp(-12.*log2(max((p.z-BR)/L,.05))+.5,1.,22.)),fz=BR+L*exp2(-fn/12.);U(d,max(length(vec2(p.z-fz,p.y-rad+.002))-.021,ax-nw+.004)*.9,3.);
   U(d,max(abs(p.z-NUT)-.035,max(ax-nw,abs(p.y-.10)-.065)),6.);}
  else{ // headstock, tuners
   float h=p.z-NUT;vec3 q=p-vec3(0.,-.02-.20*h*.9,0.);float hw=mix(.34,.52,smoothstep(.0,.35,h))-.16*smoothstep(.95,1.55,h);float e=max(max(ax-hw,abs(q.y)-.065),max(-h,h-1.42+.35*q.x*q.x-.12*cos(p.x*9.)))*.85;U(d,e,11.);
   float ti=clamp(floor((h-.42)/.36+.5),0.,2.);vec3 r=vec3(ax-.33,q.y-.12,h-.42-ti*.36);U(d,cy(r,.036,.12,.01),3.);U(d,cy(r+vec3(0.,.055,0.),.066,.012,.005),3.);U(d,length((r-vec3(.34,-.13,0.))*vec3(1.,1.1,.8))-.075,3.);U(d,length(vec3(r.x-clamp(r.x,.1,.3),r.y+.13,r.z))-.018,3.);}}
 // strings
 if(p.y>-.05&&p.y<.45&&p.z>BR-.02&&p.z<NUT+.3){float h=mix(.262,.178,clamp((p.z-BR)/(NUT-BR),0.,1.));float i=clamp(floor(p.x/mix(.150,.112,clamp((p.z-BR)/(NUT-BR),0.,1.))+3.),0.,5.);for(int j=-1;j<2;j++){float k=i+float(j);if(k<0.||k>5.)continue;float r=.0135-.0016*k;float e=length(vec2(p.x-sx(k,p.z)-vibe(k,p.z),p.y-h-.4*vibe(k,p.z+.3)))-r;if(fine>.5&&k<3.)e+=.0016*sin(p.z*190.);if(e<d){d=max(e,.0)*.8+min(e,0.);mt=4.;gI=vec4(k,0.,0.,0.);}}}
 return d;}
vec3 N(vec3 p,float e0){vec2 e=vec2(1.,-1.)*e0;float m=mt;vec4 I=gI;vec3 n=normalize(e.xyy*map(p+e.xyy,1.)+e.yyx*map(p+e.yyx,1.)+e.yxy*map(p+e.yxy,1.)+e.xxx*map(p+e.xxx,1.));mt=m;gI=I;return n;}
// the stage: colored beams coming down through smoke, big soft lights
vec3 env(vec3 d){float a=atan(d.x,d.z);vec3 c=mix(cB*.05,vec3(.006,.006,.016),smoothstep(-.1,.8,d.y));for(int i=0;i<5;i++){float f=float(i);float w=a-(f-2.)*1.15-.35*sin(tm*(.13+.03*f)+f*2.);w=mod(w+3.14159,6.2831853)-3.14159;w-=.30*(d.y-.3)*sin(tm*.2+f*1.7);vec3 k=hue(f*.19+tm*.015);k=mix(k,k*k,.5);float l=.30+1.1*band(.01+.03*f);c+=k*l*(exp(-w*w*30.)*.30*smoothstep(-.15,.5,d.y)+smoothstep(.985,.996,dot(d,normalize(vec3(sin((f-2.)*1.15),1.05,cos((f-2.)*1.15)))))*2.2);}c+=vec3(1.,.95,.88)*smoothstep(.42,.30,abs(d.x+.2))*smoothstep(.75,.84,d.y)*.95;return c;}
vec3 lit(vec3 p,vec3 rd,float t,float cheap){
 map(p,1.);vec3 n=N(p,.0008+.0009*t);float m=mt;vec4 I=gI;float ao=cheap>.5?.8:.25+.75*clamp(map(p+n*.09,0.)/.09,0.,1.);float fr=pow(1.-clamp(dot(n,-rd),0.,1.),5.);vec3 R=reflect(rd,n),L=normalize(vec3(-.35,.85,.30)),c;float df=max(dot(n,L),0.);vec3 e=env(R),am=(cA*.10+cB*.10+vec3(.05))*(.5+.5*n.y);
 if(m<1.5){ // flamed maple under deep clear lacquer
  float s=shape(p.xz);float fl=sin((p.z+.16*n2(p.xz*vec2(3.,2.))+.08*sin(p.x*3.))*34.+3.*n2(p.xz*vec2(1.5,4.)));float sw=dot(n.xz,vec2(.0,1.))*2.+R.z*1.3;fl=.5+.5*fl*cos(sw*2.2);float gr=n2(vec2(p.x*60.,p.z*2.5));float bu=smoothstep(-.62,-.02,s+.06*n2(p.xz*2.));vec3 mid=mix(vec3(1.,.55,.10),cA,.55),edg=mix(cC,vec3(.25,.0,.05),.35)*.45;vec3 w=mix(mid,edg,bu)*(.38+.72*fl)*(.85+.25*gr);c=w*(am*1.8+df*.75)*ao+e*(.055+.9*fr)*ao;float sp=pow(max(dot(R,L),0.),240.);c+=vec3(1.)*sp*1.6;
  float lv=band(.02+.10*fract(p.z*.3));c+=w*lv*.55;}
 else if(m<2.5){float L0=NUT-BR,fr_=-12.*log2(max((p.z-BR)/L0,.05)),fi=floor(fr_)+1.;float gr=n2(vec2(p.x*46.,p.z*3.))*.6+n2(vec2(p.x*120.,p.z*8.))*.4;vec3 w=mix(vec3(.050,.022,.014),vec3(.14,.065,.035),gr);c=w*(am*1.8+df*.9)*ao+e*(.03+.5*fr)*ao;
  float za=BR+L0*exp2(-fi/12.),zb=BR+L0*exp2(-(fi-1.)/12.),zc=.5*(za+zb),hw=.5*(zb-za);float mk=(fi==3.||fi==5.||fi==7.||fi==9.||fi==12.||fi==15.||fi==17.||fi==19.||fi==21.)?1.:0.;vec2 q=vec2(p.x/(neckW(p.z)*.66),(p.z-zc)/(hw*.62));float b1=max(abs(q.x)+.25*abs(q.y),abs(q.y))-1.;if(fi==12.)b1=max(b1,.18-abs(abs(q.x)-.0));float in_=smoothstep(.04,-.04,b1)*mk;float lv=band(.006+.012*mod(fi*2.,14.));vec3 pe=mix(hue(q.x*.5+q.y*.4+n2(q*3.)*.8+R.x*.6+tm*.03),vec3(1.),.45);c=mix(c,pe*(.22+.55*df+1.9*lv)*ao+e*.10,in_);c+=pe*exp(-max(b1,0.)*5.)*mk*lv*.30*(1.-in_);}
 else if(m<3.5)c=vec3(.02)+e*vec3(.95,.97,1.)*(.92+.08*fr)*mix(.35,1.,ao)+vec3(1.)*pow(max(dot(R,L),0.),60.)*.8+am*.5;
 else if(m<4.5){float b=band(.006+.022*I.x);vec3 k=hue(I.x*.16+tm*.03);k=mix(k,k*k,.5);c=mix(vec3(.75,.77,.80),vec3(.80,.62,.42),step(I.x,2.5))*(.20+.6*df)+e*.75+k*(.12+2.6*b);}
 else if(m<5.5)c=vec3(.012)+e*(.06+.7*fr)*ao;
 else if(m<6.5)c=vec3(.82,.76,.62)*(am*1.7+df*.75)*ao+e*(.04+.6*fr);
 else if(m<7.5){vec3 k=mix(cC,vec3(1.,.55,.15),.45);float mk=smoothstep(.05,.02,abs(I.y-1.2-1.6*band(.01+.05*I.x)))*step(.03,I.z);c=k*k*.5*(am*1.6+df*.8)*ao+e*(.10+.8*fr)*ao+vec3(1.,.95,.8)*mk*.7*step(.07,I.w);}
 else if(m<8.5){float gr=n2(vec2(p.x*22.+p.y*9.,p.z*2.));c=mix(vec3(.20,.055,.025),vec3(.36,.12,.05),gr)*(am*1.8+df*.8)*ao+e*(.05+.8*fr)*ao;}
 else if(m<10.5){float pl=fract(p.x*.8+.03*n2(p.xz*3.)),gr=n2(vec2(p.x*26.,p.z*1.6));c=mix(vec3(.018,.014,.016),vec3(.055,.040,.036),gr)*(.5+df*.8)*smoothstep(0.,.03,min(pl,1.-pl));c+=e*(.10+.7*fr)*(.5+.5*gr);float s=exp(-max(shape(p.xz),0.)*1.6)*step(p.z,2.4);c*=1.-.65*s;c+=cA*band(.01)*.12*exp(-max(shape(p.xz),0.)*2.);}
 else{float h=p.z-NUT;float gr=n2(vec2(p.x*30.,p.z*3.));c=vec3(.016,.014,.020)*(1.+gr)*(1.+df*2.)+e*(.07+.8*fr)*ao;vec2 z=vec2(p.x,h-.92)*3.6;z.x+=.35*z.y;float bolt=max(abs(z.x-.22*sign(z.y))-.24*(1.-abs(z.y)/1.15),abs(z.y)-1.1);float a=smoothstep(.04,-.04,bolt);c=mix(c,vec3(1.,.72,.30)*(.25+df*.6+.9*H_l)+e*.5,a);}
 return c;}
float march(vec3 o,vec3 d,float t,float mx,int n,float fd){for(int i=0;i<96;i++){if(i>=n)break;float h=map(o+d*t,step(t,fd));if(h<.0010*t+.0002)return t;t+=h*.88;if(t>mx)break;}return -1.;}
// drone
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;cA=hue(tm*.011+.92);cB=hue(tm*.011+.30);cC=hue(tm*.011+.10);
 // out along the strings to the head and back again, rising and dipping
 float w=tm*.075,go=.5-.5*cos(w*3.14159),bk=sign(sin(w*3.14159)+1e-4);float z=mix(-3.1,5.0,go);float hi=.62+.62*(.5+.5*sin(tm*.19+1.))+.9*smoothstep(.25,.0,go);
 vec3 ro=vec3(.85*sin(tm*.21),hi,z-.55),ta=vec3(.28*sin(tm*.17+1.),-.02,z+1.55+.5*smoothstep(.3,0.,go));
 vec3 f=normalize(ta-ro),rr=normalize(cross(vec3(.22*sin(tm*.13),1.,0.),f)),uu=cross(f,rr);vec3 rd=normalize(uv.x*rr+uv.y*uu+1.35*f);
 float t=march(ro,rd,.03,16.,92,2.6);vec3 col=env(rd);float T=t>0.?t:16.;
 if(t>0.){vec3 p=ro+rd*t;col=lit(p,rd,t,0.);map(p,1.);float mm=mt;if(mm<1.5||mm>2.5&&mm<3.5||mm>9.5){vec3 n=N(p,.001+.001*t),r=reflect(rd,n);float q=march(p+n*.006,r,.015,2.4,30,0.);if(q>0.){float k=(mm<1.5?.10:mm<4.?.55:.10)+.6*pow(1.-clamp(dot(n,-rd),0.,1.),5.);col=mix(col,lit(p+n*.006+r*q,r,q+t,1.)+col*.3,min(k,1.)*exp(-q*.5));}}
  col=mix(cB*.03+cA*.02,col,exp(-t*t*.012));}
 // smoke in the beams
 {float s=0.;for(int i=0;i<5;i++){vec3 p=ro+rd*min(T,7.)*(float(i)+.5)*.2;s+=n2(p.xz*1.1+vec2(tm*.10,p.y*1.4))*smoothstep(-.9,.5,p.y);}col+=env(normalize(rd+vec3(0.,.35,0.)))*s*.045*min(T,7.)*.35;}
 for(int i=0;i<16;i++){float k=float(i),h=h1(k*3.3+1.),g=h1(k*7.7+2.);vec3 v=f*(.5+3.*h)+rr*((g-.5)*2.6+.2*sin(tm*.2+k))+uu*(mod(h*5.+tm*.03,2.)-1.)*1.4;float b=dot(v,rd);if(b>.2&&b<T){float e=length(v-rd*b)/b,R=.0018+.0022*abs(b-1.6);col+=vec3(1.,.93,.82)*smoothstep(R,R*.6,e)*.000008/(R*R+.000008)*(.35+H_h);}}
 col*=1.75;col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14);col=mix(vec3(dot(col,vec3(.3,.6,.1))),col,1.12);col*=1.-.17*dot(uv*vec2(1.,.5),uv*vec2(1.,.5));H_out=vec4(clamp(col,0.,1.),1.);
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
