// x = log(r/rin), y = unwrapped azimuth. Curl of a travelling stream
// function in this chart, plus differential rotation and a weak inflow.
uniform float hybrid,flow,waves,heating,cooling,relief,mist,delay;
uniform sampler2D detailMap;
uniform int spectral;
vec2 velocity(vec2 x,float t){
 float a=6.*x.y-2.2*t+3.*x.x,b=14.*x.x+.65*t;
 float c=11.*x.y+8.*x.x-4.3*t;
 vec2 curl=.009*vec2(6.*cos(a)*sin(b),-3.*cos(a)*sin(b)-14.*sin(a)*cos(b))
          +.003*vec2(11.,-8.)*cos(c);
 return vec2(0.,exp(-1.5*x.x))+flow*(curl+vec2(-.017,0.));
}
vec2 parcel(vec2 x,float t,float age){
 if(flow==0.)return x-vec2(0.,age*exp(-1.5*x.x));
 float h=age/6.;
 for(int j=0;j<6;j++){
  vec2 mid=x-.5*h*velocity(x,t);
  x-=h*velocity(mid,t-.5*h);t-=h;
 }
 return x;
}
float band(vec2 p){return textureLod(detailMap,p/256.,0.).r;}
float layer(vec2 x,float t,float clock,float lane){
 float life=fract(clock)*2.6;
 vec2 q=parcel(x,t,life);
 float a=q.y+1.55*q.x;
 vec2 uv=vec2(cos(a),sin(a))*(6.+3.*q.x)+vec2(13.,31.)*(floor(clock)+lane);
 float warp=band(uv*.85);
 float broad=band(uv*1.35+warp*.52);
 vec2 z=uv*2.+vec2(.6*warp,.6*broad);
 float detail=band(z*2.3)+.63*band(z*5.1)+.35*band(z*11.);
 float structures=.95*broad+.47*warp;
 float pulse=0.;
 if(heating>0.){
  // Follow a parcel through a short heat history, with exponential decay.
  for(int j=0;j<5;j++){
   float past=float(j)*.22;
   float shock=smoothstep(.43,.93,band(uv+vec2(t-past,.2*(t-past))*.83));
   pulse+=shock*exp(-past/cooling);
  }
 }
 return flow*structures+waves*detail*(.48+.32*abs(broad))+heating*pulse*.54;
}
float plasma(vec2 x,float t){
 if(flow+waves+heating<=0.)return 1.;
 float clock=t/2.6,b=.5-.5*cos(2.*PI*fract(clock));
 float v=mix(layer(x,t,clock+.5,.37),layer(x,t,clock,0.),b);
 v*=inversesqrt(b*b+(1.-b)*(1.-b));
 return .16+.84*exp(clamp(v-.25*flow-.12*waves,-1.8,2.1));
}
vec3 spectrumBlend(vec3 art,vec3 bb){
 if(hybrid<=0.)return spectral!=0?bb:art;
 const vec3 Y=vec3(.2126,.7152,.0722);
 float l=dot(bb,Y);
 float base=dot(art,Y);
 // Retain some of the artistic exposure to avoid a washed-out hot side.
 float intensity=mix(l,base,hybrid*.94);
 return mix(bb/max(l,1.e-7),art/max(base,1.e-7),hybrid)*intensity;
}
// Gaussian atmosphere with exponentially declining vertical column.
// The nominal photosphere is the height where vertical tau reaches one.
float surface(vec3 p,float t){
 float r=max(.01,length(p.xz));
 if(relief==0.||r<=diskInner||r>=diskOuter)return 0.;
 float x=log(r/diskInner);
 float a=atan(p.z,p.x)-.32*t+1.6*x;
 float column=2.6*exp(.75*band(vec2(cos(a),sin(a))*(6.+5.*x)+t*.17)-.45*x);
 return relief*min(r,8.)*max(0.,log(column))*smoothstep(diskInner,diskInner+.45,r)*(1.-smoothstep(.65*diskOuter,diskOuter,r));
}
void atmosphere(vec3 p,vec3 v,float ds,float t,float height,inout vec3 color,inout float tr){
 float r=length(p.xz);
 if(r<=diskInner||r>=diskOuter||abs(p.y)>.24*r)return;
 float x=log(r/diskInner),a=atan(p.z,p.x)-.35*t+x;
 float z=(p.y-height)/(.052*r);
 float rho=exp(-.5*z*z+band(vec2(cos(a),sin(a))*(8.+x*5.))-1.6*x)*smoothstep(diskInner,diskInner+.7,r);
 float absorb=1.-exp(-mist*rho*ds/r);
 // Single scattering from a radially diluted inner disk, Thomson angular weight.
 float mu=dot(normalize(p),normalize(v));
 vec3 source=vec3(1.,.52,.21)*diskGain*exp(-2.*x)*.75*(1.+mu*mu);
 color+=tr*absorb*source;tr*=1.-absorb;
}
