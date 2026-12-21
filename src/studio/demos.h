#pragma once
#include "renderer.h"
namespace studio {
inline Settings demoScene(int id) {
    Settings s;
    auto path = "src/studio/demos/" + (id == 0 ? std::string("startup") : std::to_string(id)) + ".json";
    if (!s.load(path)) throw std::runtime_error("Invalid demo: " + path);
    return s;
}
inline void benchmarkDemos(Renderer &r, std::string root) {
    root += "demo-bench/";
    std::filesystem::create_directories(root);
    std::ofstream csv(root + "timings.csv");
    csv << "demo,width,spp,mode,frame,ray_ms,optics_ms\n";
    auto &s = r.slots[0];
    for (int width : {1280,1920}) {
        r.resize(width, width * 9 / 16);
        r.spp = width == 1280 ? 2 : 4;
        for (int id=1; id<=6; ++id) {
            auto a=demoScene(id);
            auto record=[&](const char *mode,int frame){
                csv<<id<<','<<width<<','<<r.spp<<','<<mode<<','<<frame<<','<<s.ray<<','<<s.optics<<'\n';
            };
            float t=a.time;
            for(int i=-5;i<24;i++){
                a.time=t+i/24.f;
                r.draw(a,0,1);
                if(i>=0)record("moving",i);
                if(i==0)r.save(0,root+std::to_string(id)+"-"+std::to_string(width),false);
            }
            std::cout<<"Demo "<<id<<" width "<<width<<std::endl;
            if(width!=1280 || id!=3)continue;
            a.time=t;
            for(int i=1;i<=16;i++){
                r.draw(a,0,16);
                if(s.count!=i)throw std::runtime_error("Accumulation failed");
                record("progressive",i);
                if(i==16 || i==4)r.save(0,root+"round"+std::to_string(i),false);
            }
            float ev=a.ev;
            for(int i=0;i<24;i++){
                a.ev=ev+.01f*(i+1);
                r.draw(a,0,16);
                if(s.ray!=0 || s.count!=16)throw std::runtime_error("Cache invalidated");
                record("exposure",i);
            }
            r.save(0,root+"cached",false);
            s.count=0;
            for(int i=1;i<=16;i++){
                r.draw(a,0,16);
                record("rebuild",i);
            }
            r.save(0,root+"rebuilt",false);
        }
    }
}
}
