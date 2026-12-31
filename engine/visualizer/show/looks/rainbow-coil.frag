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
// Rainbow Coil: three giant springs wound inside each other, turning opposite ways, with colour racing along the wire.
float tm,z0;
vec2 path(float z){return vec2(.9*sin(z*.15)+.3*sin(z*.33),.8*sin(z*.13+1.));}
float map(vec3 p,out vec3 id){
 vec2 c=p.xy-path(p.z);float a=atan(c.y,c.x)/TAU,r=length(c),best=9.;id=vec3(0);
 for(int i=0;i<3;i++){float f=float(i),dir=mod(f,2.)*2.-1.,P=1.05+.50*f,st=1.+f;
  float ph=dir*a*st+tm*(.55+.12*f)*dir*.9;
  float z=p.z/P*1.+ph,k=floor(z+.5);z=(z-k)*P;
  float s=k*TAU-dir*0.+a*TAU*dir;                               // how far along the wire
  float R=1.15+f*.85+.16*sin(p.z*.9+tm*1.4+f*2.)-.12*H_b+.10*H_k;
  float w=.115+.05*f+.14*band(.008+.035*mod(k,5.)+.02*f);
  vec2 q=vec2(r-R,z*(.92-.12*f));
  // square section wire that twists
  q=rot(a*TAU*2.+k+tm)*q;vec2 d2=abs(q)-w*.72;float d=length(max(d2,0.))+min(max(d2.x,d2.y),0.)-w*.30;
  d*=.74;if(d<best){best=d;id=vec3(f,k,a);}}
 return best;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*2.2;
 vec3 ro=vec3(path(z0),z0),f=normalize(vec3(path(z0+3.)-path(z0-.5),3.5)+vec3(.35*sin(tm*.41),.35*cos(tm*.33),0.)),r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);
 uv=rot(-.16*tm)*uv;vec3 rd=normalize(uv.x*r+uv.y*u+.80*f);
 float t=.1,d=1.;vec3 id=vec3(0);bool hit=false;vec3 gl=vec3(0);
 for(int i=0;i<62;i++){vec3 p=ro+rd*t;d=map(p,id);if(d<.0018*t+.001){hit=true;break;}gl+=hue(id.x*.33+tm*.05+p.z*.05)*exp(-d*10.)*.010;t+=clamp(d*.9,.010,.7);if(t>18.)break;}
 vec3 bg=hue(.62+.02*tm);bg=bg*bg*.05;vec3 col=bg;
 if(hit){
  vec3 p=ro+rd*t;float e=.0025+.001*t;vec3 w;vec3 n=normalize(vec3(map(p+vec3(e,0,0),w)-d,map(p+vec3(0,e,0),w)-d,map(p+vec3(0,0,e),w)-d)),R=reflect(rd,n);
  float dir=mod(id.x,2.)*2.-1.,s=id.z+id.y*dir;
  vec3 b=hue(id.z*dir+id.x*.33+.06*id.y-tm*.25);b=mix(b,b*b,.65);
  float run=pow(.5+.5*sin(id.z*TAU*3.+id.y*2.-tm*6.*dir),8.);
  float L1=smoothstep(.75,.97,dot(R,normalize(vec3(-.4,.8,-.3)))),L2=smoothstep(.70,.96,dot(R,normalize(vec3(.8,-.1,-.5)))),df=max(dot(n,normalize(vec3(-.4,.7,-.6))),0.),fr=pow(1.-max(dot(n,-rd),0.),4.);
  col=b*(.12+.62*df)+(b+.3)*L1*1.2+b*L2*.8+b.yzx*fr*.8+b*run*(.25+.7*H_m);
  col=mix(bg,col,exp(-t*t*.0085));
 }
 col+=gl*(.5+.4*H_l);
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
