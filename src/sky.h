#pragma once
#include "core.h"

namespace background {
// A shared, linear-light source for CPU/GPU. Photographic radiance scale is artistic.
struct Sky {
    std::vector<Image> levels;
    explicit Sky(const std::string& file,uint64_t seed=42,bool proceduralStars=false){
        std::ifstream f(file,std::ios::binary);std::string magic;int w=0,h=0,maximum=0;
        f>>magic>>w>>h>>maximum;f.get();
        if(!f||magic!="P6"||w!=2*h||w<16||maximum!=255)throw std::runtime_error("Expected 2:1 RGB PPM sky: "+file);
        Image base(w,h);std::vector<unsigned char> bytes(size_t(w)*h*3);f.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()));
        if(!f)throw std::runtime_error("Truncated sky asset");
        std::array<double,256> decoded{};for(int i=0;i<256;++i){double c=i/255.;decoded[i]=(c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4))*.18;}
        for(size_t i=0;i<base.p.size();++i)for(int k=0;k<3;++k)base.p[i][k]=decoded[bytes[i*3+k]];
        // Sparse fictional stars supplement (not replace) the photographic stars.
        // Uniform sphere positions avoid the polar overdensity of uniform latitude.
        RNG rng(seed);
        for(int i=0;i<(proceduralStars?1200:0);++i){double u=rng.get(),v=std::acos(1-2*rng.get())/PI;
            double power=.12+5*std::pow(rng.get(),10),sigma=.45;
            V tint=mix(V(.58,.73,1),V(1,.83,.62),rng.get());
            int cx=int(u*w),cy=int(v*h);
            for(int y=cy-2;y<=cy+2;++y)if(y>=0&&y<h)for(int x=cx-2;x<=cx+2;++x){double dx=x+.5-u*w,dy=y+.5-v*h;
                base.at((x%w+w)%w,y)+=tint*(power*std::exp(-(dx*dx+dy*dy)/(2*sigma*sigma)));}
        }
        levels.push_back(std::move(base));
        while(levels.back().w>1||levels.back().h>1)levels.push_back(downsample(levels.back()));
    }
    static Image downsample(const Image& a){
        Image b(std::max(1,a.w/2),std::max(1,a.h/2));
        struct Tap {int index;double weight;};
        std::vector<std::vector<Tap>> xs(b.w),ys(b.h);
        for(int x=0;x<b.w;++x){double lo=double(x)*a.w/b.w,hi=double(x+1)*a.w/b.w;
            for(int sx=int(lo);sx<std::min(a.w,int(std::ceil(hi)));++sx)xs[x].push_back({sx,(std::min(hi,double(sx+1))-std::max(lo,double(sx)))/(hi-lo)});}
        for(int y=0;y<b.h;++y){double lo=double(y)*a.h/b.h,hi=double(y+1)*a.h/b.h,total=std::cos(PI*lo/a.h)-std::cos(PI*hi/a.h);
            for(int sy=int(lo);sy<std::min(a.h,int(std::ceil(hi)));++sy){double lower=std::max(lo,double(sy)),upper=std::min(hi,double(sy+1));
                ys[y].push_back({sy,(std::cos(PI*lower/a.h)-std::cos(PI*upper/a.h))/total});}}
        // Exact area overlap also handles odd sizes (e.g. 375->187), without
        // dropping the last row/column of a non-power-of-two panorama.
        #pragma omp parallel for
        for(int y=0;y<b.h;++y)for(int x=0;x<b.w;++x){V sum;
            for(const auto& yy:ys[y])for(const auto& xx:xs[x])sum+=a.at(xx.index,yy.index)*(xx.weight*yy.weight);
            b.at(x,y)=sum;}
        return b;
    }
    V sample(V d,double lod=0)const{d=norm(d);double u=std::abs(d.y)>.9999999?.5:std::atan2(d.z,d.x)/(2*PI)+.5,v=std::acos(clamp(d.y,-1,1))/PI;lod=clamp(lod,0,double(levels.size()-1));int i=int(lod);return mix(levels[i].bilinear(u,v),levels[std::min(i+1,int(levels.size()-1))].bilinear(u,v),lod-i);}
};
inline std::string asset(const std::string& shaderDirectory){
    auto directory=std::filesystem::absolute(shaderDirectory).lexically_normal();
    for(;;){auto candidate=directory/"assets/sky/milky_way.ppm";if(std::filesystem::exists(candidate))return candidate.string();auto parent=directory.parent_path();if(parent==directory)break;directory=parent;}
    throw std::runtime_error("Cannot locate assets/sky/milky_way.ppm above shader directory");
}
}
