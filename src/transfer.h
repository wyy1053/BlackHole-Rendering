#pragma once
#include "core.h"
namespace transfer {
// Schwarzschild orbit-plane table: u=1/r, w=du/dphi, u''=-u+3u^2/2.
// Stores full radial trajectories and endpoint states, not just deflection.
struct Table {
    static constexpr int angles=1024,phases=1024;
    static constexpr double maximum_phase=12*PI,epsilon=1.e-4;
    double observer,critical;std::vector<float> orbit,endpoints;
    explicit Table(double radius):observer(radius),critical(PI-std::asin(1.5*std::sqrt(3.)*std::sqrt(1-1/radius)/radius)),orbit(size_t(angles)*phases*4),endpoints(angles*4){
        #pragma omp parallel for
        for(int row=0;row<angles;++row){double a=angle(double(row)/(angles-1)),h=radius*std::sin(a),u=1/radius,w=std::abs(h)>1.e-10?-std::sqrt(1-1/radius)*std::cos(a)/h:0,phi=0;int event=std::abs(h)>1.e-10?0:2;
            double endphi=0,endu=u,endw=w;
            for(int column=0;column<phases;++column){double target=maximum_phase*column/(phases-1);
                while(!event&&phi<target-1.e-12){double dt=std::min(.001,target-phi),old=u,oldw=w;step(u,w,dt);
                    if(u<=1/120.||u>=1/1.002){double boundary=u<=1/120.?1/120.:1/1.002,t=clamp((boundary-old)/(u-old));event=u<=1/120.?1:-1;endphi=phi+t*dt;endu=boundary;endw=oldw+(w-oldw)*t;u=endu;w=endw;}
                    phi+=dt;
                }
                size_t i=(size_t(row)*phases+column)*4;orbit[i]=float(u);orbit[i+1]=float(w);
            }
            endpoints[row*4]=float(endphi);endpoints[row*4+1]=float(endu);endpoints[row*4+2]=float(endw);endpoints[row*4+3]=float(event==2?0:event);
        }
    }
    double angle(double t)const{return t<.5?critical-epsilon*std::expm1((1-2*t)*std::log1p(critical/epsilon)):critical+epsilon*std::expm1((2*t-1)*std::log1p((PI-critical)/epsilon));}
    static void step(double& u,double& w,double h){auto a=[](double x){return -x+1.5*x*x;};double k1=a(u),u2=u+w*h*.5,w2=w+k1*h*.5,k2=a(u2),u3=u+w2*h*.5,w3=w+k2*h*.5,k3=a(u3),u4=u+w3*h,w4=w+k3*h,k4=a(u4);u+=(w+2*w2+2*w3+w4)*h/6;w+=(k1+2*k2+2*k3+k4)*h/6;}
};
}
