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
// Butterflies: a storm of glass winged butterflies, every one painted different, beating their wings to the song.
float tm;
vec4 wing(vec2 p,float h,float lv){ // p.x>=0 is out from the body
 float a=atan(p.y,p.x+1e-4),r=length(p);float up=.92*pow(max(cos((a-.70)*1.35),0.),.55)*(1.+.05*sin(a*17.+h*9.)),lo=.66*pow(max(cos((a+.78)*1.55),0.),.6)*(1.+.08*sin(a*13.+h*5.));
 bool U=r<up;float R=max(up,lo);if(r>R||p.x<0.)return vec4(0.);float x=U&&a>-.12?r/up:r/max(lo,.01);if(x>1.){x=r/up;}
 vec3 A=hue(h*5.1+tm*.02),B=hue(h*5.1+.22+.25*fract(h*7.)+tm*.02),C=hue(h*5.1+.55+tm*.02);A=mix(A,A*A,.5);
 vec3 c=mix(B,A,smoothstep(.15,.75,x));float v=abs(sin(a*(U?11.:9.)+.6*sin(r*6.)));c*=.35+.75*smoothstep(.02,.22,v);
 float ey=length(p-(a>-.12?vec2(.50,.44):vec2(.34,-.30)));c=mix(c,C,smoothstep(.14,.12,ey));c=mix(c,vec3(.02),smoothstep(.09,.075,ey));c=mix(c,vec3(1.),smoothstep(.04,.03,length(p-(a>-.12?vec2(.48,.47):vec2(.32,-.28)))));
 float ed=smoothstep(.80,.90,x);float dt=smoothstep(.30,.2,length(vec2(fract(a*5.5)-.5,(x-.93)*7.)));c=mix(c,vec3(.015,.012,.03),ed);c=mix(c,mix(vec3(1.),C,.4),ed*dt);
 return vec4(c*(.55+.55*x+1.1*lv),smoothstep(1.,.985,x));}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float asp=u_resolution.y/min(u_resolution.x,u_resolution.y);
 vec3 cA=hue(tm*.018+.50),cB=hue(tm*.018+.80);float nn=n2(uv*1.6+vec2(tm*.1,-tm*.07));vec3 col=mix(cA,cB,smoothstep(-1.4,1.4,uv.y+.6*nn));col=col*col*(.13+.16*nn+.10*H_l);
 for(int i=0;i<3;i++){float f=float(i);float a=uv.x*(1.1+.3*f)+uv.y*.55+f*1.9+tm*.07;col+=hue(tm*.03+f*.2)*pow(.5+.5*sin(a*3.),9.)*.10;}
 vec2 g=uv*6.+vec2(tm*.25,-tm*.5);vec2 gi=floor(g);float gh=h2(gi);col+=hue(gh*4.)*step(.62,gh)*smoothstep(.12,.0,length(fract(g)-.5-.25*vec2(sin(tm+gh*30.),cos(tm*.8+gh*20.))))*(.18+.9*band(.02+.1*gh));
 for(int i=0;i<24;i++){float f=float(i),dp=(f+1.)/24.,h=h1(f*3.7+1.),q=h1(f*8.3+2.);float sz=mix(.16,.66,dp*dp)*(.85+.3*h),sp=(.10+.16*q)*(.5+dp);
  vec2 o=vec2(1.25*sin(tm*(.21+.20*h)+f*2.4)+.18*sin(tm*1.3+f),mod(f*1.618+tm*sp,2.*asp+1.2)-asp-.6+.13*sin(tm*(1.1+q)+f*2.));
  vec2 p=uv-o;if(dot(p,p)>sz*sz*2.6)continue;float hd=.55*cos(tm*(.21+.20*h)+f*2.4)*-1.+.25*sin(tm*.7+f);p=rot(hd)*p/sz;
  float lv=band(.006+.20*h),fl=sin(tm*(7.+5.*q)+f*2.),op=mix(.22,1.,.5+.5*fl)*(1.+.12*lv);float sd=p.x<0.?-1.:1.;float tilt=.18*sin(tm*.9+f*3.);op*=1.+sd*tilt;
  vec2 w=vec2(abs(p.x)/op,p.y-.10*(1.-op)*abs(p.x));vec4 c=wing(w,h+.01,lv);float li=.55+.55*op+.25*sd*tilt;float gs=smoothstep(.10,.0,abs(w.x*.8+w.y*.6-.3-.5*fl))*.35;c.rgb=c.rgb*li+gs*c.a;
  // shadow, wings, body
  vec4 s=wing(vec2(abs(p.x-.10)/op,p.y+.13),h+.01,0.);col*=1.-.40*s.a*dp;float near=mix(.45,1.,dp);col=mix(col,mix(cA*.12,c.rgb,near),c.a*.96);col+=hue(h*5.1+tm*.02)*exp(-dot(p,p)*1.6)*.10*(.3+2.*lv)*near;
  float bd=length(vec2(p.x,(p.y-.02)/7.))-.035;col=mix(col,vec3(.03,.02,.04)+.35*smoothstep(.03,.0,abs(p.x+.012))*near,smoothstep(.012,-.012,bd));
  vec2 an=vec2(abs(p.x)-.02-.22*pow(max(p.y-.22,0.),.9),p.y);float at=smoothstep(.016,.004,abs(an.x))*step(.24,p.y)*step(p.y,.56);col=mix(col,vec3(.03),at);}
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
