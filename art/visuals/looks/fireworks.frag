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


const float TAU=6.2831853;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,-s,s,c);}
float band(float x){float m=texture(u_audio,vec2(x,.25)).r;return m*m*m*2.;}
vec3 hue(float x){return .5+.5*cos(TAU*(x+vec3(.0,.33,.67)));}
float h1(float n){n=fract(n*.1031);n*=n+33.33;n*=n+n;return fract(n);}
float h2(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
// Fireworks: big coloured shells going off over dark water, and the water gives it all back.
float tm;
vec3 show_(vec2 p){vec3 c=vec3(0.);
 for(int i=0;i<9;i++){float f=float(i),rate=.33+.05*h1(f*3.),T=tm*rate+f*.37,k=floor(T),x=fract(T)/rate;float h=h1(k*3.1+f*17.),g=h1(k*5.3+f*31.),w=h1(k*7.7+f*11.);
  vec2 o=vec2((h*2.-1.)*.80,.35+1.15*g);float up=.75;
  if(x<up){float y=x/up;vec2 q=vec2(o.x+.03*sin(x*22.+f),mix(-.45,o.y,1.-pow(1.-y,2.)));vec2 d=p-q;d.y=d.y<0.?d.y*.16:d.y;c+=mix(vec3(1.,.8,.5),hue(w*3.),.4)*.0009/(dot(d,d)+.0005)*(1.-y*.4);continue;}
  x-=up;float a=1.-exp(-x*2.6),R=(.46+.42*w)*a;vec2 d=p-o+vec2(0.,.17*x*x);float l=length(d);if(l>1.15)continue;float an=atan(d.y,d.x+1e-5),fade=exp(-x*.95)*smoothstep(0.,.04,x);
  vec3 A=hue(w*4.+k*.38),B=hue(w*4.+k*.38+.3+.2*g);A=mix(A,A*A,.4);
  for(int j=0;j<3;j++){float jj=float(j),n=15.+7.*jj,rr=R*(1.-.27*jj),s=an/TAU*n+h*9.+jj*.5,id=floor(s),e=h1(mod(id,n)+k+jj*50.);float da=(fract(s)-.5-.35*(e-.5))/n*TAU*max(l,.04),dr=l-rr*(.82+.25*e);float tl=dr<0.?exp(dr*(6.+9.*x)):exp(-dr*70.);float tw=.55+.45*sin(tm*24.+e*90.)*smoothstep(.5,1.3,x);
   c+=mix(A,B,mod(jj+floor(g*2.),2.))*tl*(.00022/(da*da+.00006))*fade*tw*(.75+.6*H_h);}
  c+=A*exp(-l*7.)*exp(-x*7.)*1.1+A*exp(-l*3.)*fade*.24;}
 return c;}
// upright
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float wl=-.62+.03*sin(tm*.3);vec3 col;vec2 p=uv;
 vec3 sA=hue(.66+tm*.012),sB=hue(.88+tm*.012);
 bool wa=uv.y<wl;float dep=0.;if(wa){dep=wl-uv.y;float z=.16/(dep+.03);p.y=2.*wl-uv.y;p.x+=.045*sin(uv.y*70.*z+tm*2.2+3.*sin(uv.x*5.*z))*min(dep*5.,1.)+.03*(n2(vec2(uv.x*5.,uv.y*38.+tm*1.6))-.5);p.y+=.10*(n2(vec2(uv.x*7.*z,uv.y*46.-tm*1.8))-.5)*min(dep*7.,1.);}
 col=mix(sB*sB*.30,sA*sA*.12,smoothstep(wl,1.4,p.y));vec2 q=p*13.;vec2 id=floor(q);float h=h2(id);col+=step(.88,h)*smoothstep(.10,.0,length(fract(q)-.5))*.5*(.5+.5*sin(tm*2.+h*70.))*smoothstep(-.2,.5,p.y);
 vec3 F=show_(p);col+=F;
 // skyline with windows that dance
 float bx=p.x*9.+40.,bi=floor(bx),bh=wl+.05+.26*h1(bi*1.9)*(.45+.55*sin(bi*.7)*sin(bi*.7))+.06*band(.006+.2*h1(bi*4.));if(p.y<bh&&p.y>wl-.001){vec2 w=vec2(fract(bx)*4.,(p.y-wl)*46.);float on=step(.50,h2(floor(w)+bi*7.+floor(tm*.4)))*step(.22,fract(w.x))*step(.25,fract(w.y))*step(.08,fract(bx));col=vec3(.012,.012,.03)+F*.05+on*mix(vec3(1.,.75,.35),hue(h1(bi)*3.+tm*.05),.55)*(.22+.9*band(.006+.2*h1(bi*4.)));}
 if(wa)col=col*(.62-.20*min(dep,1.))+sA*.018;
 col=1.-exp(-col*1.8);H_out=vec4(clamp(col,0.,1.),1.);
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
