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

// Picture to 3D. Bright parts of the picture stand up and move with the song.
const int M=0;
const float TAU=6.2831853;
float tm,asp;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
float tri(float x){return abs(fract(x*.5)*2.-1.);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.1;}
vec3 pic(vec2 q){return texture(u_image,q).rgb;}
float lum(vec2 q){const vec3 k=vec3(.38,.42,.20);vec3 c=pic(q)*.12;
 for(int i=0;i<8;i++){float a=float(i)*.7854,e=i%2==0?.010:.021;c+=pic(q+e*vec2(cos(a),sin(a)*asp))*.11;}
 return dot(c,k);}
vec2 path(float z){return vec2(1.6*sin(z*.105)+.4*sin(z*.23),1.3*sin(z*.083+1.)+.3*sin(z*.19));}
float lift(vec2 q){float l=lum(q);l=smoothstep(.04,.85,l);return l*(.40+1.15*band(.01+.22*(1.-l))+.30*H_k);}
// distance to the surface, picture position in q
float map(vec3 p,out vec2 q,out float h){
 if(M==0){vec2 c=p.xy-path(p.z);float a=atan(c.y,c.x)/TAU+.5+(p.z-tm*3.6)*.035*(1.+.5*sin(tm*.6))+.02*tm;
  q=vec2(tri(a*4.),tri(p.z*.13));h=lift(q);return 2.5-1.05*h-length(c);}
 if(M==1){q=vec2(tri(p.x*.17+1.+.10*sin(p.z*.2)),tri(p.z*.15));h=lift(q);return 2.75-abs(p.y-2.75)-1.75*h;}
 if(M==2){float r=length(p.xz);vec2 c=rot(2.9/(r+.35)-tm*.45)*p.xz;q=vec2(tri(1.5+c.x*.30),tri(1.5+c.y*.30*asp*.7));h=lift(q);
  return (p.y+3.1/(r+.55)-.95*h)*.72;}
 {vec2 c=rot(.16*sin(tm*.5)*exp(-.3*dot(p.xy,p.xy))+.1*sin(tm*.3))*p.xy;q=vec2(tri(1.5+c.x*.92/asp),tri(1.5+c.y*.92));}h=lift(q);return (-p.z-.62*h)*.8;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 vec2 s=vec2(textureSize(u_image,0));asp=s.x/s.y;tm=H_t;
 vec3 ro,f;float roll=0.,zoom=1.;
 if(M==0){float z=tm*3.6;ro=vec3(path(z)+.45*vec2(sin(tm*.7),-cos(tm*.7)),z);f=vec3(path(z+3.)-path(z-1.),4.);roll=.35*tm+.4*sin(tm*.5);zoom=.95;}
 else if(M==1){float z=tm*2.6;ro=vec3(1.6*sin(tm*.21),2.75+.2*sin(tm*.33),z);f=vec3(.45*cos(tm*.21),-.16*sin(tm*.27),1.);roll=.30*tm+.5*sin(tm*.42);zoom=.95;}
 else if(M==2){float a=tm*.22;ro=vec3(2.6*cos(a),2.9+.4*sin(tm*.4),2.6*sin(a));f=vec3(0,-1.6,0)-ro;roll=.35*sin(tm*.35);zoom=1.05;}
 else{float a=.62*sin(tm*.42),b=.30*sin(tm*.31);ro=vec3(2.35*sin(a),1.9*sin(b),-2.35*cos(a));f=vec3(.0,.0,-.15)-ro;roll=.14*sin(tm*.37);zoom=1.35;}
 f=normalize(f);vec3 r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);
 uv=rot(roll)*uv;
 vec3 rd=normalize(uv.x*r+uv.y*u+(zoom-.10*H_k)*f);
 float t=.1,h=0.,d=1.;vec2 q=vec2(0);bool hit=false;vec3 g=vec3(0);
 for(int i=0;i<64;i++){vec3 p=ro+rd*t;d=map(p,q,h);
  if(d<.002*t+.002){hit=true;break;}
  float st=clamp(d*.5,.015,.9);
  g+=pic(clamp(q,.0,1.))*exp(-d*5.5)*st*.16*exp(-t*.08);t+=st;if(t>30.)break;}
 vec3 col=vec3(0);
 if(hit){vec3 p=ro+rd*t;float e=.018+.002*t,z;vec2 w;
  vec3 n=normalize(vec3(map(p+vec3(e,0,0),w,z)-d,map(p+vec3(0,e,0),w,z)-d,map(p+vec3(0,0,e),w,z)-d));
  vec3 c=pic(q),L=normalize(M==0?vec3(path(p.z+3.),p.z+3.)-p:vec3(.5,.9,M==3?-.8:.45));
  float dif=max(dot(n,L),0.),sp=pow(max(dot(reflect(rd,n),L),0.),24.),fr=pow(1.-max(dot(n,-rd),0.),3.);
  vec2 ln=abs(fract(q*vec2(64.,64./asp))-.5);float px=t*2./min(u_resolution.x,u_resolution.y);
  float wire=smoothstep(.10,.0,min(ln.x,ln.y))*smoothstep(.05,.008,px);
  col=c*(.22+.95*dif)+c*c*(.6+1.6*H_l+1.3*H_k)+(c+.12)*sp*.9+c*fr*.7+c*wire*(.25+1.1*h);
  col*=exp(-t*(M==1?.075:M==0?.06:.03));
 }else col=pic(vec2(.5)+uv*.12)*.10;
 col+=g;
 col=1.-exp(-col*1.55);float l=dot(col,vec3(.3,.5,.2));col=max(mix(vec3(l),col,1.2),0.);
 H_out=vec4(min(col,1.),1.);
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
