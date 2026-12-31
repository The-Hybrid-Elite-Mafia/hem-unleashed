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
uniform sampler2D u_image;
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
void H_groove(){float g=min(K_SHAKE,2.);H_A=g*u_move.x;H_S=g*.60*u_move.y;H_Z=max(1.-g*(.12*u_move.z+.05*u_move.w),.5);}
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

vec4 pic(vec2 q){if(abs(q.x-.5)>.5||abs(q.y-.5)>.5)return vec4(0.);return texture(u_image,q);}
float lum(vec2 q){return dot(pic(q).rgb,vec3(.35,.45,.2));}
// Photo Storm: copies of your picture come flying out of a swirling tunnel of colour, each one jumping to its own note.
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t;vec2 cn=.16*vec2(sin(tm*.43),cos(tm*.37));vec2 v=uv-cn;float r=length(v)+1e-4,a=atan(v.y,v.x+1e-5);
 float z=.8/r+tm*2.2,sw=a+.25*z-.5*tm;vec3 A=hue(.06*z+tm*.03),B=hue(.06*z+tm*.03+.4);A=mix(A,A*A,.6);B=mix(B,B*B,.6);
 float rib=smoothstep(-.15,.15,sin(sw*6.)),rg=pow(.5+.5*sin(z*3.),6.);vec3 col=mix(A,B,rib)*(.30+.30*band(.01+.05*fract(z*.12)))+A.zxy*rg*.30*(.4+H_m);
 float ln=pow(abs(cos(sw*3.)),40.);col+=(B+.2)*ln*.35;col*=smoothstep(.0,.75,r)*1.25;
 vec2 sz=vec2(textureSize(u_image,0));float asp=sz.x/sz.y;vec2 hs=vec2(asp,1.)/max(max(asp,1.),.001);
 float T=tm*.85,b0=floor(T),fr=T-b0;const float N=11.;
 for(int i=0;i<11;i++){float f=float(i),id=b0-f+N,dz=(N-1.-f+1.-fr);  // far ones first
  float h=h1(id*1.7+3.),g=h1(id*3.9+8.),Z=.42+dz*.82,q=id*2.39996+.45*tm*(h>.5?1.:-1.)*.5;float near=smoothstep(.42,1.05,Z),far=smoothstep(N*.82+.3,N*.6,Z);
  vec2 o=cn*(1.-1./Z)+vec2(cos(q)*.80,sin(q)*1.30)*(.60+.6*g)/Z;float lv=band(.006+.20*g),R=.74*(1.+.35*lv+.10*H_k)/Z;
  vec2 d=rot(.35*sin(tm*(.6+h)+id*2.))*(uv-o);float yw=.75*sin(tm*(.8+.5*g)+id);d.x/=max(cos(yw),.3);
  if(abs(d.x)>R*1.35||abs(d.y)>R*1.35)continue;
  vec2 q0=d/(R*hs)*.5+.5;vec2 dir=vec2(sin(yw),.12)*.022;float side=0.,k0=0.;
  float shd=pic(q0+vec2(.05,.07)).a;col*=1.-.45*shd*near*far;
  for(int j=6;j>0;j--){float al=pic(q0+dir*float(j)*.55).a;if(al>.5){side=1.;k0=float(j)/6.;}}
  vec3 ec=hue(id*.137+tm*.05);col=mix(col,ec*(1.05-.65*k0),side*near*far*smoothstep(.08,.3,R)*.85);
  vec4 c=pic(q0);float sh=exp(-pow((q0.x+q0.y*.6-fract(tm*.3+h)*3.+.7)*6.,2.));vec3 k=c.rgb*(.90+.5*lv)+c.a*sh*.22*(.3+c.rgb);
  k=mix(k,A*.5*c.a,.55*(1.-far));col=mix(col,col*(1.-c.a)+k,near*far);
 }
 H_out=vec4(clamp(col,0.,1.),1.);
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
