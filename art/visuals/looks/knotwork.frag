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
// Knotwork: an endless weave of candy coloured cable pouring out of a whirlpool, over and under for ever.
float tm;
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;uv+=.14*vec2(sin(tm*.5),cos(tm*.41));
 float r=length(uv)+1e-3,a=atan(uv.y,uv.x+1e-5)/TAU;const float N=9.;
 float lr=log(r)*N/TAU;                          // squares stay square in here
 vec2 p=vec2(a*N+.55*lr+tm*.35,lr*1.-.0*a-tm*(.95)+.25*sin(a*TAU*2.+tm*.7));
 p.x+=.22*sin(p.y*1.3+tm);
 vec2 id=floor(p),f=fract(p);id.x=mod(id.x,N);
 float h=h2(id+vec2(0.,3.)),px=2./min(u_resolution.x,u_resolution.y)*N/TAU/r;
 float b=band(.006+.22*h2(id.yx+5.));
 vec3 col=hue(.6+tm*.02+.05*id.y);col=col*col*.05;
 bool x=h>.72;if(h>.36&&!x)f.x=1.-f.x;
 float W=.170+.07*b;
 for(int pass=0;pass<2;pass++){
  float d,s,z;vec2 g;
  if(x){ // two cables crossing, one hops over the other
   bool up=(pass==1);bool hor=(h>.86)==up;d=hor?f.y-.5:f.x-.5;s=hor?f.x:f.y;z=up?.5+.5*cos((s-.5)*TAU):0.;g=hor?vec2(0.,1.):vec2(1.,0.);
  }else{vec2 c=pass==0?vec2(0):vec2(1);vec2 q=f-c;float l=length(q);d=l-.5;s=atan(abs(q.y),abs(q.x))/1.5707963;z=0.;g=q/max(l,1e-3);if(l>.78)continue;}
  float w=W*(1.+.22*z),u=d/w;
  // shadow under the cable
  col*=1.-.65*smoothstep(1.75,.85,abs(u-.25))*(.6+.4*z);
  float m=smoothstep(1.+px/w,1.-px/w,abs(u));if(m<=0.)continue;
  float nz=sqrt(max(1.-u*u,0.));
  float cid=h2(id*1.7+float(pass)*9.);
  vec3 A=hue(.37*(p.y-s*.0)*.5+.19*id.x+.5*float(pass)+tm*.05),B=hue(.37*p.y*.5+.19*id.x+.5*float(pass)+.33+tm*.05);A=mix(A,A*A,.6);B=mix(B,B*B,.6);
  // twisted two colour rope
  float tw=sin((s*3.+u*.55-tm*1.7)*TAU);vec3 c=mix(A,B,smoothstep(-.12,.12,tw));float gr=smoothstep(.0,.35,abs(tw));
  vec2 gs=vec2(g.x*(h>.36&&!x?-1.:1.),g.y);float ta=TAU*a+1.5708;vec2 wn=rot(TAU*a)*vec2(gs.y,gs.x);
  vec3 n=normalize(vec3(wn*u,nz+.15)),L=normalize(vec3(-.45,.7,.55));
  float df=max(dot(n,L),0.),sp=pow(max(reflect(-L,n).z,0.),24.);
  c=c*(.14+.95*df)*(.45+.55*gr)+vec3(1.)*sp*.55+c*b*1.3+c*pow(1.-nz,2.)*.35;
  c+=(c+.15)*smoothstep(.85,1.,sin((s-tm*1.3+h)*TAU))*H_m*.7;
  col=mix(col,c*(.80+.35*z),m);
 }
 col*=smoothstep(.02,.32,r)*mix(1.,.75,smoothstep(1.4,2.4,r));
 col+=hue(tm*.06)*exp(-r*r*26.)*(.25+1.1*H_b);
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
