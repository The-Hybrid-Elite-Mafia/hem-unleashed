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
// Tentacles: fat striped arms coiling round you, every one its own colours, squeezing on the low end.
float tm,z0;
vec2 path(float z){return vec2(.9*sin(z*.21)+.3*sin(z*.47),.8*sin(z*.17+1.));}
float arm(vec3 p,float f,out vec2 id){
 vec2 c=p.xy-path(p.z);float n=5.-f*1.,dir=1.-2.*f,w=TAU/n;
 float a=atan(c.y,c.x)+dir*(p.z*(.42-.08*f)+.8*sin(p.z*.5+tm*.9+f*2.))+tm*(.55*dir),r=length(c);
 float s=floor(a/w+.5);a-=s*w;s=mod(s,n);
 float R=1.55+f*1.15+.28*sin(tm*1.1+s*2.3+p.z*.6)-.25*H_b;
 float b=band(.006+.04*s+.05*f);
 float rad=(.40+.12*f)+.05*sin(p.z*7.-tm*6.+s)+.17*b*(.5+.5*sin(p.z*1.8-tm*7.+s*2.));
 vec2 q=vec2(r*cos(a)-R,r*sin(a));id=vec2(s+f*8.,atan(q.y,q.x));
 float d=length(q)-rad;
 // suckers on the inside
 float sz=fract(p.z*2.2)-.5;vec2 k=vec2(abs(q.y)-.13,sz/2.2);
 float su=(abs(length(k)-.075)-.028);if(q.x<0.)d-=.035*smoothstep(.03,-.02,su);
 return d*.62;
}
float map(vec3 p,out vec2 id){vec2 i2;float a=arm(p,0.,id),b=arm(p,1.,i2);if(b<a){id=i2;return b;}return a;}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;z0=tm*2.6;
 vec3 ro=vec3(path(z0)+.25*vec2(sin(tm*.8),cos(tm*.6)),z0),f=normalize(vec3(path(z0+2.5)-path(z0-.5),3.)),r=normalize(cross(vec3(0,1,0),f)),u=cross(f,r);
 uv=rot(.5*sin(tm*.31)-.12*tm)*uv;vec3 rd=normalize(uv.x*r+uv.y*u+.86*f);
 float t=.1,d=1.;vec2 id=vec2(0);bool hit=false;
 for(int i=0;i<60;i++){d=map(ro+rd*t,id);if(d<.0018*t+.001){hit=true;break;}t+=clamp(d,.01,.7);if(t>17.)break;}
 vec3 bg=hue(.62+.25*sin(tm*.13)+.15*length(uv));bg=bg*bg*.16;vec3 col=bg;
 if(hit){
  vec3 p=ro+rd*t;float e=.003+.001*t;vec2 w;vec3 n=normalize(vec3(map(p+vec3(e,0,0),w)-d,map(p+vec3(0,e,0),w)-d,map(p+vec3(0,0,e),w)-d));
  float k=id.x*.237+.03*tm,s=.5+.5*sin(p.z*4.4+2.*sin(id.y*2.)-tm*3.);
  vec3 A=hue(k),B=hue(k+.30+.12*sin(id.x*3.));A=mix(A,A*A,.6);B=mix(B,B*B,.5);
  vec3 b=mix(A,B,smoothstep(.38,.62,s));float dot_=smoothstep(.9,.97,sin(p.z*13.)*sin(id.y*5.+p.z));b=mix(b,vec3(1.,.95,.7),dot_*.8);
  vec3 L=normalize(ro+f*1.2+u*.9-p);float df=max(dot(n,L),0.),sp=pow(max(dot(reflect(rd,n),L),0.),34.),fr=pow(1.-max(dot(n,-rd),0.),3.);
  float ao=clamp(map(p+n*.35,w)/.22,0.,1.);
  col=b*(.10+.95*df)*(.35+.65*ao)+vec3(1.)*sp*.75+hue(k+.55)*fr*.75*(.5+H_l)+b*band(.006+.04*mod(id.x,8.))*.6*s;
  col=mix(bg,col,exp(-t*t*.010));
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
