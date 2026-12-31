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
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Rain Glass: city lights through a wet window. Every drop holds the whole street upside down.
float tm;
vec3 city(vec2 p,float bl){
 vec3 c=mix(vec3(.02,.03,.10),mix(hue(.72+tm*.015),hue(.95+tm*.015),.5+.5*sin(p.x+tm*.1))*.30,smoothstep(1.6,-1.2,p.y));
 for(int L=0;L<3;L++){float f=float(L);vec2 q=p*(1.25+.55*f)+vec2(tm*(.10+.05*f)*(mod(f,2.)*2.-1.),f*3.7);vec2 id=floor(q);
  for(int i=0;i<4;i++){vec2 o=id+vec2(i%2,i/2)-step(fract(q),vec2(.5));float h=h2(o+f*9.),g=h2(o.yx+f*5.);vec2 d=q-o-.5-vec2(h-.5,g-.5)*.3;float b=band(.006+.20*h),R=.14+.15*g+.06*b;
   float e=mix(.03,.12,bl);float m=smoothstep(R+e,R-e,length(d));float rim=smoothstep(.06,.0,abs(length(d)-R+.03))*(1.-bl);vec3 k=hue(h*3.+tm*.03);k=mix(k,k*k,.5);c+=k*(m*.62+rim*.45)*(.42+1.6*b)*step(.30,g);}}
 return c;}
void drops(vec2 p,float sc,float sd,inout vec2 n,inout float m){ // runners sliding down with a tail
 vec2 q=p*sc;float cx=floor(q.x),h=h1(cx*1.3+sd);q.y+=tm*(.55+.5*h)*.9+h*17.;vec2 c=vec2(1.,3.2);float cy=floor(q.y/c.y);float g=h2(vec2(cx,cy)+sd),k=h2(vec2(cy,cx)+sd*2.);vec2 f=vec2(fract(q.x)-.5,q.y-(cy+.5)*c.y);
 float fall=sin(tm*(.6+g)+6.3*k);fall=(fall+.5*sin(2.*fall))*.8;vec2 o=vec2((g-.5)*.5+.05*sin(f.y*9.+k*20.),-fall);vec2 d=(f-o)*vec2(1.,.80);float R=.17+.13*k;float l=length(d);if(k>.25){float a=smoothstep(R,R*.80,l);n=mix(n,d/R,a);m=max(m,a);
  // beads left behind
  float ty=f.y-o.y;if(ty>0.&&ty<1.7){vec2 t=vec2(f.x-o.x,(fract(ty*4.)-.5)/4.);float r=.055*(1.-ty/1.7)*(.6+.6*h1(floor(ty*4.)+k*40.));float b=smoothstep(r,r*.7,length(t));n=mix(n,t/max(r,.004),b);m=max(m,b);}}}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;vec2 n=vec2(0.);float m=0.;vec2 p=rot(.04*sin(tm*.2))*uv;
 // still drops
 for(int k=0;k<2;k++){float f=float(k);vec2 q=p*(2.6+3.*f)+f*7.;vec2 id=floor(q);float h=h2(id+f*3.),g=h2(id.yx+f*8.);float life=fract(tm*(.05+.05*g)+h);vec2 d=fract(q)-.5-.5*vec2(h-.5,g-.5);float R=.30*g*smoothstep(0.,.1,life)*smoothstep(1.,.7,life)*(1.+.35*band(.01+.2*h));float a=smoothstep(R,R*.75,length(d))*step(.35,h);n=mix(n,d/max(R,.01),a);m=max(m,a);}
 drops(p+3.1,2.7,5.,n,m);drops(p,1.55,1.,n,m);
 vec3 bg=city(uv,1.)*(.95+.25*H_l);n/=max(length(n),1.);float r=length(n);vec3 in_=city(-n*.80*(1.+.35*r*r)+uv*.6,0.)*1.6;
 vec3 nn=vec3(n,sqrt(max(1.-min(r*r,1.),0.)));float sp=pow(max(dot(nn,normalize(vec3(-.4,.6,.65))),0.),40.);in_=in_*(1.-.55*pow(min(r,1.),5.))+vec3(1.)*sp*.9+hue(tm*.05)*.05;
 vec3 col=mix(bg,in_,m);col+=hue(tm*.03+.5)*.05*H_k;
 col=1.-exp(-col*1.8);H_out=vec4(clamp(col,0.,1.),1.);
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
