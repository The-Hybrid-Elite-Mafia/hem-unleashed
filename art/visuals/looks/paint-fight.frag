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
vec4 H_prev(vec2 s){vec2 p=(s-.5)*u_resolution*2./H_m2();p=H_vm(H_un(p));vec2 q=p*H_m2()*.5/u_resolution+.5;return vec4(H_hue(texture(u_previous,q).rgb,-H_turn(p)),1.);}

const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Paint Fight: buckets of wet paint thrown at the glass on every hit, then stirred until the colours run together.
vec3 pv(vec2 p){return H_prev(p*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,px=2./min(u_resolution.x,u_resolution.y);
 // the stir: slow whirlpools that wander
 vec2 q=uv;
 for(int i=0;i<4;i++){float f=float(i);vec2 o=vec2(.75*sin(tm*(.29+.05*f)+f*1.9),1.45*cos(tm*(.23+.04*f)+f*2.3));vec2 d=q-o;float l=dot(d,d);q=o+rot((mod(f,2.)*2.-1.)*(.040+.035*H_m)*exp(-l*1.9))*d;}
 q+=.0030*vec2(sin(uv.y*6.+tm*1.3)+sin(uv.y*13.-tm),cos(uv.x*7.-tm*1.1)+cos(uv.x*12.+tm*1.4));
 q*=.9975;
 vec3 c=pv(q);vec2 e=vec2(2.2*px,0.);vec3 bl=.25*(pv(q+e)+pv(q-e)+pv(q+e.yx)+pv(q-e.yx));
 c+=(c-bl)*.13;float l0=dot(c,vec3(.33));c=mix(vec3(l0),c,1.010);c=clamp(c,0.,1.);c=mix(c,c*c*(3.-2.*c),.012);
 // start with a full canvas, never black
 vec3 wash=hue(.35*n2(uv*1.3+tm*.05)+.35*n2(uv.yx*2.1-tm*.04)+tm*.02);c=mix(c,wash,.0045);
 if(dot(c,vec3(1.))<.12)c=mix(c,wash,.10);
 // splats: a new one every third of a second, bigger on hits
 for(int i=0;i<3;i++){float f=float(i),k=floor(tm*2.8+f*.333),ag=fract(tm*2.8+f*.333)/2.8;float h=h1(k*3.1+f*17.),g=h1(k*5.7+f*29.),m=h1(k*9.3+f*41.);
  vec2 o=vec2((h*2.-1.)*.9,(g*2.-1.)*1.9);vec2 d=uv-o;float a=atan(d.y,d.x+1e-5),r=length(d);
  float R=(.16+.22*m+.22*H_b)*(1.-exp(-ag*16.));
  float arm=n2(vec2(a*2.2+k*7.,k))*.55+pow(n2(vec2((a+3.2)*5.5,k*3.+f)),4.)*1.5;
  float edge=R*(.55+arm);
  float sp=smoothstep(edge+px*2.,edge-px*2.,r);
  // flung drops
  vec2 cell=vec2(floor((a+3.1416)*3.5),k);float dh=h2(cell+f*3.),da=(fract((a+3.1416)*3.5)-.5)/3.5*r;float dr=R*(1.1+1.2*dh)*(.5+4.*ag);float dp=smoothstep(.030+.02*dh,.018,length(vec2(da,(r-dr)*.6)))*step(.45,dh);
  sp=max(sp,dp)*smoothstep(.30,.16,ag);
  vec3 ink=hue(h*2.3+k*.381966);ink=mix(ink,ink*ink,.35);ink=mix(ink,vec3(1.),step(.93,m)*.9);
  float hl=pow(max(1.-length(d-R*vec2(-.22,.28))/(R*.35+.01),0.),2.);
  c=mix(c,ink*(.80+.25*arm)+hl*.35,sp);}
 H_out=vec4(clamp(c,0.,1.),1.);
}

void main(){
 H_t=u_time*K_SPEED;H_b=clamp(.5+(u_bass-.5)*K_PUNCH,0.,1.);H_groove();H_m=min(u_mid+.15*min(K_SHAKE,2.)*u_move.w,1.);H_h=u_treble;H_l=u_level;H_k=clamp(u_beat*K_PUNCH,0.,1.5);
 vec2 s=(gl_FragCoord.xy-.5*u_resolution)*2./H_m2();
 vec2 p=H_in(H_fold(H_mv(s)));
 H_at=vec4(p*H_m2()*.5+.5*u_resolution,0.,1.);
 H_look();
 vec3 c=H_hue(clamp(H_out.rgb,0.,1.),H_turn(s));
 fragColor=vec4(c,1.);
}
