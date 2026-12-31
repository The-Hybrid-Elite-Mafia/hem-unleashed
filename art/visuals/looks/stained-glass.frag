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
// Stained Glass: a church window that will not hold still. Panes tilt, slide and light up with their own notes.
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,r=length(uv);
 vec2 p=rot(.9*sin(tm*.21)*exp(-r*.6)+.13*tm)*uv;
 vec3 col=vec3(0);
 p*=2.5+.35*sin(tm*.4)-.12*H_k;p+=vec2(.5*tm,.3*sin(tm*.5));
 vec2 g=floor(p),f=fract(p);float d1=9.,d2=9.;vec2 id=vec2(0),o1=vec2(0);
 for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){vec2 c=vec2(x,y),q=g+c;vec2 h=vec2(h2(q),h2(q.yx+17.3));vec2 o=c+.5+.42*sin(tm*(.6+.7*h)+TAU*h)-f;float d=dot(o,o);if(d<d1){d2=d1;d1=d;id=q;o1=o;}else if(d<d2)d2=d;}
 // true distance to the lead between the panes
 float e=9.;for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){vec2 c=vec2(x,y),q=g+c;vec2 h=vec2(h2(q),h2(q.yx+17.3));vec2 o=c+.5+.42*sin(tm*(.6+.7*h)+TAU*h)-f;vec2 k=o-o1;if(dot(k,k)>1e-4)e=min(e,dot(.5*(o+o1),normalize(k)));}
 float h=h2(id+3.),snd=band(.006+.22*h);
 vec3 c=hue(h*1.7+tm*.035+.06*id.x);c=mix(c,c*c,.65);
 vec2 tl=vec2(sin(tm*1.1+h*30.),cos(tm*.9+h*50.))*.55;
 // hammered glass
 vec2 rp=.16*vec2(sin(p.x*13.+4.*sin(p.y*5.)+h*9.),cos(p.y*12.+4.*sin(p.x*6.)-h*7.));
 vec3 n=normalize(vec3(tl+rp-normalize(o1+1e-4)*smoothstep(.16,.02,e)*1.2,1.));
 vec3 L=normalize(vec3(.9*sin(tm*.7),.9*cos(tm*.5),.8));
 float df=max(dot(n,L),0.),sp=pow(max(reflect(-L,n).z,0.),26.);
 // sun behind the window, moving
 vec2 s=uv-vec2(.7*sin(tm*.33),1.0*cos(tm*.27));float sun=1./(1.+1.6*dot(s,s));
 col=c*(.16+.65*sun+1.5*snd*snd+.35*df)+c*c*sun*.8+vec3(1.,.97,.9)*sp*.55+c*.5*H_k*step(.72,h);
 float in_=smoothstep(.0,.035,e-.035);
 float ld=smoothstep(.035,.0,abs(e-.012));
 vec3 lead=vec3(.03,.035,.045)+vec3(.55,.60,.68)*pow(max(dot(normalize(vec3(-normalize(o1+1e-4)*(1.-e/.04),.7)),L),0.),4.)*.8;
 col=mix(lead,col,in_);
 // coloured beams spilling out
 float a=atan(s.y,s.x);col+=hue(a*.5+tm*.05)*pow(.5+.5*sin(a*9.+tm*.8),6.)*sun*.22*(.4+H_l);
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
