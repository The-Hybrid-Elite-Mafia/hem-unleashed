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
// Lava Lamp: big glossy blobs of melted candy that split, merge and bounce off the bass.
float tm;vec3 kc;
float field(vec2 p){float s=0.;kc=vec3(0);float w=0.;
 for(int i=0;i<13;i++){float f=float(i),h=h1(f*3.7+1.),g=h1(f*7.1+2.);
  float b=band(.006+.017*f);
  vec2 o=vec2(.95*sin(tm*(.33+.30*h)+f*2.4)+.18*sin(tm*1.7+f),1.95*sin(tm*(.27+.28*g)*(h>.5?1.:-1.)+f*1.7));
  float R=.20+.20*g+.20*b+.05*H_k;
  vec2 d=p-o;d.y*=1.-.22*sin(tm*1.3+f);float k=R*R/(dot(d,d)+.05);k*=k*.35+.65;s+=k;
  vec3 c=hue(f*.137+tm*.025);c=mix(c,c*c,.55);float q=pow(k,1.25);kc+=c*q;w+=q;}
 kc/=max(w,1e-4);return s;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;vec2 p=rot(.35*sin(tm*.23))*uv;p+=.06*vec2(sin(p.y*4.+tm*1.4),sin(p.x*4.-tm*1.1));
 float e=.012,s=field(p);vec3 c=kc;float sx=field(p+vec2(e,0)),sy=field(p+vec2(0,e));
 float H=log(max(s,1.)+.0),Hx=log(max(sx,1.)),Hy=log(max(sy,1.));H=sqrt(H+.0004)*1.1;Hx=sqrt(Hx+.0004)*1.1;Hy=sqrt(Hy+.0004)*1.1;
 vec3 n=normalize(vec3(-(Hx-H)/e*.42,-(Hy-H)/e*.42,1.));
 vec3 L=normalize(vec3(-.5,.7,.6)),R=reflect(vec3(0,0,-1),n);
 float df=max(dot(n,L),0.),sp=pow(max(dot(R,L),0.),40.),fr=pow(1.-n.z,1.6);
 float win=smoothstep(.10,.0,abs(R.x+.35)-.10)*smoothstep(.10,.0,abs(R.y-.42)-.16);
 vec3 blob=c*(.22+.75*df)+c*c*.35+vec3(1.)*(sp*.6+win*.55)+c.zxy*fr*.75+c*H_l*.25;
 // backlight turning slowly through the colours
 float a=atan(uv.y,uv.x+1e-5),r=length(uv);
 vec3 bg=mix(hue(.02*tm+.55+.12*uv.y),hue(.02*tm+.88),.5+.5*sin(a*2.+r*3.-tm*.9));bg=bg*bg*(.16+.22*H_b);bg+=c*c*smoothstep(.35,1.,s)*.55;
 // little bubbles rising
 vec2 q=vec2(uv.x*5.,uv.y*5.-tm*1.6);vec2 id=floor(q);float h=h2(id);q=fract(q)-.5-.3*vec2(sin(tm*2.+h*20.),h-.5);float br=.05+.10*h*H_h*2.;float bd=length(q);
 bg+=hue(h*3.)*step(.70,h)*(smoothstep(br,br-.03,bd)*.18+smoothstep(.02,.0,abs(bd-br))*.5);
 vec3 col=mix(bg,blob,smoothstep(1.,1.10,s));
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
