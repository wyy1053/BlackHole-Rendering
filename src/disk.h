#pragma once
#include "core.h"
#include <sstream>

namespace disk {
// Steady, zero-torque Newtonian thin-disk profile, not Novikov-Thorne/GRMHD.
struct Parameters {
    int model=1,texture=1,eruption=0;bool animate=false;double time=0,speed=12,activity=1;
    std::string flow_file;
    double peak_temperature=6500,normal_tau=3,inner=3.03,outer=11,thickness=.085;
};
inline double profile(double r,double inner){double x=r/inner;return x>1?std::pow(x,-3)*(1-1/std::sqrt(x)):0;}
inline double temperature(double r,const Parameters& p){return p.peak_temperature*std::pow(profile(r,p.inner)/profile(p.inner*49/36,p.inner),.25);}
inline double matter_edge(double r,const Parameters& p){auto smooth=[](double a,double b,double x){double t=clamp((x-a)/(b-a));return t*t*(3-2*t);};return smooth(p.inner,p.inner+.12,r)*(1-smooth(p.outer*.9,p.outer,r));}
inline double column(double r,double texture,const Parameters& p){return p.normal_tau*matter_edge(r,p)*std::sqrt(p.inner/r)*clamp(texture/.35,.15,3);}
inline double opacity(double tau){return -std::expm1(-std::max(0.,tau));}
struct Shift {double g,doppler,normal_cosine;};
inline Shift shift(V p,V tangent,double observer){double r=length(p);V er=p/r;
    V k=norm(tangent+er*((1/std::sqrt(1-1/r)-1)*dot(tangent,er)));
    double R=std::hypot(p.x,p.z),beta=std::sqrt(.5/(R-1)),gamma=1/std::sqrt(1-beta*beta);
    double mu=dot(V(-p.z,0,p.x)/R,-k),D=1/(gamma*(1-beta*mu));
    return {std::sqrt((1-1/r)/(1-1/observer))*D,D,std::abs(k.y)*D};
}
// B_lambda in SI per metre, integrated against CIE 1931 2-degree functions.
inline double planck(double wavelength,double temperature){if(temperature<=0)return 0;constexpr double h=6.62607015e-34,c=299792458.,k=1.380649e-23;
    double exponent=h*c/(wavelength*k*temperature);return exponent>700?0:2*h*c*c/(std::pow(wavelength,5)*std::expm1(exponent));}
struct Spectrum {
    static constexpr int size=2048;
    static constexpr double minimum=300,maximum=100000;
    struct CMF {double wavelength;V xyz;};std::vector<CMF> observer;std::vector<V> table;double normalization=1;
    explicit Spectrum(const std::string& file="assets/spectra/CIE_xyz_1931_2deg.csv"){
        std::ifstream f(file);if(!f)throw std::runtime_error("Cannot read CIE observer: "+file);std::string line;
        while(std::getline(f,line)){std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);double nm;V xyz;
            if(!(row>>nm>>xyz.x>>xyz.y>>xyz.z))throw std::runtime_error("Invalid CIE observer row");
            observer.push_back({nm*1.e-9,xyz});}
        if(observer.size()!=471||std::abs(observer.front().wavelength-360.e-9)>1.e-15||std::abs(observer.back().wavelength-830.e-9)>1.e-15)throw std::runtime_error("Expected CIE 360..830 nm, 1 nm observer");
        normalization=lum(integrate(6500));table.reserve(size);
        for(int i=0;i<size;++i)table.push_back(maxv(integrate(minimum*std::pow(maximum/minimum,double(i)/(size-1)))/normalization,V()));
    }
    V integrate(double temperature)const{V xyz;for(size_t i=0;i<observer.size();++i){const auto& q=observer[i];double endpoint=i==0||i+1==observer.size()?.5:1.;xyz+=q.xyz*(planck(q.wavelength,temperature)*1.e-9*endpoint);}
        // CIE XYZ -> linear sRGB (D65), without chromatic adaptation of the emitter.
        return {3.2406*xyz.x-1.5372*xyz.y-.4986*xyz.z,-.9689*xyz.x+1.8758*xyz.y+.0415*xyz.z,.0557*xyz.x-.2040*xyz.y+1.0570*xyz.z};}
    V sample(double temperature)const{if(temperature<minimum)return V();double x=clamp(std::log(temperature/minimum)/std::log(maximum/minimum),0,1)*(size-1);int i=std::min(int(x),size-2);return mix(table[i],table[i+1],x-i);}
};
inline const Spectrum& spectrum(){static const Spectrum value;return value;}
}
