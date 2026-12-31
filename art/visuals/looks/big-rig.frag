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
void H_groove(){float g=min(K_SHAKE,2.);H_A=.07*g*sin(u_move.x*1.3);H_S=g*.14*u_move.y;H_Z=max(1.-g*(.12*u_move.z+.05*u_move.w),.5);}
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
// Big Rig: a chromed out semi rolling at you through the night, wearing every chicken light it owns, and they all run on the music.
float tm;
float rb(vec2 p,vec2 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,p.y),0.)-r;}
vec3 chrome(float y,float x){float h=smoothstep(-.02,.02,y);vec3 s=mix(mix(vec3(.95,.97,1.),hue(tm*.02+.60),smoothstep(0.,.9,y)),vec3(.05),0.);vec3 g=mix(vec3(.04,.03,.05),hue(tm*.02+.05)*.75,smoothstep(0.,-.9,y));return mix(g,s,h)*(.75+.25*sin(x*9.+tm));}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float px=2./min(u_resolution.x,u_resolution.y);float hz=.30;vec3 cA=hue(tm*.02+.08),cB=hue(tm*.02+.58),cC=hue(tm*.02+.83);vec3 col;
 float sw=.05*sin(tm*.6);
 if(uv.y>hz){float y=uv.y-hz;col=mix(cC*.42,vec3(.015,.015,.07),smoothstep(0.,.9,y))+cA*.25*exp(-y*7.);vec2 s=uv*13.;vec2 id=floor(s);float h=h2(id);col+=step(.82,h)*smoothstep(.10,.0,length(fract(s)-.5))*(.5+.5*sin(tm*2.+h*50.))*smoothstep(.1,.5,y);
  // northern lights
  for(int i=0;i<3;i++){float f=float(i),w=uv.x*1.4+f*2.+.5*sin(uv.x*2.+tm*.3+f);float c=.55+.25*f+.16*sin(w*2.+tm*.4);float d=y-c;col+=hue(tm*.03+.35+.16*f+uv.x*.1)*(d>0.?exp(-d*4.):exp(d*22.))*(.14+.40*band(.01+.05*f+.05*fract(w)))*(.6+.4*sin(uv.x*26.+f*4.+tm*1.4));}
  float m=.10+.10*n2(vec2(uv.x*2.6+3.,1.))+.05*n2(vec2(uv.x*8.,5.));col=mix(col,vec3(.012,.012,.03)+cC*.05,smoothstep(px,-px,y-m));
 }else{float y=hz-uv.y,z=.5/(y+.02),x=(uv.x-sw)*z;float run=z*2.-tm*-7.;col=vec3(.018,.02,.03)+.02*n2(vec2(x*9.,run*5.));float rd=smoothstep(1.55+px*z,1.55-px*z,abs(x));
  vec3 ld=vec3(.02,.035,.03)+cB*.05*n2(vec2(x*2.,run));col=mix(ld,col,rd);float ln=smoothstep(.045+px*z,.0,abs(abs(x)-1.42));col+=vec3(.9,.85,.6)*ln*.55*exp(-z*.06);float da=smoothstep(.05+px*z,.0,abs(x+.78))*smoothstep(.0,.08,abs(fract(run*.35)-.5)-.24);col+=vec3(1.)*da*.35;
  // light it throws on the road
  col+=(vec3(1.,.95,.8)*.55+cB*.35)*exp(-pow(x*1.0,2.)*1.0)*exp(-y*1.7)*(.55+.45*sin(uv.y*95.+3.*n2(uv*vec2(20.,60.)+vec2(0.,tm*9.))))*(.45+.6*H_l);
  // reflector posts
  float pz=fract(run*.22);col+=cA*exp(-abs(abs(x)-1.8)*16.)*exp(-abs(pz-.5)*30.)*1.0;
  col=mix(cC*.30,col,smoothstep(0.,.07,y));}
 // the truck
 float bob=.006*sin(tm*17.)*(.3+H_b)+.010*H_k;vec2 p=(uv-vec2(sw*.6,-.20+bob))/(.94+.05*sin(tm*.35));p=rot(.012*sin(tm*.9))*p;float ax=abs(p.x);vec2 a=vec2(ax,p.y);
 float s=px*1.2;
 #define PUT(c_,d_) col=mix(col,(c_),smoothstep(s,-s,(d_)))
 #define LAMP(o_,r_,k_,b_) {float l_=length(a-(o_));col=mix(col,mix((k_)*.35,mix(k_,vec3(1.),.55),clamp(b_,0.,1.))*(.5+1.2*(b_)),smoothstep((r_)+s,(r_)-s,l_));col+=(k_)*exp(-max(l_-(r_),0.)*(.42/(r_)))*.40*(b_);}
 vec3 pa=mix(cB,cB*cB,.6);
 float sh=rb(p-vec2(0.,-.86),vec2(.76,.05),.04);if(uv.y<hz)col*=1.-.8*exp(-max(sh,0.)*9.);
 // trailer
 PUT(vec3(.10,.10,.13)+chrome(p.y-.9,p.x)*.10,rb(p-vec2(0.,.42),vec2(.70,.80),.03));
 for(int i=0;i<9;i++){float f=float(i);if(f<5.)LAMP(vec2(f*.155,1.185),.017,mix(vec3(1.,.55,.08),cA,.35),.25+1.1*band(.006+.022*f+.0))LAMP(vec2(.685,1.10-f*.155),.015,mix(vec3(1.,.55,.08),cC,.4),.25+1.1*band(.01+.020*f))}
 // stacks
 {vec2 q=a-vec2(.60,.44);float st=rb(q,vec2(.045,.72),.03);if(st<s){float u=clamp(q.x/.045,-1.,1.);vec3 c=mix(vec3(.05),vec3(1.),pow(.5+.5*cos(u*5.+.8),2.))*(.55+.4*cB);c*=.75+.25*step(.3,fract(q.y*13.));PUT(c,st);}
  float fy=p.y-1.17;if(fy>0.&&fy<.55){float n=n2(vec2(q.x*13.,fy*7.-tm*6.));float w=.028+.10*fy;float fl=smoothstep(w,.0,abs(q.x+.05*(n-.5)*fy*8.))*smoothstep(.20+.42*H_b,0.,fy)*(.3+n);col+=mix(vec3(1.,.8,.3),cC,smoothstep(0.,.35,fy))*fl*(.35+1.3*H_b);}}
 // cab and sleeper
 PUT(pa*(.13+.30*smoothstep(-.2,.9,p.y))+chrome(p.y-.6,p.x)*.10,rb(p-vec2(0.,.42),vec2(.50-.05*smoothstep(.2,.9,p.y),.55),.10));
 // visor and glass
 float gl=rb(p-vec2(0.,.56),vec2(.42-.10*(p.y-.45),.15),.03);PUT(mix(vec3(.01,.015,.03),mix(cB,cC,.5+.5*sin(p.x*4.+tm*.6))*.42,smoothstep(.42,.74,p.y+.12*sin(p.x*3.+tm*.3)))+vec3(.5)*smoothstep(.03,.0,abs(p.x*.8+p.y-.72-.05*sin(tm*.2)))*.35,gl);PUT(vec3(.05),rb(p-vec2(0.,.56),vec2(.008,.15),.004));
 PUT(chrome((p.y-.735)*7.,p.x),rb(p-vec2(0.,.735),vec2(.45,.045),.02));
 for(int i=0;i<3;i++){float f=float(i);LAMP(vec2(f*.17,.995),.022,vec3(1.,.58,.10),.30+1.1*band(.008+.03*f))}
 // mirrors
 PUT(chrome((p.y-.52)*3.,p.x),rb(a-vec2(.60,.52),vec2(.032,.12),.02));
 // fenders, then the hood
 {float fe=length((a-vec2(.56,-.40))*vec2(1.,.95))-.235;PUT(pa*(.18+.8*smoothstep(-.45,-.15,p.y))+vec3(.8)*smoothstep(.02,.0,abs(fe+.055)-.004)*smoothstep(-.4,-.2,p.y),max(fe,-p.y-.62));PUT(vec3(.018)+.03*step(.5,fract(p.y*26.)),rb(a-vec2(.60,-.68),vec2(.105,.19),.04));}
 float hw=.375+.03*smoothstep(-.6,.3,p.y);PUT(pa*(.22+.55*smoothstep(-.3,.42,p.y))+vec3(1.)*exp(-pow((ax-.24)*16.,2.))*.20,rb(p-vec2(0.,-.04),vec2(hw,.44),.09));
 // grille is the equalizer
 float gr=rb(p-vec2(0.,-.13),vec2(.285,.40),.05);PUT(chrome((p.y+.10)*1.6,p.x),gr);float gi=gr+.032;if(gi<s){float N=15.,c=floor((p.x+.255)/.51*N),fx=abs(fract((p.x+.255)/.51*N)-.5),lv=band(.006+.012*abs(c-7.)),hh=(p.y+.50)/.74;float on=smoothstep(.03,-.03,hh-.10-lv*.95),seg=step(.18,fract(p.y*30.));vec3 k=hue(.10*hh*3.+tm*.05+.03*c);vec3 b=mix(vec3(.02,.02,.03),k*(.55+.9*hh)*seg,on*smoothstep(.40,.32,fx))+vec3(.35)*smoothstep(.40,.5,fx)*.8;PUT(b,gi);}
 // crown on the hood
 {vec2 q=p-vec2(0.,.355);float cr=max(abs(q.y)-.038,abs(q.x)-.075);float tp=.030*abs(fract(q.x/.05+.5)*2.-1.);cr=max(abs(q.x)-.08-.15*q.y,max(-q.y-.03,q.y-.012-.05*abs(fract(q.x/.053+.5)-.5)*2.));PUT(vec3(1.,.74,.25)*(.65+.6*H_l),cr);}
 // bumper
 PUT(chrome((p.y+.665)*5.,p.x),rb(p-vec2(0.,-.665),vec2(.66,.095),.03));for(int i=0;i<6;i++){float f=float(i);LAMP(vec2(.05+f*.108,-.665),.017,mix(vec3(1.,.5,.06),cC,.3),.25+1.1*band(.008+.025*f))}
 // head lamps
 {float hb=.62+.38*H_l+.25*H_k;for(int i=0;i<2;i++){float f=float(i);vec2 o=vec2(.455+f*.125,-.36);PUT(chrome((p.y+.36)*9.,p.x),length(a-o)-.064);float l=length(a-o);PUT(vec3(1.,.97,.88)*(.8+.4*hb),l-.050);col+=vec3(1.,.93,.78)*(.0060/(l*l+.010))*hb*.55;col+=mix(vec3(1.),cB,.4)*exp(-abs(p.y-o.y)*46.)*exp(-l*2.6)*.35*hb;}}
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
