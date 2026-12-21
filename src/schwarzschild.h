#pragma once
#include "core.h"
#include "sky.h"
#include "disk.h"
#include "sampling.h"
#include "motion.h"

namespace bh {
// Geometrical units: G=c=1, rs=2M=1. Cartesian embedding of Schwarzschild
// spatial coordinates. Parameter is affine; this is NOT Newtonian gravity.
struct State {V p,v;};
inline V acceleration(V p,double h2){double r2=dot(p,p);return p*(-1.5*h2/(r2*r2*std::sqrt(r2)));}
inline State rk4(State s,double dt,double h2){
    V a1=acceleration(s.p,h2),v2=s.v+a1*(dt*.5),p2=s.p+s.v*(dt*.5);
    V a2=acceleration(p2,h2),v3=s.v+a2*(dt*.5),p3=s.p+v2*(dt*.5);
    V a3=acceleration(p3,h2),v4=s.v+a3*dt,p4=s.p+v3*dt;
    V a4=acceleration(p4,h2);
    return {s.p+(s.v+2*v2+2*v3+v4)*(dt/6),s.v+(a1+2*a2+2*a3+a4)*(dt/6)};
}
inline State initial(V observer,V local_direction){
    V radial=norm(observer);double dr=dot(local_direction,radial);
    // A static observer's orthonormal tetrad: p^r=sqrt(A)*d_r, p_transverse=d_t.
    return {observer,local_direction+radial*((std::sqrt(1-1/length(observer))-1)*dr)};
}
inline double hash(int x,int y,int z){uint32_t h=uint32_t(x)*374761393u+uint32_t(y)*668265263u+uint32_t(z)*2246822519u;h=(h^(h>>13))*1274126177u;return double(h^(h>>16))/4294967295.;}
inline double noise(V p){
    int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z));V f=p-V(x,y,z);
    for(int k=0;k<3;++k)f[k]=f[k]*f[k]*(3-2*f[k]);
    double v=0;
    for(int i=0;i<2;++i)for(int j=0;j<2;++j)for(int k=0;k<2;++k)v+=hash(x+i,y+j,z+k)*(i?f.x:1-f.x)*(j?f.y:1-f.y)*(k?f.z:1-f.z);
    return v;
}
inline V thermal(double t){
    // Deliberately controllable cinematic RGB approximation, not spectral GRRT.
    return mix(V(1.0,.24,.035),V(1.0,.86,.58),clamp(t));
}
inline Image make_sky(int width,uint64_t seed){
    Image sky(width,width/2);V axis=norm(V(.15,.9,.4));
    #pragma omp parallel for
    for(int y=0;y<sky.h;++y)for(int x=0;x<sky.w;++x){
        V d=sphere_direction((x+.5)/sky.w,(y+.5)/sky.h);double band=std::exp(-std::pow(dot(d,axis)/.14,2));
        double n=noise(d*12)*.65+noise(d*30)*.35;
        sky.at(x,y)=V(.0015,.002,.004)+V(.018,.022,.032)*(band*(.25+1.5*n));
    }
    RNG rng(seed);
    for(int i=0;i<10000;++i){double u=rng.get(),v=std::acos(1-2*rng.get())/PI;
        double power=.25+std::pow(rng.get(),12)*24;double radius=.28+rng.get()*.32;
        V color=mix(V(.55,.7,1),V(1,.78,.48),rng.get())*power;
        int cx=int(u*sky.w),cy=int(v*sky.h);
        for(int dy=-3;dy<=3;++dy)for(int dx=-3;dx<=3;++dx){int Y=cy+dy;if(Y<0||Y>=sky.h)continue;
            double xx=cx+dx+.5-u*sky.w,yy=cy+dy+.5-v*sky.h;
            sky.at((cx+dx+sky.w)%sky.w,Y)+=color*std::exp(-(xx*xx+yy*yy)/(2*radius*radius));}
    }
    return sky;
}
struct Result {V radiance;bool captured=false,escaped=false;int steps=0;double max_error=0;V direction;};
struct Settings {double step_scale=1,disk_gain=1,star_gain=1;bool disk=true,cinematic=false,procedural_stars=false;int filtering=1,sampler=1;double angle=0;std::string sky_path="assets/sky/milky_way.ppm";const background::Sky* background=nullptr;disk::Parameters material;};
inline double disk_filament(V p){double r=std::hypot(p.x,p.z),flow=std::atan2(p.z,p.x)+1.8*std::log(r);
    double warp=noise(V(r*3,std::cos(flow)*7,std::sin(flow)*7));
    double f1=.5+.5*std::sin(r*45+2*std::sin(flow*13)+warp*12);
    double f2=.5+.5*std::sin(r*105+flow*8+warp*5);
    double f3=noise(V(r*19,std::cos(flow)*30,std::sin(flow)*30));
    V turbulence(r*3.5,std::cos(flow)*19,std::sin(flow)*19);
    double cloud=.55*noise(turbulence)+.30*noise(turbulence*2.1)+.15*noise(turbulence*4.3);
    return (.10+1.2*std::pow(cloud,1.4))*(.45+.55*f1*f1)+.06*f2+.05*f3;
}
inline double material_density(V p,int texture){if(texture==0)return .35;if(texture==1)return disk_filament(p);
    double r=std::hypot(p.x,p.z),phase=std::atan2(p.z,p.x)-80*std::sqrt(.5/(r*r*r));V q(r*4,std::cos(phase)*12,std::sin(phase)*12);
    return .35*(.15+1.7*(.5*noise(q)+.25*noise(q*2.03)+.15*noise(q*4.11)+.1*noise(q*8.17)));}
