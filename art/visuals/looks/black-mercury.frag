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
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Black Mercury: liquid chrome in black and white, stirred by whirlpools, with colour only on the edges.
float tm;
float hgt(vec2 p){
 for(int i=0;i<4;i++){float f=float(i);
  vec2 o=vec2(.62*sin(tm*(.37+.06*f)+f*1.9),1.15*cos(tm*(.29+.05*f)+f*2.4));
  vec2 d=p-o;float l=dot(d,d);
  p=o+rot((mod(f,2.)*2.-1.)*(2.6+1.0*sin(tm*.5+f)+.7*H_b)*exp(-l*1.25))*d;
 }
 p+=.22*sin(p.yx*2.3+vec2(tm*.9,-tm*.7));
 float h=sin(p.x*3.1+tm*.6+1.1*sin(p.y*1.9-tm*.4))+.55*sin(p.y*4.3-tm*.8+1.3*sin(p.x*2.7))+.30*sin((p.x+p.y)*7.+tm*1.3)*(.5+1.3*H_m);
 return h*.30;
}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t*1.15;
 vec2 p=rot(.22*tm)*uv*(1.02-.05*H_k);
 float e=.006,h=hgt(p),hx=hgt(p+vec2(e,0)),hy=hgt(p+vec2(0,e));
 vec2 g=vec2(hx-h,hy-h)/e;
 // rings run out across the liquid on every beat
 float age=-.17*log(max(H_k,.003)),r=length(uv),wv=(r-age*5.5);
 g+=normalize(uv+1e-4)*sin(wv*16.)*exp(-wv*wv*10.)*.9*smoothstep(.02,.3,H_k);
 // small shivers from the high notes
 g+=(vec2(n2(p*14.+tm*3.),n2(p*14.-tm*3.+9.))-.5)*H_h*H_h*2.2;
 vec3 n=normalize(vec3(-g,.85));
 vec3 v=normalize(vec3(uv*.32,-1.)),R=reflect(v,n);
 vec3 col=vec3(0);
 for(int i=0;i<3;i++){                      // a touch of colour split, like light through oil
  float k=float(i)-1.;vec3 q=normalize(R+vec3(.030,.018,0.)*k*(.5+1.*H_l));
  float a=atan(q.y,q.x),z=q.z;
  float bar=smoothstep(.10,.42,sin(z*7.5+a*1.0+tm*.9))*smoothstep(-.95,-.2,z+.6*sin(a*2.-tm*.5));
  float win=smoothstep(.80,.93,dot(q,normalize(vec3(-.55,.65,.5))))+smoothstep(.86,.95,dot(q,normalize(vec3(.7,-.3,.45))));
  col[i]=.012+bar*.62+win*.9;
 }
 float fr=pow(1.-max(n.z,0.),2.5);
 vec3 rim=mix(vec3(1.,.02,.10),vec3(.05,.14,1.),smoothstep(-.35,.35,h+.35*sin(tm*.3)));
 col+=rim*fr*(.10+.75*H_m)*smoothstep(.2,.8,fr);
 // the low end pushes a coloured glow up through the valleys
 float vl=smoothstep(-.10,-.50,h);
 col+=mix(vec3(.75,.02,.12),vec3(.10,.10,.95),.5+.5*sin(tm*.27))*vl*(.04+.85*H_b*H_b);
 col*=.55+.45*smoothstep(-.6,.35,h);
 col=1.-exp(-col*1.6);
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
