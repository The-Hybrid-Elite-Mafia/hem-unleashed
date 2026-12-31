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
// Hellmouth: rings of cracked, burning rock grinding against each other round a blue throat.
float tm;
float pn(float a,float y,float k){vec2 c=vec2(cos(a),sin(a))*k;return n2(c+vec2(y*1.7,y*2.3));}
float crust(vec2 p,out float heat,out float id){
 float r=length(p),a=atan(p.y,p.x+1e-5);
 float lr=log(r+.02)*1.55-tm*.62;
 float e=.30*(pn(a+tm*.3,lr*.7,1.7)-.5)+.12*sin(a*3.+tm*.8);
 float y=lr+e,k=floor(y),f=fract(y);id=k;
 float sp=(mod(k,2.)*2.-1.)*(.55+.5*h1(k+7.));
 float b=a+sp*tm+k*1.3+.35*sin(tm*.7+k);
 float n=pn(b,y*1.1,2.6),m=pn(b*1.+n*1.8,y*2.+n*2.,6.),q=pn(b-m,y*4.-m*1.5,13.);
 float rk=n*.55+m*.32+q*.17;
 float snd=band(.006+.05*mod(k,5.));
 float gap=smoothstep(.0,.16+.10*m,f)*smoothstep(1.,.86-.10*n,f);
 float crack=smoothstep(.035,.115,abs(m-.5-.12*(q-.5)));
 float h=gap*(.35+.65*rk)*mix(.55,1.,crack);
 heat=(1.-gap)*(1.-gap)*1.15+(1.-crack)*(1.-crack)*.85*(.25+1.6*snd);
 heat*=.55+.8*snd+.45*H_k;
 return h;
}
vec3 fire(float x){x=max(x,0.);return vec3(1.,.13,.01)*x+vec3(1.,.50,.04)*x*x*.75+vec3(.4,.6,.25)*x*x*x*.20;}
void H_look(){
 vec2 uv=(H_at.xy-.5*u_resolution)*2./min(u_resolution.x,u_resolution.y);
 tm=H_t;float px=2./min(u_resolution.x,u_resolution.y);
 vec2 c=.16*vec2(sin(tm*.7),cos(tm*.53));vec2 p=rot(.25*sin(tm*.37))*(uv-c);
 p*=1.-.05*H_k;p+=.05*vec2(sin(p.y*3.+tm*1.7),cos(p.x*3.-tm*1.4));
 float r=length(p),ht,id,h2_,i2;
 float h=crust(p,ht,id),e=max(.007*(.4+r),px*1.5);
 float hx=crust(p+vec2(e,0),h2_,i2),hy=crust(p+vec2(0,e),h2_,i2);
 vec3 n=normalize(vec3(-(hx-h),-(hy-h),e*1.7/(.5+r)));
 // the fire in the throat lights the rock from inside, the moon-blue rim from outside
 vec3 L=normalize(vec3(-p/(r+.05)*.85,.55)),L2=normalize(vec3(p.yx*vec2(-1.,1.)/(r+.05),.35));
 float df=max(dot(n,L),0.),sp=pow(max(dot(reflect(-L,n),vec3(0,0,1)),0.),14.),d2=max(dot(n,L2),0.);
 vec3 col=vec3(.09,.028,.025)*h*(.2+df)+vec3(1.,.22,.03)*df*df*h*.36/(.45+r*.7)+vec3(1.,.75,.4)*sp*.55*h+vec3(.35,.03,.25)*d2*d2*h*.45;
 col+=fire(ht*1.05);
 // blue throat
 float a=atan(p.y,p.x+1e-5),th=smoothstep(.52+.10*H_b+.05*sin(a*5.+tm*3.),.05,r);
 float sw=.5+.5*sin(a*3.+5./(r+.16)-tm*5.);
 col=mix(col,mix(vec3(.01,.01,.10),vec3(.05,.25,1.),sw*sw)*(.35+1.1*H_m+.6*H_k),th);
 // tongues of flame thrown outward and dragged round
 vec2 q=rot(.030+.02*sin(tm*.5))*uv*(.968-.012*H_b);q+=.006*vec2(sin(uv.y*7.+tm*3.),cos(uv.x*7.-tm*2.6));
 vec3 pv=H_prev(q*min(u_resolution.x,u_resolution.y)*.5/u_resolution+.5).rgb;
 col=1.-exp(-col*1.5);
 pv=pv*vec3(.80,.60,.50)-.03;
 col=max(col,pv*step(.25,pv.r-pv.b*.4));
 // embers
 vec2 s=vec2(a*6.366+sin(tm*.3)*2.,log(r+.05)*4.-tm*3.),ci=floor(s);s=fract(s)-.5;float hh=h2(ci+vec2(mod(ci.x,40.),0.));
 s-=.32*vec2(sin(hh*50.+tm*2.),cos(hh*31.));
 col+=step(.80,hh)*vec3(1.,.62,.2)*smoothstep(.10,.0,length(s*vec2(1.,.6)))*(.25+1.8*H_h)*smoothstep(.25,.6,r);
 H_out=vec4(clamp(col,0.,1.),1.);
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