inline V material_fields(V p,const disk::Parameters& material){if(material.animate&&material.activity>0)return motion::fields(std::hypot(p.x,p.z),std::atan2(p.z,p.x),material.inner,material.outer,material.time,material.speed,material.activity,[](V q){return noise(q);});return V(material_density(p,material.texture),1,0);}
inline double cinematic_streams(V p,const disk::Parameters& m){double r=std::hypot(p.x,p.z),t=m.time*m.speed,a=std::atan2(p.z,p.x)-std::sqrt(.5/(r*r*r))*t+1.3*std::log(r);
    V coarse(r*.9,std::cos(a)*3,std::sin(a)*3);double warp=noise(coarse),rr=r+.16*(2*warp-1)+.045*std::sin(.18*t+r-3*a);
    V q(rr*7,std::cos(a+.12*(warp-.5))*4,std::sin(a+.12*(warp-.5))*4);
    double n=.55*noise(q)+.3*noise(q*2.03)+.15*noise(q*4.11),fine=noise(q*2.4),x=clamp((noise(coarse+V(0,0,t*.055))-.5)/.32),burst=std::pow(x*x*(3-2*x),3);
    return (.16+1.15*n*n+.55*std::pow(fine,8))*(.8+1.7*burst);}
inline double reference_layer(double r,double phi,double phase,double lane,int texture){
    double age=(phase-std::floor(phase))*24,epoch=std::floor(phase),a=phi-std::sqrt(.5/(r*r*r))*age;
    V q(r*std::cos(a)*6,r*std::sin(a)*6,epoch*13.71+lane*27.3);
    q+=V(noise(q*.37+V(11,0,0))-.5,noise(q*.37+V(0,17,0))-.5,0)*2.4;
    q+=V(noise(q*.9+V(31,0,0))-.5,noise(q*.9+V(0,41,0))-.5,0)*.65;
    double cloud=.6*noise(q*.55)+.4*noise(q*1.17),detail=.55*noise(q*2.1)+.30*noise(q*4.3)+.15*noise(q*8.7);
    double vein=std::pow(std::max(0.,1-std::abs(2*noise(q*2.7)-1)),9),t=clamp((detail-.35)/(.76-.35)),crest=std::pow(t*t*(3-2*t),2);
    if(texture==7)return .12+4*std::pow(detail,3)*(.5+cloud);
    if(texture==8){double x=clamp((cloud-.25)/(.82-.25));return .18+2.2*std::pow(x*x*(3-2*x),3)+.6*std::pow(detail,5)+.18*vein;}
    return .16+.50*cloud+2.7*crest+.85*vein*(.2+crest);
}
inline double reference_filaments(V p,const disk::Parameters& m){
    double r=std::hypot(p.x,p.z),phi=std::atan2(p.z,p.x),phase=m.animate&&m.activity>0?m.time*m.speed/24:0,weight=.5-.5*std::cos(2*PI*(phase-std::floor(phase)));
    return (1-weight)*reference_layer(r,phi,phase+.5,1,m.texture)+weight*reference_layer(r,phi,phase,0,m.texture);
}
inline V thin_disk(V p,V tangent,double& opacity,double gain,const disk::Parameters& material={},double observer=18){
    double r=std::hypot(p.x,p.z);opacity=0;double rin=material.inner,rout=material.outer;
    if(r<rin||r>rout)return V();
    auto smooth=[](double a,double b,double x){double t=clamp((x-a)/(b-a));return t*t*(3-2*t);};
    if(material.model==1){auto shift=disk::shift(p,tangent,observer);V fields=material_fields(p,material);double density=fields.x;
        opacity=disk::opacity(disk::column(r,density,material)/std::max(shift.normal_cosine,1.e-5));
        return disk::spectrum().sample(disk::temperature(r,material)*std::pow(clamp(density/.35,.15,3)*fields.y,.25)*shift.g)*(2.5*gain);}
    V texture_point=p;double light=1;
    if(material.animate&&material.texture==3&&material.activity>0&&material.time>0){double t=material.time*material.speed,w=std::sqrt(.5/(r*r*r)),a=std::atan2(p.z,p.x)-w*t;
        texture_point=V(r*std::cos(a),p.y,r*std::sin(a));
        light+=.35*material.activity*std::pow(.5+.5*std::sin(3*a+r),12)*std::pow(std::sin(t*.03),2);}
    double filament=disk_filament(texture_point)*light;
    if(material.texture==5&&material.animate&&material.activity>0)filament=cinematic_streams(p,material);
    double edge=smooth(rin,rin+.22,r)*(1-smooth(rout*.77,rout,r)),temp=clamp((rout-r)/(rout-rin));
    V color=mix(V(.62,.25,.09),V(1,.86,.65),std::pow(temp,.7));
    double inner=std::pow(rin/r,1.8)*(1-std::exp(-(r-rin)*7));opacity=edge*.99;
    V er=norm(p),k=norm(tangent+er*((1/std::sqrt(1-1/r)-1)*dot(tangent,er)));
    double beta=std::sqrt(.5/(r-1)),gamma=1/std::sqrt(1-beta*beta),mu=dot(V(-p.z,0,p.x)/r,-k);
    double shift=std::sqrt((1-1/r)/(1-1/observer))/(gamma*(1-beta*mu));
    if(material.texture>=6&&material.texture<=8){V hot=mix(V(1,.30,.055),V(1,.91,.72),std::pow(rin/r,.75));double t=smooth(2.8,9.,r),structure=.8*(1-t)+reference_filaments(p,material)*t;
        return hot*((.4+40*inner)*structure*gain);}
    return color*((1.5+16*inner)*filament*(.2+.8*std::pow(shift,3))*gain);
}
inline Result trace(V observer,V direction,const Image* sky,Settings settings={}){
    const auto& material=settings.material;
    State s=initial(observer,norm(direction));double h2=dot(cross(s.p,s.v),cross(s.p,s.v));
    double energy2=1-1/length(observer),transmission=1;Result result;
    for(int i=0;i<12000;++i){
        double r=length(s.p);result.steps=i+1;
        if(r<=1.002){result.captured=true;break;}
        if(r>120&&dot(s.p,s.v)>0){result.escaped=true;result.direction=norm(s.v);break;}
        double dt=std::min(1.8,std::max(.008,.035*r))*settings.step_scale;
        // Resolve finite-thickness disk instead of skipping it in one large step.
        if(!settings.cinematic&&std::abs(s.p.y)<std::max(material.animate?4.5:.6,material.thickness*5)&&r<material.outer+1)dt=std::min(dt,(material.model==1?std::min(.035,std::max(.002,material.thickness*.5)):.035)*settings.step_scale);
        State next=rk4(s,dt,h2);V mid=(s.p+next.p)*.5;double R=std::hypot(mid.x,mid.z);
        double ds=length(next.p-s.p);
        if(settings.disk&&settings.cinematic&&s.p.y*next.p.y<=0&&std::abs(s.p.y-next.p.y)>1e-9){
            V p=mix(s.p,next.p,s.p.y/(s.p.y-next.p.y));double opacity;
            double t=s.p.y/(s.p.y-next.p.y);V tangent=norm(mix(s.v,next.v,t));
            V emission=thin_disk(p,tangent,opacity,settings.disk_gain,material,length(observer));result.radiance+=emission*(transmission*opacity);transmission*=1-opacity;
        }
        if(settings.disk&&!settings.cinematic&&R>material.inner&&R<material.outer&&std::abs(mid.y)<std::max(material.animate?4.5:.8,material.thickness*(material.animate?12:6))){
            double T;V source;
            if(material.model==1){V fields=material_fields(V(mid.x,0,mid.z),material);double density=fields.x;auto shift=disk::shift(mid,norm(s.v+next.v),length(observer));
                double radius=length(mid),A=1-1/radius,dr=dot(next.p-s.p,mid/radius),local_length=std::sqrt(ds*ds+(1/A-1)*dr*dr)/shift.doppler;
                double H=material.thickness*(1+std::min(1.,fields.z*.5*material.activity));
                V profile=material.animate&&material.activity>0?motion::vertical(R,std::atan2(mid.z,mid.x),mid.y,material.time,material.speed,material.activity,material.thickness):V(std::exp(-mid.y*mid.y/(2*H*H))/(std::sqrt(2*PI)*H),1,0);
                double alpha=disk::column(R,density,material)*profile.x;
                T=std::exp(-alpha*local_length);source=disk::spectrum().sample(disk::temperature(R,material)*std::pow(clamp(density/.35,.15,3)*fields.y,.25)*shift.g*profile.y)*(2.5*settings.disk_gain);
            }else{
            double phi=std::atan2(mid.z,mid.x),edge=clamp((R-material.inner)/.5)*clamp((material.outer-R)/1.5);
            double filament=.25+.75*noise(V(R*5,std::sin(phi)*9,std::cos(phi)*9));
            filament*=.3+.7*std::pow(.5+.5*std::sin(R*24+phi*3+noise(mid*3)*5),2);
            double density=edge*std::exp(-mid.y*mid.y/(2*material.thickness*material.thickness))*filament;
            double sigma=2.8*density,tau=sigma*ds;T=std::exp(-tau);
            double temp=clamp((material.outer-R)/(material.outer-material.inner));source=thermal(temp)*((4+18*temp)*(.4+filament)*settings.disk_gain);
            }
            // Absorption/emission formal solution for a piecewise-constant segment.
            result.radiance+=source*(transmission*(1-T));transmission*=T;
        }
        s=next;
        double nr=length(s.p),radial=dot(s.p,s.v)/nr;
        double invariant=radial*radial+(1-1/nr)*h2/(nr*nr);
        result.max_error=std::max(result.max_error,std::abs(invariant-energy2)/energy2);
        if(transmission<1e-7)break;
    }
    if(result.escaped&&settings.background){V d=result.direction;double sinTheta=std::sqrt(std::max(1.e-8,1-d.y*d.y));
        double pixels=settings.angle*settings.background->levels[0].w/(2*PI*std::min(sinTheta,.5));
        double lod=settings.filtering?std::max(0.,std::log2(std::max(1.,pixels))):0;
        result.radiance+=settings.background->sample(d,lod)*(transmission*settings.star_gain);
    }else if(result.escaped&&sky)result.radiance+=sky->direction(result.direction)*(transmission*settings.star_gain);
    return result;
}
inline Image environment(int w,int spp,uint64_t seed,double elevation,Settings settings){
    if(settings.material.model==1)(void)disk::spectrum();
    background::Sky source(settings.sky_path,seed,settings.procedural_stars);settings.background=&source;settings.angle=2*PI/w;Image sky(1,1),env(w,w/2);
    V observer(0,18*std::sin(elevation*PI/180),18*std::cos(elevation*PI/180));
    long long captured=0,escaped=0,steps=0,unresolved=0;
    #pragma omp parallel for schedule(dynamic,1) reduction(+:captured,escaped,steps,unresolved)
    for(int y=0;y<env.h;++y)for(int x=0;x<w;++x){
        RNG rng(seed+uint64_t(y*w+x)*7919);V sum;
        for(int s=0;s<spp;++s){V jitter=settings.sampler?sampling::pixel(y*w+x,uint32_t(seed),s):V(rng.get(),rng.get(),0);V d=sphere_direction((x+jitter.x)/w,(y+jitter.y)/env.h);
            Result r=trace(observer,d,&sky,settings);sum+=r.radiance;captured+=r.captured;escaped+=r.escaped;steps+=r.steps;
            unresolved+=!r.captured&&!r.escaped&&maxc(r.radiance)==0;}
        env.at(x,y)=sum/double(spp);
    }
    std::cout<<"Geodesics: captured="<<captured<<" escaped="<<escaped<<" unresolved_dark="<<unresolved<<" mean_steps="<<double(steps)/(w*env.h*spp)<<"\n";
    return env;
}
inline Image hero(int w,int h,int spp,uint64_t seed,double elevation,double roll,double fov,Settings settings){
    if(settings.material.model==1)(void)disk::spectrum();
    background::Sky source(settings.sky_path,seed,settings.procedural_stars);settings.background=&source;settings.angle=2*std::tan(fov*PI/360)/h;Image sky(1,1),image(w,h);double pitch=elevation*PI/180,a=roll*PI/180,scale=std::tan(fov*PI/360);
    V observer(0,18*std::sin(pitch),18*std::cos(pitch));
    #pragma omp parallel for schedule(dynamic,1)
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){RNG rng(seed+uint64_t(y*w+x)*7919);V c;
        for(int s=0;s<spp;++s){V jitter=settings.sampler?sampling::pixel(y*w+x,uint32_t(seed),s):V(rng.get(),rng.get(),0);double X=(2*(x+jitter.x)/w-1)*double(w)/h*scale,Y=(1-2*(y+jitter.y)/h)*scale;
            V q=norm(V(std::cos(a)*X-std::sin(a)*Y,std::sin(a)*X+std::cos(a)*Y,-1));
            V d(q.x,q.y*std::cos(pitch)+q.z*std::sin(pitch),-q.y*std::sin(pitch)+q.z*std::cos(pitch));
            c+=trace(observer,d,&sky,settings).radiance;}
        image.at(x,y)=c/double(spp);}
    return image;
}
}
