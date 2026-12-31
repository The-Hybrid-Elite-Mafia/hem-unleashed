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
uniform float u_hit;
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
float H_t,H_b,H_m,H_h,H_l,H_k,H_v;vec4 H_at,H_out;
vec2 H_rot(vec2 p,float a){float c=cos(a),s=sin(a);return vec2(c*p.x-s*p.y,s*p.x+c*p.y);}
float H_m2(){return min(u_resolution.x,u_resolution.y);}
vec2 H_fold(vec2 p){if(K_MIRROR<.5)return p;float g=6.2831853/floor(K_MIRROR+.5),r=length(p),a=atan(p.y,p.x+1e-6)+1.5707963;a=abs(mod(a,g)-.5*g)-1.5707963+.5*g;return r*vec2(cos(a),sin(a));}
// a snare, a guitar or a voice coming in makes the whole picture ring like a struck string, then settle
vec2 H_ring(vec2 p){float r=length(p);return H_v*(.055*vec2(sin(H_t*57.),cos(H_t*69.))+p*(-.080+.050*sin(r*11.-H_t*50.))+.065*sin(H_t*41.)*vec2(-p.y,p.x));}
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
// Lava Lamp: big glossy blobs of melted candy that split, merge and bounce off the bass.
float tm;vec3 kc;
float field(vec2 p){float s=0.;kc=vec3(0);float w=0.;
 for(int i=0;i<13;i++){float f=float(i),h=h1(f*3.7+1.),g=h1(f*7.1+2.);
  float b=band(.006+.017*f);
  vec2 o=vec2(.95*sin(tm*(.33+.30*h)+f*2.4)+.18*sin(tm*1.7+f),1.95*sin(tm*(.27+.28*g)*(h>.5?1.:-1.)+f*1.7));
  float R=.20+.20*g+.20*b+.05*H_k;
  vec2 d=p-o;d.y*=1.-.22*sin(tm*1.3+f);float k=R*R/(dot(d,d)+.05);k*=k*.35+.65;s+=k;
  vec3 c=hue(f*.137+tm*.025);c=mix(c,c*c,.55);float q=pow(k,1.25);kc+=c*q;w+=q;}
 kc/=max(w,1e-4);return s;}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;vec2 p=rot(.35*sin(tm*.23))*uv;p+=.06*vec2(sin(p.y*4.+tm*1.4),sin(p.x*4.-tm*1.1));
 float e=.012,s=field(p);vec3 c=kc;float sx=field(p+vec2(e,0)),sy=field(p+vec2(0,e));
 float H=log(max(s,1.)+.0),Hx=log(max(sx,1.)),Hy=log(max(sy,1.));H=sqrt(H+.0004)*1.1;Hx=sqrt(Hx+.0004)*1.1;Hy=sqrt(Hy+.0004)*1.1;
 vec3 n=normalize(vec3(-(Hx-H)/e*.42,-(Hy-H)/e*.42,1.));
 vec3 L=normalize(vec3(-.5,.7,.6)),R=reflect(vec3(0,0,-1),n);
 float df=max(dot(n,L),0.),sp=pow(max(dot(R,L),0.),40.),fr=pow(1.-n.z,1.6);
 float win=smoothstep(.10,.0,abs(R.x+.35)-.10)*smoothstep(.10,.0,abs(R.y-.42)-.16);
 vec3 blob=c*(.22+.75*df)+c*c*.35+vec3(1.)*(sp*.6+win*.55)+c.zxy*fr*.75+c*H_l*.25;
 // backlight turning slowly through the colours
 float a=atan(uv.y,uv.x+1e-5),r=length(uv);
 vec3 bg=mix(hue(.02*tm+.55+.12*uv.y),hue(.02*tm+.88),.5+.5*sin(a*2.+r*3.-tm*.9));bg=bg*bg*(.16+.22*H_b);bg+=c*c*smoothstep(.35,1.,s)*.55;
 // little bubbles rising
 vec2 q=vec2(uv.x*5.,uv.y*5.-tm*1.6);vec2 id=floor(q);float h=h2(id);q=fract(q)-.5-.3*vec2(sin(tm*2.+h*20.),h-.5);float br=.05+.10*h*H_h*2.;float bd=length(q);
 bg+=hue(h*3.)*step(.70,h)*(smoothstep(br,br-.03,bd)*.18+smoothstep(.02,.0,abs(bd-br))*.5);
 vec3 col=mix(bg,blob,smoothstep(1.,1.10,s));
 col=1.-exp(-col*1.7);H_out=vec4(clamp(col,0.,1.),1.);
}

void main(){
 H_t=u_time*K_SPEED;H_b=clamp(.5+(u_bass-.5)*K_PUNCH,0.,1.);H_v=min(u_hit*K_SHAKE,3.);H_m=min(u_mid+.25*H_v,1.);H_h=u_treble;H_l=u_level;H_k=clamp(u_beat*K_PUNCH,0.,1.5);
 vec2 s=(gl_FragCoord.xy-.5*u_resolution)*2./H_m2();
 vec2 p=H_in(H_fold(s+H_ring(s)));
 H_at=vec4(p*H_m2()*.5+.5*u_resolution,0.,1.);
 H_look();
 fragColor=vec4(H_hue(clamp(H_out.rgb,0.,1.),H_turn(s)),1.);
}
