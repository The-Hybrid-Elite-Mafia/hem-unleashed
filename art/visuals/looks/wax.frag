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
// Wax: a coloured record spinning on a chrome deck. The grooves swell with every part of the song.
float tm;
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float px=2./min(u_resolution.x,u_resolution.y);
 // camera leans over the deck and drifts round it
 vec2 q=rot(.35*sin(tm*.21))*uv;float per=1.+.30*q.y*sin(tm*.17+.8)+.16*q.x*cos(tm*.23);vec2 p=q*1.06/max(per,.35)+vec2(.06*sin(tm*.31),.08*cos(tm*.27));
 float r=length(p),a=atan(p.y,p.x+1e-5),sp=tm*3.49;   // 33 and a third
 vec3 cA=hue(tm*.02+.55),cB=hue(tm*.02+.90),cC=hue(tm*.02+.12);
 // deck: brushed metal with colour washing over it
 float br=h1(floor(p.y*260.))*.12;vec3 col=(vec3(.07,.075,.09)+br*.25)*(.7+.6*sin(a*2.+tm*.4)*sin(a*2.+tm*.4))+mix(cA,cB,.5+.5*sin(a+tm*.5+r*2.))*(.16+.30*H_l)*exp(-max(r-1.,0.)*1.4);
 // rings of light bars round the platter, one per slice of sound
 float N=72.,s=floor(a/TAU*N+.5),da=(a/TAU*N-s)/N*TAU*r,lv=band(.006+.20*abs(fract(s/N+.5)*2.-1.)),L=.05+.60*lv;
 float bar=smoothstep(.026,.018,abs(da))*smoothstep(px*2.,0.,abs(r-1.045-L*.5)-L*.5);vec3 bc=hue(s/N*1.+tm*.05);col=mix(col,mix(bc,bc*bc,.5)*(1.1+.8*(r-1.)),bar);col+=bc*exp(-abs(da)*22.)*exp(-max(r-1.05-L,0.)*9.)*step(1.02,r)*.22;
 // platter edge with strobe dots
 float ed=smoothstep(1.03,1.02,r);if(ed>0.){float dot_=smoothstep(.35,.22,length(vec2((fract(a/TAU*90.-tm*.5)-.5),(r-1.000)*36.)));vec3 pl=mix(vec3(.25,.27,.31)*(.55+.6*pow(.5+.5*cos(a*2.-.9),4.)),vec3(1.,.55,.2)*1.2,dot_);col=mix(col,pl,ed);}
 // record
 float R=.955;if(r<R+px){
  float g=r*1.;float w=band(.006+.24*clamp((g-.36)/.58,0.,1.));float gr=sin(r*430.+w*5.*sin(a*24.+sp*2.));float aa=smoothstep(.02,.006,px);
  // marbled wax turning with the record
  float t=a-sp;vec2 m=r*vec2(cos(t),sin(t));float mv=sin(m.x*5.+2.5*sin(m.y*4.+1.)+tm*.0)+sin(m.y*6.-2.*sin(m.x*5.));
  vec3 wx=mix(cA,cB,smoothstep(-.8,.9,mv));wx=mix(wx,cC,smoothstep(.9,1.7,mv));wx=mix(wx,wx*wx,.6);
  vec3 c=wx*(.16+.10*gr*aa)+wx*w*1.35*(.6+.4*gr*aa);
  // the bow tie shine every record has
  float sh=pow(abs(cos(a-.75-.25*sin(tm*.4))),26.)+.55*pow(abs(cos(a+.55+.2*sin(tm*.3))),40.);c+=(wx*.6+.45)*sh*(.55+.30*gr*aa)*.95;
  c*=1.-.45*smoothstep(.006,.0,abs(r-.58))-.45*smoothstep(.006,.0,abs(r-.76));
  // beat ring running outwards
  c+=wx*exp(-pow((r-.36-(1.-H_k)*.6)*16.,2.))*.7*H_k;
  // label
  if(r<.345){vec2 l=r*vec2(cos(t),sin(t));float seg=floor((t)/TAU*12.),ray=smoothstep(-.1,.1,sin(t*6.));vec3 lb=mix(cC*1.1,cB*.9,ray*smoothstep(.10,.12,r));lb=mix(lb,vec3(.03),smoothstep(.004,.0,abs(r-.30)-.004));
   // lightning bolt
   vec2 z=l*5.;z.x+=.35*z.y;float bolt=max(abs(z.x-.22*sign(z.y))-.24*(1.-abs(z.y)/1.15),abs(z.y)-1.1);lb=mix(lb,vec3(1.,.97,.85),smoothstep(.06,.0,bolt)*step(.035,r));
   lb*=.7+.5*pow(abs(cos(a-.75)),4.);c=mix(c,lb,smoothstep(.345,.340,r));c=mix(c,vec3(.75)*(.5+.6*cos(a-.8)),smoothstep(.026,.022,r));}
  col=mix(col,c,smoothstep(R+px,R-px,r));
 }
 // tone arm, riding the wax
 vec2 pv=vec2(.92,1.22),tip=vec2(.40,.36)+.012*vec2(sin(sp),cos(sp))-.05*vec2(1.,.3)*sin(tm*.1);vec2 el=mix(pv,tip,.80)+vec2(.10,.02);
 vec2 A=p-pv,B=el-pv;float h=clamp(dot(A,B)/dot(B,B),0.,1.),d=length(A-B*h);vec2 A2=p-el,B2=tip-el;float h_=clamp(dot(A2,B2)/dot(B2,B2),0.,1.),d2=length(A2-B2*h_);
 vec2 so=vec2(.05,-.07);vec2 S1=p-so-pv;float sd=length(S1-B*clamp(dot(S1,B)/dot(B,B),0.,1.));col*=1.-.5*smoothstep(.07,.01,sd);
 float u=d/.026;if(u<1.2){float nz=sqrt(max(1.-u*u,0.));col=mix(col,vec3(.35,.38,.43)*(.35+nz)+vec3(1.)*pow(nz,14.)*.8,smoothstep(1.+px/.026,1.-px/.026,u));}
 u=d2/.050;if(u<1.2)col=mix(col,mix(vec3(.05,.05,.06),cC,step(.55,h_))*(1.2-.6*u),smoothstep(1.+px/.05,1.-px/.05,u));
 float pr=length(p-pv);col=mix(col,vec3(.30,.32,.37)*(.45+.9*pow(.5+.5*cos(atan(p.y-pv.y,p.x-pv.x)*2.-1.),3.)),smoothstep(.17,.165,pr));col=mix(col,vec3(.05),smoothstep(.09,.085,pr));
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
