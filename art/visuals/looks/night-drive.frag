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
// Night Drive: a low black car burning down a wet neon highway under a giant striped sun. The hills are the song.
float tm;
float rb(vec2 p,vec2 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,p.y),0.)-r;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float asp=u_resolution.y/min(u_resolution.x,u_resolution.y);
 uv=rot(.05*sin(tm*.6))*uv;float hz=.10+.03*sin(tm*.5),bend=.55*sin(tm*.23)+.3*sin(tm*.41);
 float px=2./min(u_resolution.x,u_resolution.y);vec3 col;
 vec3 cA=hue(tm*.015+.86),cB=hue(tm*.015+.56),cC=hue(tm*.015+.10);
 if(uv.y>hz){
  float y=uv.y-hz;
  col=mix(cA*vec3(.95,.55,.95)*.75,vec3(.03,.01,.12),smoothstep(0.,1.5,y));col+=cC*.35*exp(-y*5.);
  // stars
  vec2 s=uv*14.;vec2 id=floor(s);float h=h2(id);vec2 o=fract(s)-.5-.3*vec2(h-.5,h1(h*99.));col+=step(.80,h)*smoothstep(.09,.0,length(o))*(.4+.6*sin(tm*2.+h*40.))*smoothstep(.3,1.,y);
  // the sun, cut in slices that slide down
  vec2 q=uv-vec2(-bend*.35,hz+.52);float R=.56+.05*H_b,d=length(q);
  float sl=fract((q.y)*7.5+tm*.35),gap=clamp(.42-.75*(q.y+.25),.0,.6);
  float m=smoothstep(px,-px,d-R)*max(smoothstep(gap,gap+.06,sl),step(.32,q.y));
  vec3 sc=mix(cA*1.1+.05,cC*1.2+vec3(.25,.18,.0),smoothstep(-.5,.5,q.y));
  col+=cA*exp(-max(d-R,0.)*3.2)*.42;col=mix(col,sc,m);
  // two rows of hills made of the music
  for(int i=0;i<2;i++){float f=float(i),x=uv.x+bend*(.4+.3*f),c=(x*(5.-1.5*f)+20.),k=floor(c),w=fract(c);
   float a=band(.006+.20*h1(k+f*50.)),b=band(.006+.20*h1(k+1.+f*50.)),H=mix(.10+.18*h1(k*3.+f)+.55*a,.10+.18*h1((k+1.)*3.+f)+.55*b,w)*(1.-.35*f)*(.35+.9*smoothstep(.1,.9,abs(x)));
   float e=H-y;vec3 hc=mix(cB,cA,f*.6);col=mix(col,vec3(.03,.0,.07)+hc*.22*smoothstep(H,0.,y)*(1.-f*.4),smoothstep(0.,px,e));
   col+=hc*smoothstep(px*2.6,0.,abs(e))*1.1;float l=smoothstep(px*2.,0.,abs(w-.5)/(5.-1.5*f)-.0)*step(0.,e);col+=hc*l*.25;}
 }else{
  float y=hz-uv.y,z=.55/(y+.015),x=uv.x*z*1.0+bend*(1.-1./(1.+z*.35))*1.6-bend*0.;
  float run=z*2.2+tm*5.5;
  // land grid
  vec2 g=vec2(x*1.6,run);vec2 a=abs(fract(g)-.5);float wx=px*z*1.9,wy=px*z*z*4.6;
  float gl=max(smoothstep(.045+wx,.0,.5-a.x),smoothstep(.06+wy,.0,.5-a.y)*exp(-z*.12));
  vec3 land=vec3(.02,.0,.06)+cA*.10*exp(-z*.2)+mix(cA,cB,.5+.5*sin(z*.6-tm))*gl*(.65+.6*H_m);
  // wet road, holding the sun
  float rw=.95,rd=smoothstep(rw+px*z,rw-px*z,abs(x));
  vec3 road=vec3(.025,.02,.05)+cA*.30*exp(-pow((uv.x+bend*.35)*2.0+.05*sin(run*3.),2.)*3.)*(.45+.55*sin(uv.y*60.+sin(uv.x*9.+tm*3.)*2.))*.8+cC*.10*exp(-y*3.);
  float dash=smoothstep(.035+px*z,.0,abs(x)-.012)*smoothstep(.0,.1,abs(fract(run*.45)-.5)-.22);
  float edge=smoothstep(.05+px*z,.0,abs(abs(x)-rw+.07));
  road+=mix(cC,vec3(1.,.95,.8),.35)*dash*mix(.20,.55,smoothstep(1.2,3.,z))+cB*edge*1.5;
  col=mix(land,road,rd);
  // lamp posts of light sliding by
  float pz=fract(run*.18);col+=cB*exp(-abs(abs(x)-1.35)*5.)*exp(-abs(pz-.5)*14.)*1.1;
  col=mix(cA*.55+cC*.2,col,smoothstep(0.,.10,y));
 }
 // the car
 float sway=.10*sin(tm*.8)+bend*.10,bob=.008*sin(tm*19.)*(.3+H_b)+.012*H_k;vec2 c=(uv-vec2(sway+.10,-.80*min(asp,1.35)+.10+bob))/ .84;c=rot(-.05*cos(tm*.8))*c;
 float body=rb(c-vec2(0.,-.02),vec2(.56,.125),.07),cab=rb(vec2(c.x/(1.-.42*clamp((c.y-.08)/.2,0.,1.)),c.y)-vec2(0.,.17),vec2(.43,.11),.05),bum=rb(c-vec2(0.,-.15),vec2(.53,.05),.03);
 float ty=min(rb(vec2(abs(c.x)-.43,c.y+.22),vec2(.085,.09),.03),9.),car=min(min(body,cab),min(bum,ty));
 float under=exp(-pow(c.x*1.5,2.)*1.6)*exp(-abs(c.y+.31)*9.);col+=cB*under*(.7+1.1*H_b);
 col*=1.-.75*smoothstep(.12,.0,rb(c-vec2(0.,-.29),vec2(.50,.02),.02));
 if(car<.02){
  float k=smoothstep(px*2.,-px,car);vec3 b=mix(vec3(.02,.02,.035),vec3(.10,.09,.15),smoothstep(-.15,.12,c.y));
  b+=cA*.55*smoothstep(.03,.0,abs(c.y-.10)-.004)+cB*.4*smoothstep(.02,.0,abs(cab+.012))+cA*.25*smoothstep(.05,0.,abs(body+.02));
  float win=rb(vec2(c.x/(1.-.42*clamp((c.y-.08)/.2,0.,1.)),c.y)-vec2(0.,.175),vec2(.37,.075),.03);b=mix(b,mix(vec3(.02,.02,.06),cA*.55,smoothstep(.10,.26,c.y))*(.8+.5*step(.5,fract(c.y*22.))),smoothstep(px*2.,0.,win));
  // tail light bar is an equalizer
  float cell=floor((c.x+.48)/.04),fx=abs(fract((c.x+.48)/.04)-.5),lv=band(.008+.018*abs(cell-11.5));float bar=smoothstep(.46,.36,fx)*smoothstep(.034,.026,abs(c.y-.02))*step(abs(c.x),.48);
  b+=mix(vec3(1.,.05,.12),vec3(1.,.55,.25),clamp(lv,0.,1.))*bar*(.55+1.6*lv);
  b=mix(b,vec3(.01),smoothstep(px,-px,min(ty,rb(c-vec2(0.,-.16),vec2(.17,.035),.01))));
  col=mix(col,b,k);
 }
 col+=vec3(1.,.08,.15)*exp(-abs(c.y-.02)*8.)*exp(-pow(max(abs(c.x)-.45,0.)*6.,2.))*.22*(.5+H_l);
 col=1.-exp(-col*1.7);H_out=vec4(clamp(col,0.,1.),1.);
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
