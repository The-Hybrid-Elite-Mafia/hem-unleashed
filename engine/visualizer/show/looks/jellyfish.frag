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
// Jellyfish: a whole bloom of glowing jellies swimming up through deep water, each pumping to its own note.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t;
 vec3 col=mix(vec3(.0,.03,.14),vec3(.05,.0,.22),smoothstep(-2.,2.,uv.y));
 // light from above, bent by the water
 vec2 w=uv+.10*vec2(sin(uv.y*3.+tm),cos(uv.x*3.-tm*.8));float a=atan(w.x+.3*sin(tm*.2),3.2-w.y);
 float ray=pow(.5+.5*sin(a*26.+tm*.7+2.*sin(a*9.-tm*.4)),4.)*smoothstep(-2.4,2.,uv.y);
 col+=mix(vec3(.0,.35,.55),vec3(.45,.10,.65),.5+.5*sin(tm*.15+uv.x))*ray*(.22+.35*H_l);
 // drifting specks
 for(int i=0;i<2;i++){float k=float(i);vec2 s=rot(.3*k)*uv*(5.+4.*k)+vec2(.4*tm*(k-.5),-tm*(.7+.4*k));vec2 id=floor(s);float h=h2(id+k*9.);vec2 o=fract(s)-.5-.35*vec2(sin(tm+h*30.),cos(tm*.8+h*20.));col+=hue(h*5.)*step(.72,h)*.0011/(dot(o,o)+.0016)*(.12+.9*H_h);}
 for(int i=0;i<10;i++){float f=float(i),h=h1(f*5.3+2.),g=h1(f*9.1+4.),dp=(f+1.)/10.;
  float sz=mix(.24,.72,dp*dp)*(.85+.3*h),b=band(.006+.021*f),sp=(.16+.16*g)*(.6+.6*dp);
  float y=mod(f*1.37+tm*sp*1.7,6.2)-3.1,x=1.05*(h*2.-1.)+.35*sin(tm*(.35+.2*g)+f*2.);
  float pu=sin(tm*(2.1+.8*h)+f*1.9),op=.86+.16*pu+.22*b;                 // the pump
  y+=.10*sz*pu;
  float lean=.45*cos(tm*(.35+.2*g)+f*2.)+.25*sin(tm*.6+f);
  vec2 q=rot(lean)*(uv-vec2(x,y))/sz;
  if(abs(q.x)>1.6||q.y>1.3||q.y<-3.4)continue;
  vec3 A=hue(h*1.3+f*.21+tm*.03),B=hue(h*1.3+f*.21+.28+tm*.03);A=mix(A,A*A,.5);B=mix(B,B*B,.5);
  // bell
  vec2 e=q/vec2(op,.80-.10*pu-.10*b);float r=length(e);float bell=smoothstep(1.02,.97,r)*smoothstep(-.10,-.02,e.y+.10*sin(e.x*9.+tm*4.)*(1.-abs(e.x)*.4)+.02);
  float z=sqrt(max(1.-r*r,0.)),rim=pow(1.-z,2.2);
  float rib=pow(.5+.5*cos(asin(clamp(e.x/max(sqrt(max(1.-e.y*e.y,.02)),.05),-1.,1.))*14.),5.);
  vec3 c=A*(.12+.95*rim)+B*rib*.38*(.4+z)+vec3(1.)*pow(max(dot(normalize(vec3(e,z)),normalize(vec3(-.45,.75,.5))),0.),22.)*.5+A*(.25+1.6*b*b)*exp(-r*r*2.);
  // organs glowing inside
  float org=smoothstep(.30,.12,length((q-vec2(0,.24))*vec2(1.,1.5))-.05*sin(atan(q.y-.24,q.x)*4.+tm));c+=B*org*(.45+1.5*b);
  // arms and strings trailing under it
  float down=max(-q.y,0.),str=0.;vec3 tc=vec3(0);
  for(int j=0;j<7;j++){float n=float(j)-3.,xx=n*.235*op*exp(-down*.16)+(.05+.13*down)*sin(q.y*(3.1+.3*abs(n))+tm*(3.2+.3*n)+n*1.3+f)*(.6+.4*sin(tm+n));
   float wd=j==2||j==3||j==4?.050*(1.+.6*sin(q.y*11.+n)):.014;float ln=.6+.7*h1(f*3.+n+9.);float fade=smoothstep(2.9*ln,.2,down)*step(q.y,.02);
   float k=wd*wd/((q.x-xx)*(q.x-xx)+wd*wd*.7)*fade;float bead=.55+.45*sin(q.y*16.+tm*7.+n);tc+=mix(A,B,.5+.5*sin(n+down*2.))*min(k,1.6)*bead*(.40+.9*b);}
  float near=mix(.30,1.,dp);
  col+=tc*near*.75*(1.-bell);
  col=mix(col,col*.30+c*near*1.35,bell*.88);
  col+=A*exp(-dot(q,q)*1.6)*.10*near*(.5+b);
 }
 col=1.-exp(-col*2.15);H_out=vec4(clamp(col,0.,1.),1.);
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
