// Pass 0 stores a center ray's sky endpoint and disk radiance.
// Pass 1 uses coherent neighboring endpoints to estimate the lensed footprint.
layout(std430,binding=1) buffer Endpoints { vec4 ends[]; };
layout(std430,binding=2) buffer Radiance { vec4 disks[]; };
uniform int passIndex,iteration,background,stars,bundle,ewa,boost,debugView;
uniform int doppler,gravity,original,baseSpp;
uniform float longitude,starPower;
uniform float beamStrength,beamTint;
float shiftAt(vec3 p,vec3 v){
 float g=sqrt((1.-1./length(p))/(1.-1./observerRadius()));
 return (gravity!=0?g:1.)*(doppler!=0?frequencyShift(p,v).y:1.);
}
vec3 diskAt(vec3 p,vec3 v,out float alpha){
 float r=length(p.xz),lr=log(r/diskInner),a=atan(p.z,p.x);
 float edge=smoothstep(diskInner,diskInner+.22,r)*(1.-smoothstep(.77*diskOuter,diskOuter,r));
 float g=shiftAt(p,v), t=(diskTime+diskTimeOffset)*animationSpeed;
 float modulate=plasma(vec2(lr,a),diskTexture==9?t:t*.11);
 float age=t/6.,b=.5-.5*cos(2.*PI*fract(age));
 float energy;
 vec3 tint;
 if(diskTexture==9){
  float field=exp(mix(umbraPatch(lr,a,age+.5,.37),umbraPatch(lr,a,age,0.),b)*inversesqrt(b*b+(1.-b)*(1.-b)));
  float beam=dot(normalize(v),vec3(-p.z,0,p.x)/r)*(original!=0?1.:-1.);
  if(doppler==0)beam=0.;
  energy=exp(-3.35*lr)*(.14+mix(field,.8,.65*min(flow,1.)))*diskGain*modulate;
  alpha=edge*(.48+.5*smoothstep(0.,1.5,field))*(1.-smoothstep(.5,2.3,lr));
  float heat=smoothstep(-.25,1.,beam)*exp(-lr*.7);
  tint=mix(vec3(1.,.105,.032),vec3(1.,.49,.15),smoothstep(-.75,.75,beam));
  tint=mix(tint,vec3(.42,.76,1.29),smoothstep(.49,.94,heat));
  // Preserve the neutral palette's luminance when adjusting chromatic contrast.
  const vec3 neutral=vec3(1.,.2975,.091),Y=vec3(.2126,.7152,.0722);
  float strength=doppler!=0?beamStrength:0.;
  float targetY=mix(dot(neutral,Y),dot(tint,Y),strength);
  tint=mix(neutral,tint,beamTint);
  tint*=targetY/dot(tint,Y);
  float grav=gravity!=0?sqrt((1.-1./length(p))/(1.-1./observerRadius())):1.;
  float lit=energy*(original!=0?exp(1.95*strength*beam*sqrt(diskInner/r)):pow(grav*pow(g/grav,strength),3.));
  tint=tint*lit/(1.+.09*lit);
 }else{
  float angle=a-sqrt(.5/(r*r*r))*t;
  float field=diskTexture==7?referenceFilaments(p):diskFilament(vec3(r*cos(angle),0.,r*sin(angle)));
  if(diskTexture==5)field=cinematicStreams(vec3(r*cos(a-sqrt(.5/(r*r*r))*diskTimeOffset*animationSpeed),0.,r*sin(a-sqrt(.5/(r*r*r))*diskTimeOffset*animationSpeed)));
  field*=modulate;
  if(diskTexture==1){
   float cosine=doppler!=0?frequencyShift(p,v).z:abs(normalize(v).y);
   float tau=densityColumn(r,diskInner,diskOuter,field)/max(.00001,cosine);
   alpha=1.-exp(-tau);
   float T=radialTemperature(r,diskInner)*pow(clamp(field/.35,.15,3.),.25)*g;
   vec3 art=vec3(pow(T/6500.,4.));
   if(hybrid>0.)art*=mix(vec3(1.,.22,.035),vec3(1.,.72,.35),smoothstep(2300.,8000.,T));
   return spectrumBlend(art,blackbody(T))*2.5*diskGain;
  }
  float inner=exp(-1.8*lr)*(1.-exp(-7.*(r-diskInner)));
  alpha=.99*edge;
  if(diskTexture==7){
   field=mix(.8,field,smoothstep(2.8,9.,r));
   energy=(.4+40.*inner)*field*diskGain;
   tint=mix(vec3(1.,.30,.055),vec3(1.,.91,.72),exp(-.75*lr));
  }else{
   tint=mix(vec3(.62,.25,.09),vec3(1.,.86,.65),pow(clamp((diskOuter-r)/(diskOuter-diskInner),0.,1.),.7));
   energy=(1.5+16.*inner)*field*diskGain;
  }
  tint*=energy*(.2+.8*g*g*g);
 }
 return spectrumBlend(tint,blackbody(diskTemperature*pow(max(energy*.5,.00001),.25)*g));
}
vec4 trace(vec3 d,out vec4 rad){
 vec3 er=orbitRotation(vec3(0,sin(inclination),cos(inclination)));
 vec3 p=er*observerRadius(),v=d+er*((sqrt(1.-1./observerRadius())-1.)*dot(d,er));
 // Offline comparison 4 keeps the opaque sphere and disk but removes ray bending.
 if(debugView==4)v=d;
 float h2=dot(cross(p,v),cross(p,v)),trans=1.;
 rad=vec4(0);
 float travel=0.,E=sqrt(1.-1./observerRadius()),shutter=diskTimeOffset;
 float height=surface(p,(diskTime+shutter+delay*observerRadius())*animationSpeed*(diskTexture==9?1.:.11));
 for(int i=0;i<4096;i++){
  float r=length(p);
  if(r<=1.002||trans<1.e-5)break;
  if(r>120.&&dot(p,v)>0.)return vec4(normalize(v),trans);
  vec3 old=p,vel=v;
  float stepLen=min(1.8,.035*r)*stepScale;
  if(relief>0.&&abs(p.y-height)<.045*r&&r<diskOuter&&r>diskInner)stepLen*=.5;
  if(debugView==4)p+=stepLen*v;
  else rk4(p,v,stepLen,h2);
  float dt=stepLen*E/max(.001,1.-1./length(.5*(old+p)));
  float offset=shutter-delay*(travel+.5*dt-observerRadius());
  travel+=dt;
  float tm=(diskTime+offset)*animationSpeed*(diskTexture==9?1.:.11);
  float previous=height;
  height=relief>0.&&abs(p.y)<.3*r?surface(p,tm-.5*dt*delay*animationSpeed*(diskTexture==9?1.:.11)):0.;
  float h0=old.y-previous,h1=p.y-height;
  bool hit=h0*h1<=0.&&abs(h0-h1)>1.e-9;
  float s=hit?clamp(h0/(h0-h1),0.,1.):1.;
  if(hit&&relief>0.&&previous+height>0.){
   float lo=0.,hi=1.;
   for(int j=0;j<5;j++){
    vec3 m=mix(old,p,s);
    float sampleTime=tm+(.5-s)*dt*delay*animationSpeed*(diskTexture==9?1.:.11);
    if((m.y-surface(m,sampleTime))*h0>0.)lo=s;else hi=s;
    s=.5*(lo+hi);
   }
  }
  if(mist>0.)atmosphere(mix(old,p,.5*s),vel,s*stepLen,tm,mix(previous,height,.5*s),rad.rgb,trans);
  if(hit){
   vec3 q=mix(old,p,s);float R=length(q.xz);
   if(R>diskInner&&R<diskOuter&&diskGain>0.){
    float opacity;
    vec3 tangent=normalize(mix(vel,v,s));
    diskTimeOffset=offset+delay*(.5-s)*dt;
    vec3 e=diskAt(q,tangent,opacity);
    diskTimeOffset=shutter;
    rad.rgb+=trans*opacity*e;
    rad.a+=trans*opacity*shiftAt(q,tangent);
    trans*=1.-opacity;
   }
   if(mist>0.)atmosphere(mix(old,p,.5+.5*s),v,(1.-s)*stepLen,tm,mix(previous,height,.5+.5*s),rad.rgb,trans);
  }
 }
 return vec4(0);
}
vec2 differential(ivec2 px,ivec2 offset,vec3 d,inout bool split){
 ivec2 q=px+offset;float signum=1.;
 if(q.x>=width||q.y>=height){q=px-offset;signum=-1.;}
 vec4 v=ends[q.y*width+q.x];
 if(v.w<=0.||dot(d,v.xyz)<.97){split=true;return vec2(0);}
 return signum*uvDelta(v.xyz,d);
}
// Gaussian quadrature on an ellipse. Clamp anisotropy with a mip floor.
vec3 skyColor(vec3 d,mat2 J){
 if(background==3)return vec3(0);
 vec2 uv=skyUV(d)+vec2(longitude,0);
 if(background==4){
  vec2 grid=abs(fract(uv*vec2(72,36))-.5);
  return vec3(.12,.5,.8)*(1.-smoothstep(.01,.04,min(grid.x,grid.y)));
 }
 vec2 size=vec2(textureSize(skyMap,0));
 float lod=max(0.,log2(max(1.,max(length(J[0]*size),length(J[1]*size)))));
  if(debugView==5)lod=0.; // Reference with the sky locked at its finest level.
 vec3 c=vec3(0);
 if(background!=0){
  if(ewa!=0&&bundle!=0&&lod>.0){
   // Bound the support to roughly four texels on the chosen mip.
   // Evaluate an elliptical Gaussian in texel space, including reconstruction.
   mat2 D=mat2(J[0]*size,J[1]*size);
   float m=max(0.,floor(lod)-1.);
   D*=exp2(-m);
   mat2 C=D*transpose(D)/12.+mat2(.16);
   mat2 Q=inverse(C);
   vec2 grid=vec2(textureSize(skyMap,int(m)));
   vec2 pos=uv*grid-.5;
   ivec2 lo=ivec2(ceil(pos-2.5*sqrt(vec2(C[0][0],C[1][1]))));
   ivec2 hi=ivec2(floor(pos+2.5*sqrt(vec2(C[0][0],C[1][1]))));
   float total=0.;
   for(int y=lo.y;y<=hi.y;y++)for(int x=lo.x;x<=hi.x;x++){
    vec2 delta=vec2(x,y)-pos;
    float q=dot(delta,Q*delta);
    if(q>6.25)continue;
    float weight=exp(-.5*q);
    c+=textureLod(skyMap,(vec2(x,y)+.5)/grid,m).rgb*weight;
    total+=weight;
   }
   c=mix(textureLod(skyMap,uv,0.).rgb,c/max(total,1.e-6),smoothstep(0.,.7,lod));
  }else c=textureLod(skyMap,uv,lod).rgb;
  float l=dot(c,vec3(.25,.65,.1));
  if(background==2)c=l*vec3(.22,.59,1.)+6.*c*l;
  if(background==5){
   float f=.6*noise3(d*5.)+.25*noise3(d*17.)+.15*noise3(d*51.);
   c=.1*c+mix(vec3(.005,.028,.08),vec3(.12,.009,.012),noise3(d*3.))*smoothstep(.31,.82,f);
  }
  c*=starGain;
 }
 if(stars!=0){
  // Independent point-source layer with a Gaussian footprint in angular cells.
  vec2 cells=vec2(3600,1800),pos=uv*cells;
  ivec2 base=ivec2(floor(pos));
  mat2 D=mat2(J[0]*cells,J[1]*cells);
  mat2 cov=D*transpose(D)/12.+mat2(.0144);
  float normFactor=.0144/sqrt(determinant(cov));
  mat2 inv=inverse(cov);
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   ivec2 k=base+ivec2(i,j),key=ivec2((k.x%3600+3600)%3600,k.y);
   float h=hash3(ivec3(key,seed));if(h<.984)continue;
   vec2 delta=vec2(k)+vec2(hash3(ivec3(key,7)),hash3(ivec3(key,11)))-pos;
   c+=mix(vec3(.5,.74,1),vec3(1,.8,.52),hash3(ivec3(key,5)))*starPower*normFactor*
      (.22+6.*pow(hash3(ivec3(key,43)),9.))*exp(-.5*dot(delta,inv*delta));
  }
 }
 return c;
}
float motionSample(uint s,int id){return float(hashU(s+uint(id)*7717u)>>8u)/16777216.;}
void main(){
 ivec2 px=ivec2(gl_GlobalInvocationID.xy)+ivec2(0,rowOffset);
 if(px.x>=width||px.y>=height)return;
 int id=px.y*width+px.x;
 vec2 center=vec2(px)+.5;
 vec3 d=cameraDirection(center);
 if(passIndex==0){
  vec4 rad;ends[id]=trace(d,rad);disks[id]=rad;return;
 }
 vec4 end=ends[id];
 bool split=false;
 mat2 J=mat2(pixelAngle()/(2.*PI),0.,0.,pixelAngle()/PI);
 if(bundle!=0&&end.w>0.){
  vec2 dx=differential(px,ivec2(1,0),end.xyz,split);
  vec2 dy=differential(px,ivec2(0,1),end.xyz,split);
  if(!split)J=mat2(dx,dy);
 }
 vec3 er=orbitRotation(vec3(0,sin(inclination),cos(inclination)));
 float radius=observerRadius(),impact=length(cross(er,d))*radius/sqrt(1.-1./radius);
 float dist=abs(impact-2.598076)/max(.00001,radius*pixelAngle());
 // Detect projected disk detail even away from the analytic critical curve.
 vec3 base=disks[id].rgb;
 vec3 diff=max(abs(base-disks[id+(px.x==width-1?-1:1)].rgb),
               abs(base-disks[id+(px.y==height-1?-width:width)].rgb));
 bool edge=length(diff)>.32*(.15+length(base));
 int n=baseSpp+((dist<2.||split)?boost:(dist<5.||edge)?boost/3:0);
 vec3 color=vec3(0);
 for(int i=0;i<n;i++){
  vec4 rad=disks[id],e=end;
  if(i!=0||iteration>0){
   uint seq=uint(iteration*n+i);
   vec2 offset=pixelSample(uint(id),seq);
   diskTimeOffset=(motionSample(seq,id)-.5)*diskShutter;
   e=trace(cameraDirection(vec2(px)+offset),rad);
  }
  color+=rad.rgb;
  if(e.w>0.)color+=e.w*skyColor(e.xyz,J);
 }
 color/=float(n);
 if(debugView==1)color=vec3(float(n)/float(boost+baseSpp),.05,.1);
 if(debugView==2)color=vec3(.1,.65,1.)*log2(1.+abs(determinant(J))*float(width*height));
 if(debugView==3)color=vec3(disks[id].a*.45,0.,.2);
 outputPixels[id]=vec4(iteration==0?color:mix(outputPixels[id].rgb,color,1./float(iteration+1)),1);
}
