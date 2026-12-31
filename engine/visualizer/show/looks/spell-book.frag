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
// Spell Book: an old book standing open in the dark, pages turning by themselves, with music and light pouring up out of it.
float tm;
float rb(vec2 p,vec2 b,float r){p=abs(p)-b+r;return length(max(p,0.))+min(max(p.x,p.y),0.)-r;}
vec3 page(vec2 q,float id){ // q: x 0..1 from the spine, y 0..1
 vec3 c=vec3(.93,.84,.66)*(.80+.20*n2(q*vec2(9.,13.)+id*7.))*(.70+.30*smoothstep(0.,.18,q.x));c*=1.-.25*smoothstep(.86,1.,q.x)-.2*smoothstep(.90,1.,abs(q.y*2.-1.));
 float h=h1(id*3.7+1.);float ink=0.;vec3 K=hue(h*4.+tm*.03);
 // staff lines with notes, or a glowing sign
 if(h>.35){float y=q.y*5.,r=floor(y),f=fract(y);if(q.x>.10&&q.x<.92&&q.y>.05&&q.y<.95){float l=0.;for(int i=0;i<5;i++)l=max(l,smoothstep(.018,.006,abs(f-.30-.10*float(i))));ink=l*.55;float n=floor(q.x*11.),g=h2(vec2(n,r+id*9.));vec2 o=vec2((n+.5)/11.,.30+.10*floor(g*5.));vec2 d=vec2((q.x-o.x)*5.*1.4,f-o.y);float hd=smoothstep(.065,.045,length(rot(.4)*d*vec2(.75,1.)));float st=smoothstep(.012,.004,abs(d.x-.055))*step(0.,d.y)*step(d.y,.30);ink=max(ink,max(hd,st)*step(.25,g));float lv=band(.006+.2*g);c+=K*hd*step(.25,g)*lv*1.1;}}
 else{vec2 p=(q-vec2(.50,.52))*vec2(1.,1.35)*2.3;float r=length(p),a=atan(p.y,p.x)+tm*.35;float s=min(abs(r-.86),abs(r-.74));float st=1e3;for(int i=0;i<2;i++){float b=a+float(i)*.7854;float k=cos(mod(b,TAU/4.)-TAU/8.)*r;st=min(st,abs(k-.52));}s=min(s,max(st,r-.76));float dt=length(vec2((fract(a/TAU*12.)-.5)*TAU/12.*.80,r-.80));ink=smoothstep(.028,.012,s);ink=max(ink,smoothstep(.04,.025,dt));c+=K*exp(-s*13.)*(.25+1.0*H_m);}
 return mix(c,vec3(.16,.08,.05)+K*.30*(.3+H_l),ink);}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float px=2./min(u_resolution.x,u_resolution.y);uv=rot(.05*sin(tm*.4))*uv;uv.y+=.03*sin(tm*.9);
 vec3 cA=hue(tm*.02+.12),cB=hue(tm*.02+.62),cC=hue(tm*.02+.85);
 // dark room and turning wheel of light
 vec2 c0=uv-vec2(0.,-.66);float r0=length(c0),a0=atan(c0.x,c0.y);vec3 col=mix(cB,cC,.5+.5*sin(a0*2.+tm*.3));col=col*col*.10*(.6+n2(uv*2.+tm*.05));
 float ry=pow(.5+.5*sin(a0*11.+tm*.5+1.5*sin(a0*4.-tm*.3)),3.)*smoothstep(1.5,.0,abs(a0))*smoothstep(.05,.5,r0);col+=mix(cA,cC,.5+.5*sin(a0*5.+tm*.7))*ry*exp(-r0*.70)*(.38+.85*H_l);
 // the light coming out
 col+=mix(vec3(1.,.85,.5),cA,.5)*exp(-r0*r0*4.5)*(.55+.7*H_b);
 // notes spiralling up
 for(int i=0;i<20;i++){float f=float(i),h=h1(f*3.3+1.),t=fract(tm*(.085+.05*h)+f*.0618*8.);float y=-.64+2.9*t,an=f*2.4+tm*(.8+.5*h)+t*5.,R=(.12+.70*t);vec2 o=vec2(R*sin(an),y+.06*cos(an));float sc=(.055+.05*h)*(.8+.4*cos(an))*(1.+.9*band(.006+.011*f));vec2 p=rot(.4*sin(tm+f))*(uv-o)/sc;float al=sin(t*3.14159);vec3 K=hue(h*3.+t*.5+tm*.03);
  col+=K*exp(-dot(p,p)*.55)*.16*al;if(abs(p.x)<2.&&abs(p.y)<2.6){float d=length(rot(.4)*(p+vec2(.30,.9))*vec2(.72,1.))-.42;d=min(d,max(abs(p.x-.16)-.07,abs(p.y-.15)-1.05));if(h>.5)d=min(d,max(abs(p.y-1.0+.55*(p.x-.16)+.25*max(p.x-.16,0.))-.14,max(.12-p.x,p.x-.80)));else{d=min(d,length(rot(.4)*(p+vec2(-.75,.75))*vec2(.72,1.))-.42);d=min(d,max(abs(p.x-1.20)-.07,abs(p.y-.28)-1.0));d=min(d,max(abs(p.y-1.12-.10*p.x)-.14,max(.10-p.x,p.x-1.26)));}
   float m=smoothstep(.07,-.05,d);col=mix(col,mix(K,vec3(1.),.35)*(1.05+.35*p.y),m*al);}}
 // book lies tilted: work in its own plane
 vec2 b=uv-vec2(0.,-1.14);float per=1./(1.+.42*(b.y+.35));vec2 q=vec2(b.x*per,b.y*per*1.32);q/=1.02;float W=.86,Hh=.62;
 vec2 sdw=q-vec2(0.,-.08);col*=1.-.75*smoothstep(.16,-.02,rb(sdw,vec2(W+.06,Hh+.02),.05));
 float cv=rb(q-vec2(0.,-.045),vec2(W+.05,Hh+.035),.05);vec3 le=vec3(.30,.07,.09)*(.6+.5*n2(q*22.))*(.7+.6*cC);le=mix(le,vec3(1.,.76,.32),smoothstep(.012,.004,abs(cv+.030)));vec2 cn=abs(q-vec2(0.,-.045))-vec2(W-.02,Hh-.03);le=mix(le,vec3(1.,.78,.35)*(.7+.4*sin(q.x*40.)),step(0.,cn.x+cn.y+.02));col=mix(col,le,smoothstep(px,-px,cv));
 // stack of paper, bowed up near the spine
 float sd=q.x<0.?-1.:1.,x=abs(q.x)/W;float bow=.085*sin(min(x*1.25,1.)*3.14159)*(1.-.35*x);float y=(q.y-bow+Hh)/(2.*Hh);
 if(x<1.&&y>-.075&&y<1.){float T=tm*.30,k=floor(T);if(y<0.){col=vec3(.80,.70,.52)*(.45+.45*step(.5,fract(y*170.)))*(.6+.4*x);}else{float id=sd<0.?k*2.-1.:k*2.+2.;vec2 pq=vec2(x,y);col=page(sd<0.?vec2(x,y):vec2(x,y),id);col*=.55+.55*smoothstep(0.,.35,x);}col+=mix(vec3(1.,.85,.5),cA,.4)*exp(-x*5.)*(.35+.9*H_b);}
 // the page that is turning, and two more chasing it
 for(int i=0;i<3;i++){float T=tm*.30-float(i)*.055,k=floor(T),g=smoothstep(.10,.95,fract(T));if(fract(T)<.10||fract(T)>.95)continue;float an=g*3.14159,cx=cos(an),up=sin(an);cx=(cx<0.?-1.:1.)*max(abs(cx),.10);
  // solve where on the curled page we are
  float X=q.x/W;float s=abs(cx)>.03?X/cx:9.;s=clamp(s,-1.,1.5);for(int j=0;j<3;j++){float cu=.22*up*sin(clamp(s,0.,1.)*2.6)*smoothstep(.15,.55,abs(cx));s=(X-cu*sign(cx+.0001)*.6)/(abs(cx)<.12?.12*sign(cx+.0001):cx);}
  if(s<0.||s>1.)continue;float lift=up*(s*.80+.12*sin(s*3.14159));float yy=(q.y-.085*sin(min(s*1.25,1.)*3.14159)*abs(cx)-lift*.62+Hh)/(2.*Hh*(1.+.10*lift));if(yy<0.||yy>1.)continue;
  vec3 c=page(vec2(s,yy),cx>0.?k*2.:k*2.+1.);c*=.60+.45*abs(cx)+.15*sin(s*3.);c+=mix(vec3(1.,.85,.5),cA,.4)*(1.-s)*.35*(.4+H_b)+cA*up*.12;col=mix(col,c,i==0?1.:.90);}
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
