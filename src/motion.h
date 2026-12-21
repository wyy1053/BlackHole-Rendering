#pragma once
#include "core.h"
#include "sampling.h"
namespace motion {
// Normalized vertical profile: a corrugated body plus finite-lived lofted lobes.
inline V vertical(double r,double phi,double y,double time,double speed,double activity,double base){
    double t=time*speed,w=std::sqrt(.5/(r*r*r)),a=phi-w*t;
    double lift=std::min(1.5,activity),center=lift*(.32*std::sin(3*a+r*.9)+.18*std::sin(5*a-r*1.3+t*.13));
    double H=base+lift*(.10+.12*std::pow(.5+.5*std::sin(2*a+r),2));
    double body=std::exp(-.5*std::pow((y-center)/H,2))/(std::sqrt(2*PI)*H),lobes=0;
    for(int i=0;i<4;++i){double age=time*speed/40+i*.25;age-=std::floor(age);double gate=std::pow(std::sin(PI*age),2);
        double rc=4.2+i*1.45+.5*std::sin(PI*age),angle=i*2.399+w*t;
        double da=std::atan2(std::sin(phi-angle),std::cos(phi-angle)),z=(i%2?1:-1)*lift*(.35+1.9*std::sin(PI*age));
        double sigma=.16+.22*gate;
        lobes+=lift*gate*std::exp(-.5*(std::pow((r-rc)/.55,2)+std::pow(da/.24,2)+std::pow((y-z)/sigma,2)))/(std::sqrt(2*PI)*sigma);
    }
    return {body+.9*lobes,clamp((body+.38*lobes)/std::max(body+lobes,1.e-12),.38,1),lobes};
}
inline double random(uint32_t key){return double(sampling::hash(key)>>8)/16777216.;}
inline double fract(double t){return t-std::floor(t);}
template<class Noise> V fields(double r,double phi,double inner,double outer,double time,double speed,double activity,Noise noise){
    double t=time*speed,omega=std::sqrt(.5/(r*r*r));
    auto layer=[&](double phase,int lane){double age=fract(phase)*36;uint32_t epoch=uint32_t(std::floor(phase));
        double seed=random(epoch*92821u+uint32_t(lane)*68917u+17u),angle=phi-omega*age;
        double curl=angle+.65*std::sin(r*1.1-t*.10)+.25*std::sin(3*angle+t*.07);
        V q(r*1.7+seed*37,std::cos(curl)*5,std::sin(curl)*5);
        q.x+=(noise(q*.35+V(0,0,t*.08))-.5)*1.4;q.z+=.6*std::sin(t*.12+q.x*.6);
        double cloud=.5*noise(q)+.3*noise(q*2.1)+.2*noise(q*5.3);
        double ridge=.5+.5*std::sin(2.8*r+3*angle+5*noise(q*.6)-t*.12);
        return clamp(std::exp((cloud-.5)*4)*(.45+1.3*ridge*ridge),.15,3);};
    double phase=t/36,weight=.5-.5*std::cos(2*PI*fract(phase));
    double mass=layer(phase,0)*weight+layer(phase+.5,1)*(1-weight),flare=0;
    for(uint32_t i=0;i<10;++i){double period=32+24*random(i*37+1),cycle=t/period+random(i*37+2),age=fract(cycle);uint32_t key=uint32_t(std::floor(cycle))*7919u+i*104729u;
        double rc=inner+(outer-inner)*(.12+.72*random(key+3)),dr=(r-rc)/(.25+.45*random(key+7));
        if(std::abs(dr)>8)continue; // Gaussian tail < 1.3e-14 per flare.
        double angle=2*PI*random(key+5)+omega*age*period;
        double da=std::atan2(std::sin(phi-angle),std::cos(phi-angle));
        da/=.12+.22*random(key+9);double gate=std::pow(std::sin(PI*age),4);
        flare+=gate*(.7+.8*random(key+11))*std::exp(-.5*(dr*dr+da*da));}
    // Long-lived spiral ridges make angular advection visually trackable.
    double crest=std::pow(.5+.5*std::cos(2*(phi-omega*t)+1.2*std::log(r/inner)),8);
    mass*=.65+crest;
    // Prescribed coherent density/heating, not a fluid or magnetic-field solve.
    return {.35*clamp(1+activity*(mass-1)+.12*activity*flare,.15,3),1+std::min(24.,activity*(5*flare+1.5*crest)),flare};
}
}
