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
// Disco Ball: a big mirror ball throwing coloured spots across the room and a floor that lights up under it.
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 float tm=H_t,asp=u_resolution.y/min(u_resolution.x,u_resolution.y),px=2./min(u_resolution.x,u_resolution.y);
 vec2 c=vec2(.10*sin(tm*.5),.42+.03*sin(tm*.8));float R=.58*(1.+.03*H_k);vec2 q=uv-c;float r=length(q);
 // room walls with sliding spots
 vec3 col=mix(hue(.70+tm*.02),hue(.92+tm*.02),.5+.5*sin(uv.x*1.4+tm*.3));col=col*col*(.10+.10*H_l);
 float fl=-.62;
 if(uv.y>fl){vec2 s=vec2(atan(q.x,1.1)*7.,q.y*4.4/sqrt(1.+q.x*q.x*.8));s.x+=tm*1.1;s.y+=.35*sin(tm*.3);vec2 id=floor(s);float h=h2(id);vec2 f=fract(s)-.5-.22*vec2(h-.5,h1(h*50.)-.5);float d=max(abs(f.x)*1.0,abs(f.y)*1.25);float lv=band(.006+.20*h);col+=hue(h*4.+tm*.03)*(smoothstep(.27,.14,d)*(.13+1.0*lv)+exp(-d*6.)*.06)*step(.22,h);
  // beams
  float a=atan(q.y,q.x);for(int i=0;i<2;i++){float k=float(i);float b=pow(.5+.5*sin(a*(9.+4.*k)+tm*(.6-1.1*k)),14.);col+=hue(a*.32+k*.4+tm*.06)*b*exp(-max(r-R,0.)*1.1)*(.16+.40*H_m);}
 }else{ // dance floor
  float y=fl-uv.y,z=.62/(y+.05);vec2 g=vec2(uv.x*z*1.55+.3*sin(tm*.3),z*2.2+tm*.5);vec2 id=floor(g),f=abs(fract(g)-.5);float w=px*z*1.6;float h=h2(id),h3=h2(id+floor(tm*1.05+h));float lv=band(.006+.20*h3);vec3 k=hue(h3*2.+.07*id.y+tm*.05);k=mix(k,k*k,.5);
  float ti=smoothstep(.46+w,.46-w*2.,max(f.x,f.y));col=vec3(.02)+k*ti*(.13+.95*lv+.10*(1.-2.*max(f.x,f.y)));float re=exp(-pow((uv.x-c.x)*1.8,2.))*exp(-y*2.4);col+=(vec3(.7)+k*.5)*re*.28*(.5+.5*sin(g.y*20.+sin(g.x*9.)*2.+tm*3.));col*=smoothstep(0.,.10,y)*.8+.2;}
 // string it hangs from
 col=mix(col,vec3(.45),smoothstep(.008,.004,abs(uv.x-c.x))*step(c.y+R*.98,uv.y));
 col+=hue(tm*.06)*exp(-max(r-R,0.)*4.5)*(.10+.30*H_b);
 if(r<R+px){vec3 n=vec3(q/R,sqrt(max(1.-r*r/(R*R),0.)));vec3 m=n;m.yz=rot(-.22)*m.yz;float la=asin(clamp(m.y,-1.,1.)),rows=22.,li=floor(la/3.14159*rows),lc=(li+.5)/rows*3.14159,nn=floor(max(cos(lc)*rows*2.,3.)),lo=(atan(m.x,m.z)+tm*.55)/TAU*nn,ci=floor(lo);
  float h=h2(vec2(mod(ci,nn),li)+3.);vec2 e=vec2(abs(fract(lo)-.5)*TAU*cos(lc)/nn,abs(la/3.14159*rows-li-.5)*3.14159/rows);float hw=.5*3.14159/rows;float gap=smoothstep(hw*.99,hw*.80,max(e.x*nn/(nn+.01),e.y));
  // each little mirror is flat, so it catches one patch of the room
  float A=(ci+.5)/nn*TAU-tm*.55;vec3 fn=vec3(cos(lc)*sin(A),sin(lc),cos(lc)*cos(A));fn=normalize(fn+.10*(vec3(h,h1(h*31.),h1(h*77.))-.5));fn.yz=rot(.22)*fn.yz;vec3 rf=reflect(vec3(0,0,-1),fn);
  float lv=band(.006+.20*h);vec3 env=mix(hue(rf.x*.45+rf.y*.35+tm*.05),vec3(1.),.12);env=env*(.16+.55*pow(.5+.5*sin(rf.x*7.+tm*1.2)*sin(rf.y*6.-tm*.9),2.))+hue(h*5.+tm*.04)*lv*.55;
  float sp=smoothstep(.93,.985,dot(rf,normalize(vec3(-.5,.65,.55))))+.7*smoothstep(.95,.99,dot(rf,normalize(vec3(.75,.15,.6))));env+=vec3(1.,.97,.92)*sp*1.3;
  vec3 b=mix(vec3(.02),env,gap)*(.35+.75*n.z);col=mix(col,b,smoothstep(R+px,R-px,r));
  }
 // star flares
 for(int i=0;i<6;i++){float f=float(i),k=floor(tm*1.3+f*.37),h=h1(k*3.+f*9.),g=h1(k*7.+f*5.),t=fract(tm*1.3+f*.37);vec2 o=c+R*.82*vec2(h*2.-1.,(g*2.-1.)*.8)*.9;vec2 d=uv-o;float s=sin(t*3.14);col+=(vec3(1.)+hue(h*3.))*.5*s*(.00028/(abs(d.x*d.y)+.0005))*exp(-length(d)*11.);}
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
