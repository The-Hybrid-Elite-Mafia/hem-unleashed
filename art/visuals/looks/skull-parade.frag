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
// Skull Parade: a crowd of painted chrome skulls banging their heads and singing along. Their jaws are the bass.
float tm,z0;const vec3 G=vec3(2.35,2.55,3.4);
float smin(float a,float b,float k){float h=max(k-abs(a-b),0.)/k;return min(a,b)-h*h*k*.25;}
float smax(float a,float b,float k){return -smin(-a,-b,k);}
float rb(vec3 p,vec3 b,float r){p=abs(p)-b;return length(max(p,0.))+min(max(p.x,max(p.y,p.z)),0.)-r;}
float skull(vec3 p,float jaw,out float part){
 p.x=abs(p.x);part=0.;
 float d=length((p-vec3(0.,.24,-.08))/vec3(1.,.98,1.14))-.62;
 d=smin(d,rb(p-vec3(0.,-.10,.22),vec3(.24,.18,.18),.12),.18);            // face
 d=smin(d,length((p-vec3(.33,-.04,.33))/vec3(1.,.7,.8))-.14,.12);          // cheeks
 d=smin(d,length((p-vec3(.0,.22,.50))/vec3(2.4,.45,.6))-.16,.10);          // brow
 float eye=length((p-vec3(.225,.075,.56))/vec3(1.,.92,1.2))-.155;d=smax(d,-eye,.05);
 vec3 q=p-vec3(0.,-.13,.60);q.xy=rot(-.38)*q.xy;float nose=max(abs(q.x)-.055,abs(q.y)-.085)-.02;d=smax(d,-max(nose,abs(p.z-.60)-.2),.03);
 // top teeth
 float tx=abs(fract(p.x*8.5+.5)-.5)/8.5;float up=rb(p-vec3(0.,-.345,.35),vec3(.20,.065,.10),.035);up=smax(up,.012-tx,.02);
 vec3 j=p-vec3(0.,-.18,-.02);j.yz=rot(-jaw)*j.yz;float jb=rb(j-vec3(0.,-.40,.26),vec3(.17,.06,.13),.10);jb=smin(jb,rb(j-vec3(.30,-.22,.02),vec3(.03,.18,.07),.05),.12);
 float jx=abs(fract(j.x*8.5+.5)-.5)/8.5;float lo=rb(j-vec3(0.,-.275,.35),vec3(.18,.055,.08),.03);lo=smax(lo,.012-jx,.02);
 d=min(d,jb);float te=min(up,lo);if(te<d){d=te;part=1.;}if(eye<.03&&d>-.02)part=2.;
 return d;
}
float map(vec3 p,out vec3 id,out float part){
 vec3 q=p;float row=floor(q.y/G.y+.5);q.x+=mod(row,2.)*G.x*.5+.35*sin(tm*.5+row);
 vec3 c=floor(q/G+.5);c.y=row;id=c;q-=c*G;part=0.;
 float h=h2(c.xy+c.z*7.3);
 // leave a lane for the camera
 float lane=length((c.xy*G.xy-vec2(mod(row,2.)*G.x*.5+.35*sin(tm*.5+row),0.)));
 float far=length(q)-1.14;
 float wall=min(min(.5*G.x-abs(q.x),.5*G.y-abs(q.y)),.5*G.z-abs(q.z))+.18;
 if(lane<1.45)return max(wall,.14);
 if(far>.35)return min(far,max(wall,.14));
 float b=band(.006+.05*h);
 vec3 ce=vec3(c.x*G.x-mod(row,2.)*G.x*.5-.35*sin(tm*.5+row),c.y*G.y,c.z*G.z)-vec3(0.,0.,z0);
 vec3 fz=normalize(-ce),fx=normalize(cross(vec3(0,1,0),fz)),fy=cross(fz,fx);q=vec3(dot(q,fx),dot(q,fy),dot(q,fz));q.xz=rot(.40*sin(tm*.7+h*20.))*q.xz;
 q.yz=rot(.26*sin(tm*6.28*.95+h*1.5)*(.35+H_b)+.10*sin(tm+h*9.))*q.yz;q.xy=rot(.22*sin(tm*.9+h*30.))*q.xy;
 return min(skull(q/1.13,.06+.42*b+.16*H_k,part)*.88,max(wall,.14));
 return min(skull(q/1.13,.06+.42*b+.16*H_k,part)*.88,max(wall,.14));
}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*2.3;
 vec3 ro=vec3(.35*sin(tm*.4),.35*cos(tm*.33),z0),rd=normalize(vec3(uv*.72,1.02));
 rd.xy=rot(.55*sin(tm*.23)+.09*tm)*rd.xy;rd.xz=rot(.30*sin(tm*.29))*rd.xz;rd.yz=rot(.22*sin(tm*.37))*rd.yz;
 float t=.2,d=1.,pt=0.;vec3 id=vec3(0);bool hit=false;
 for(int i=0;i<64;i++){d=map(ro+rd*t,id,pt);if(d<.0016*t+.0012){hit=true;break;}t+=clamp(d*.95,.012,1.1);if(t>21.)break;}
 float a=atan(uv.y,uv.x+1e-5),r=length(uv);
 vec3 bg=mix(hue(.76+tm*.03),hue(.06+tm*.03),.5+.5*sin(a*4.+3./(r+.3)-tm*1.8));bg=bg*bg*(.10+.30*H_l)*smoothstep(.0,.8,r);vec3 col=bg;
 if(hit){
  vec3 p=ro+rd*t,w;float e=.002+.001*t,q;vec3 n=normalize(vec3(map(p+vec3(e,0,0),w,q)-d,map(p+vec3(0,e,0),w,q)-d,map(p+vec3(0,0,e),w,q)-d)),R=reflect(rd,n);
  float h=h2(id.xy+id.z*7.3),b=band(.006+.05*h);
  vec3 c=hue(h*1.9+.11*id.z+tm*.02);c=mix(c,c*c,.6);
  float L1=smoothstep(.70,.97,dot(R,normalize(vec3(-.45,.75,-.45)))),L2=smoothstep(.72,.96,dot(R,normalize(vec3(.8,.1,-.45)))),df=max(dot(n,normalize(vec3(-.4,.6,-.7))),0.),fr=pow(1.-max(dot(n,-rd),0.),3.);
  float hz=smoothstep(-.15,.08,R.y)*smoothstep(.5,.08,R.y);
  if(pt<.5)col=c*(.08+.45*df)+(c+.25)*L1*1.35+c*L2*.9+c.yzx*fr*.75+c*hz*.45;
  else if(pt<1.5)col=vec3(1.,.93,.80)*(.15+.75*df)+vec3(1.)*L1*.6;
  else col=hue(h*1.9+.45+tm*.05)*(.35+2.4*b+.8*H_k);
  col=mix(bg,col,exp(-t*t*.0075));
 }
 col=1.-exp(-col*1.75);H_out=vec4(clamp(col,0.,1.),1.);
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
