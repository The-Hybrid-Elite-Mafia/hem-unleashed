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
// Speaker Wall: a mile high stack of cabinets, every cone punching its own note, wrapped in running lights.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t;
 // fly along the wall
 float tl=.38*sin(tm*.27);vec2 q=rot(.22*sin(tm*.19))*uv;float per=1./(1.-.24*q.x*sin(tm*.23)-.17*q.y*cos(tm*.17));vec2 p=q*per*(1.25+.18*sin(tm*.31))+vec2(tm*.30,tm*.42+.3*sin(tm*.3));
 float px=2.6*per/min(u_resolution.x,u_resolution.y);
 vec2 c=vec2(1.,1.5),id=floor(p/c),f=p-(id+.5)*c;float h=h2(id+3.),ty=h2(id.yx*1.3+7.);
 vec3 A=hue(h*1.0+.13*id.y+tm*.03),B=hue(h*1.0+.13*id.y+.38+tm*.03);A=mix(A,A*A,.55);B=mix(B,B*B,.45);
 // the box
 vec2 bx=abs(f)-vec2(.5,.75)+.05;float bd=length(max(bx,0.))+min(max(bx.x,bx.y),0.)-.03;
 float grain=h2(floor(p*150.))*.03;vec3 col=vec3(.045,.045,.06)+grain+A*.07*(1.+f.y);
 vec2 L=normalize(vec2(.6*sin(tm*.5),.8));
 float bev=smoothstep(-.06,-.02,bd);col=mix(col,vec3(.22,.24,.28)*(.7+.7*dot(normalize(max(bx,0.)*sign(f)+1e-4),L)),bev*step(bd,0.));
 // running light tube round every cabinet
 float per_=atan(f.y/.75,f.x/.5)/TAU;float run=pow(.5+.5*sin(TAU*(per_*3.-tm*.8+h)),3.);col+=B*smoothstep(.014+px,.0,abs(bd+.075))*(.35+.9*run)+B*exp(-abs(bd+.075)*32.)*.22;
 // cones: one big and one small, or two twins
 bool twin=ty>.55;
 for(int i=0;i<2;i++){float k=float(i);vec2 o=twin?vec2(0.,k<.5?-.33:.33):vec2(0.,k<.5?-.20:.47);float R=twin?.30:(k<.5?.40:.165);
  float lv=band(twin?.006+.035*h+.03*k:(k<.5?.005+.022*h:.07+.18*h)),pu=clamp(lv*.75+.10*H_k*(1.-k),0.,1.1);
  vec2 d=f-o;float r=length(d)/R,a=atan(d.y,d.x+1e-5);if(r>1.25)continue;vec2 n=d/max(length(d),1e-4);float li=dot(n,L),s=px/R;
  col*=1.-.55*smoothstep(1.22,.98,r);
  vec3 cc;
  // steel ring with bolts
  float bo=smoothstep(.055,.035,length(vec2((fract(a/TAU*8.)-.5)*TAU/8.,(r-.945))));cc=vec3(.34,.36,.41)*(.55+.6*li)+vec3(.6)*pow(max(li,0.),12.);cc=mix(cc,vec3(.08),bo);
  // rubber surround bulges
  float su=(r-.80)/.10;if(r<.90){float nz=sqrt(max(1.-su*su,0.));cc=vec3(.05,.05,.06)+B*.12+vec3(.35)*pow(max(-su*li*.8+nz*.6,0.),6.)*(.6+pu);}
  // cone moves in and out: rings slide and it lights from inside
  if(r<.70){float x=r/.70,depth=mix(1.,.55,pu);float rib=.5+.5*sin(pow(x,depth)*34.);cc=A*(.16+.55*x*x)*(.72-.40*li)+A*rib*.10+A*pu*(1.25-.6*x)+B*exp(-pow((x-fract(tm*.9+h))*9.,2.))*.30*(.3+H_m);}
  // dome
  float D=.26+.07*pu;if(r<D){float x=r/D,nz=sqrt(max(1.-x*x,0.));vec3 nn=vec3(n*x,nz);float sp=pow(max(dot(nn,normalize(vec3(L*.8,.75))),0.),18.);cc=B*(.18+.62*nz)*(.6+.9*pu)+vec3(1.)*sp*.85+A*pow(1.-nz,2.)*.7;}
  cc=mix(cc,cc*.35,smoothstep(.03+s,.0,abs(r-.70))+smoothstep(.02+s,.0,abs(r-.90)));
  col=mix(col,cc,smoothstep(1.+s,1.-s,r));
  // sound rings leaving the big ones
  col+=A*exp(-pow((r-1.-.25*(1.-H_k))*14.,2.))*.35*H_k*(1.-k);
 }
 // coloured spotlights sweeping the wall
 for(int i=0;i<3;i++){float k=float(i);vec2 o=vec2(1.1*sin(tm*(.5+.13*k)+k*2.),1.7*cos(tm*(.41+.1*k)+k*4.));col+=(col+.03)*hue(k*.33+tm*.06)*exp(-dot(uv-o,uv-o)*1.9)*1.7;}
 col=1.-exp(-col*2.1);H_out=vec4(clamp(col,0.,1.),1.);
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
