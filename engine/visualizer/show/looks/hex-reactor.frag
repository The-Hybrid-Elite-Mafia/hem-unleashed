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
// Hex Reactor: a rolling floor of glowing six sided pistons. Rings of colour race across it on the beat.
float tm;
vec4 hex(vec2 p){const vec2 s=vec2(1.,1.7320508);vec4 c=floor(vec4(p,p-vec2(.5,.8660254))/s.xyxy)+.5;vec4 h=vec4(p-c.xy*s,p-(c.zw+.5)*s);return dot(h.xy,h.xy)<dot(h.zw,h.zw)?vec4(h.xy,c.xy*s):vec4(h.zw,(c.zw+.5)*s);}
float ed(vec2 p){p=abs(p);return max(dot(p,vec2(.5,.8660254)),p.x);}
float lift(vec2 c){float r=length(c-vec2(0.,tm*2.4+3.)),h=h2(c*3.1);return .40*sin(r*1.1-tm*3.2)+.95*band(.006+.22*h*h)+.30*h+.30*sin(c.x*.7+tm)*sin(c.y*.5-tm*.7);}
float map(vec3 p,out vec4 h){h=hex(p.xy);float z=lift(h.zw);float d=max(ed(h.xy)-.455,p.z-z);float e=max(.5-ed(h.xy),.03)*1.05;d=min(d,p.z+1.1);return min(max(d,-9.),d>e&&p.z<z+1.8?e:max(d,p.z-2.6));}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;
 vec3 ro=vec3(1.4*sin(tm*.31),tm*2.4-1.6,5.6+.6*sin(tm*.43)),ta=vec3(1.0*sin(tm*.31+.7),tm*2.4+.9+.4*sin(tm*.5),0.);
 vec3 f=normalize(ta-ro),r=normalize(cross(f,vec3(sin(.5*sin(tm*.29)),0.,1.))),u=cross(r,f);
 uv=rot(.35*sin(tm*.37))*uv;vec3 rd=normalize(uv.x*r+uv.y*u+1.22*f);
 float t=max((ro.z-3.4)/max(-rd.z,.05),0.),d=1.;if(rd.z>-.02)t=0.;vec4 h=vec4(0);bool hit=false;
 for(int i=0;i<72;i++){d=map(ro+rd*t,h);if(d<.002*t){hit=true;break;}t+=clamp(d*.70,.010,.9);if(t>17.)break;}
 hit=t<15.5;
 vec3 bg=mix(hue(.60+tm*.02),hue(.85+tm*.02),.5+.5*sin(uv.x*2.+tm*.4));bg=bg*bg*.35;vec3 col=bg;
 if(hit){
  vec3 p=ro+rd*t;vec2 c=h.zw;float z=lift(c),rc=length(c-vec2(0.,tm*2.4+3.)),rn=h2(c*3.1);
  vec3 b=hue(.055*rc-tm*.07+.18*rn);b=mix(b,b*b,.7);vec3 b2=hue(.055*rc-tm*.07+.18*rn+.42);
  bool top=p.z>z-.02;float e=ed(h.xy);
  float ring=exp(-pow(rc-(1.-H_k)*9.,2.)*.5)*smoothstep(.02,.4,H_k);
  float px=t*2./min(u_resolution.x,u_resolution.y);
  if(top){float bev=smoothstep(.36,.45,e),in_=smoothstep(.27+px,.25-px,e),ln=smoothstep(.025+px,.0,abs(e-.31));
   col=vec3(.05,.055,.07)+b*(.18+.25*bev)+b2*ln*(1.0+.4*H_l)+b*in_*(.40+1.3*band(.006+.22*rn*rn))+vec3(1.)*pow(max(dot(reflect(rd,vec3(0,0,1)),normalize(vec3(.3,.8,.6))),0.),18.)*.45;
  }else{vec2 n2=normalize(h.xy);float s=fract(p.z*3.-tm*1.5);float v=(z-p.z);
   col=b*(.10+.55*exp(-v*.9))*(.5+.5*dot(n2,normalize(vec2(-.5,-.8)))*.8)+b2*smoothstep(.12,.0,abs(s-.5)-.03)*exp(-v*.7)*.75+b*exp(-v*5.)*1.2;}
  col+=(b+.1)*ring*.35;
  col=mix(bg,col,smoothstep(15.5,8.,t));
 }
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
