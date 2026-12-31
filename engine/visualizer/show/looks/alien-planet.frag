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
// Alien Planet: skimming over glowing canyons on a world with ringed moons. The ground lifts with the bass.
float tm;
float hgt(vec2 p){float h=n2(p*.35)*1.9;vec2 q=rot(.7)*p*.8;h+=n2(q)*.75;q=rot(.9)*q*2.1;h+=n2(q)*.30;float v=p.x-1.4*sin(p.y*.22);h*=smoothstep(.2,3.6,abs(v))*.9+.12;return h;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float z=tm*2.6;
 vec3 ro=vec3(1.4*sin(z*.22)+.3*sin(tm*.5),1.15+.18*sin(tm*.7),z),ta=vec3(1.4*sin((z+3.5)*.22),.98+.2*sin(tm*.31),z+3.5);
 vec3 f=normalize(ta-ro),r=normalize(cross(vec3(.22*sin(tm*.4),1.,0.),f)),u=cross(f,r);vec3 rd=normalize(uv.x*r+uv.y*u+1.02*f);
 vec3 cA=hue(tm*.018+.80),cB=hue(tm*.018+.45),cC=hue(tm*.018+.05);
 // sky
 float up=max(rd.y,0.);vec3 sky=mix(cA*.85+cC*.25,vec3(.02,.02,.10)+cB*.10,smoothstep(0.,.55,up));
 vec2 sp=rd.xy/max(rd.z,.2);float neb=n2(sp*2.5+tm*.03)*n2(sp*5.-tm*.05);sky+=mix(cB,cA,n2(sp*1.5+4.))*neb*1.1*smoothstep(.02,.4,up);
 vec2 s=sp*26.;vec2 id=floor(s);float h=h2(id);sky+=step(.86,h)*smoothstep(.16,.0,length(fract(s)-.5))*(.5+.5*sin(tm*3.+h*60.))*smoothstep(.08,.4,up);
 // two moons, one with rings
 vec2 m=sp-vec2(-.36+.10*sin(tm*.07),1.02+.05*sin(tm*.2));float R=.36+.015*H_b,d=length(m);
 vec2 ring=rot(.45)*m;ring.y*=3.6;float rl=length(ring),rg=smoothstep(.50,.53,rl)*smoothstep(.80,.76,rl)*(.55+.45*sin(rl*70.+band(.02+.2*fract(rl*3.))*6.));bool fr=(rot(.45)*m).y<0.;
 if(!fr)sky=mix(sky,cC*1.3+.15,rg*.85);
 if(d<R){float nz=sqrt(R*R-d*d)/R;vec3 n=vec3(m/R,nz);float li=max(dot(n,normalize(vec3(.6,.5,.45))),0.);float bnd=.5+.5*sin(n.y*13.+2.*n2(n.xy*4.+tm*.1)+tm*.3);sky=mix(sky,mix(cB,cC,bnd)*(.10+1.15*li)+cA*pow(1.-nz,3.)*.8,smoothstep(R,R-.01,d));}
 if(fr)sky=mix(sky,cC*1.3+.15,rg*.85);
 sky+=cB*exp(-max(d-R,0.)*7.)*.20;
 vec2 m2=sp-vec2(.52,.62);d=length(m2);if(d<.11){float nz=sqrt(.0121-d*d)/.11;sky=mix(sky,cA*(.15+1.1*max(dot(vec3(m2/.11,nz),normalize(vec3(.6,.5,.4))),0.)),smoothstep(.11,.104,d));}
 // land
 float t=.25,d0=0.;bool hit=false;for(int i=0;i<66;i++){vec3 p=ro+rd*t;d0=p.y-hgt(p.xz)*(.85+.35*H_b);if(d0<.0035*t){hit=true;break;}if(p.y>3.2&&rd.y>0.)break;t+=max(d0*.52,.012*t);if(t>26.)break;}
 vec3 col=sky;
 if(hit){vec3 p=ro+rd*t;float e=.01+.006*t,k=.85+.35*H_b;float h0=hgt(p.xz);vec3 n=normalize(vec3((h0-hgt(p.xz+vec2(e,0)))*k,e,(h0-hgt(p.xz+vec2(0,e)))*k));
  float li=max(dot(n,normalize(vec3(.6,.55,.5))),0.),sl=1.-n.y;
  vec3 b=mix(cA*.55,cB*.6,smoothstep(.2,1.5,h0));b=mix(b,cC*.7,smoothstep(1.4,2.2,h0));
  // glowing map lines climb the hills
  float w=t*.010+.02;float ln=abs(fract(h0*5.-tm*.5)-.5);float line=smoothstep(.10+w*2.,.0,.5-ln)*exp(-t*.07);float lv=band(.006+.09*clamp(h0,0.,2.4));
  col=b*(.10+.95*li)+hue(h0*.32+tm*.05)*line*(.45+1.4*lv);
  // river of light down the middle
  float v=p.x-1.4*sin(p.z*.22);float rv=exp(-v*v*5.);col+=mix(cC,cB,.5+.5*sin(p.z*1.3-tm*5.))*rv*(.22+.25*sin(p.z*3.-tm*8.)*H_m+.28*H_b);
  // crystals of light on the slopes
  vec2 g=p.xz*3.;vec2 gi=floor(g);float gh=h2(gi);col+=hue(gh*4.)*step(.90,gh)*smoothstep(.22,.0,length(fract(g)-.5))*1.4*exp(-t*.1)*(.4+H_h*2.);
  col=mix(sky*.9+cA*.10,col,exp(-t*t*.0062));
 }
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
