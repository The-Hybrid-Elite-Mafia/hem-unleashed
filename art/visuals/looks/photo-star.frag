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

vec4 pic(vec2 q){if(abs(q.x-.5)>.5||abs(q.y-.5)>.5)return vec4(0.);return texture(u_image,q);}
float lum(vec2 q){return dot(pic(q).rgb,vec3(.35,.45,.2));}
// Photo Star: your picture, cut out thick like metal and turning in front of a storm of light.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,r=length(uv)+1e-4,a=atan(uv.y,uv.x+1e-5);
 // light storm behind it
 float sw=a+2.2/(r+.35)-tm*.7,z=.55/r+tm*1.3;vec3 col=vec3(0);
 vec3 b1=hue(.09*z+tm*.03+.5*sin(sw)*.3),b2=hue(.09*z+tm*.03+.45);b1=mix(b1,b1*b1,.6);b2=mix(b2,b2*b2,.6);
 float ar=pow(.5+.5*sin(sw*5.),3.),ar2=pow(.5+.5*sin(-sw*3.+z*2.),4.);col=(b1*ar*.55+b2*ar2*.45)*smoothstep(.05,.9,r)*(.75+.5*H_l);
 float N=64.,s=floor(a/TAU*N+.5),da=(a/TAU*N-s)/N*TAU*r,lv=band(.006+.20*abs(fract(s/N+.25)*2.-1.)),L=.05+.75*lv;
 vec3 bc=hue(s/N+tm*.06);col+=bc*smoothstep(.030,.012,abs(da))*smoothstep(.02,0.,abs(r-.98-L*.5)-L*.5)*.9+bc*exp(-abs(da)*20.)*exp(-max(r-.98-L,0.)*8.)*step(.95,r)*.18;
 // the cut out
 vec2 sz=vec2(textureSize(u_image,0));float asp=sz.x/sz.y;vec2 hs=vec2(asp,1.)*min(.80/asp,1.02);float k=1.+.12*H_b+.06*H_k;hs*=k;
 float yw=.62*sin(tm*.85),pt=.26*sin(tm*.63+1.),rl=.10*sin(tm*.5);
 vec3 ro=vec3(0.,.04*sin(tm*1.1),-4.),rd=normalize(vec3(uv,4.));ro.xy=rot(rl)*ro.xy;rd.xy=rot(rl)*rd.xy;ro.yz=rot(pt)*ro.yz;rd.yz=rot(pt)*rd.yz;ro.xz=rot(yw)*ro.xz;rd.xz=rot(yw)*rd.xz;
 // glow round its edge
 float gl=0.;for(int i=0;i<14;i++){float f=float(i),q=f*2.39996,rr=.035+.018*f;vec3 p=ro+rd*(-ro.z/rd.z);gl+=pic((p.xy+rr*vec2(cos(q),sin(q)))/hs*.5+.5).a;}
 gl/=14.;col=col*(1.-.45*gl)+hue(tm*.07+.1)*gl*gl*(.35+.9*H_b+.5*H_k);
 const float TH=.10;vec4 front=vec4(0.);bool side=false;float dep=0.;vec2 fq=vec2(0.);
 for(int i=0;i<20;i++){float f=float(i)/19.,zz=mix(-TH,TH,f);vec3 p=ro+rd*((zz-ro.z)/rd.z);vec2 q=p.xy/hs*.5+.5;vec4 c=pic(q);
  if(i==0){front=c;fq=q;if(c.a>.99)break;}else if(c.a>.5){side=true;dep=f;fq=front.a>.02?fq:q;break;}}
 if(side){vec4 c=pic(fq);vec3 e=mix(hue(tm*.07+.1+dep*.25),vec3(.9,.92,1.),.35);col=e*(.75-.62*dep)*(.7+.6*H_l)+c.rgb*.15;}
 if(front.a>0.){vec2 e=vec2(2.5)/sz+.0015;vec2 g=vec2(lum(fq+vec2(e.x,0.))-lum(fq-vec2(e.x,0.)),lum(fq+vec2(0.,e.y))-lum(fq-vec2(0.,e.y)));
  vec3 n=normalize(vec3(-g*2.2+vec2(-sin(yw),sin(pt))*.9,1.)),Lt=normalize(vec3(.7*sin(tm*.9),.7,.75));float sp=pow(max(reflect(-Lt,n).z,0.),14.);
  float sh=exp(-pow((fq.x+fq.y*.6-fract(tm*.22)*3.+.7)*7.,2.));
  vec3 c=front.rgb*(.92+.30*H_l+.25*H_k)+front.a*(vec3(1.)*(sp*.30+sh*.22)*(.25+lum(fq)*1.2));col=col*(1.-front.a)+c;
 }
 // beads of light in orbit, some in front and some behind
 for(int i=0;i<26;i++){float f=float(i),q=f/26.*TAU+tm*.9,h=band(.006+.009*f);vec3 p=vec3(cos(q),.0,sin(q))*1.08;p.y+=.10*sin(q*3.+tm*2.);p.xy=rot(.35*sin(tm*.4))*p.xy;p.yz=rot(.42)*p.yz;float pp=4./(4.-p.z);vec2 d=uv-p.xy*pp*vec2(.92,1.);float R=(.016+.040*h)*pp,m=length(d);
  bool fr=p.z>0.;if(fr||front.a<.5&&!side)col+=hue(f/26.+tm*.05)*(R*R*.55/(m*m+R*R*.25))*(.35+.8*h)*smoothstep(R*7.,R*2.,m);}
 float cut=max(front.a,side?1.:0.);vec3 hot=1.-exp(-col*1.6);col=mix(hot,min(col*1.02,1.),cut);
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
