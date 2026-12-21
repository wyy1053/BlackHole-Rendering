#pragma once
#include "core.h"

namespace pt {
struct Ray {V o,d;};
struct Material {V color;double roughness=.4,metallic=0;bool glass=false;V emission;bool textured=false;};
struct Tri {V a,b,c,n;int material;};
struct Hit {double t=1e30;V p,n;int material=-1;bool front=true;};
struct Bounds {
    V lo=V(1e30),hi=V(-1e30);
    void add(V p){lo=minv(lo,p);hi=maxv(hi,p);}
    void add(const Bounds& b){add(b.lo);add(b.hi);}
    double area()const {V d=maxv(hi-lo,V(0));return 2*(d.x*d.y+d.y*d.z+d.z*d.x);}
    double entry(Ray r,double tmax)const{
        double tmin=1e-5;
        for(int k=0;k<3;++k){
            if(std::abs(r.d[k])<1e-14){if(r.o[k]<lo[k]||r.o[k]>hi[k])return std::numeric_limits<double>::infinity();continue;}
            double a=(lo[k]-r.o[k])/r.d[k],b=(hi[k]-r.o[k])/r.d[k];if(a>b)std::swap(a,b);
            tmin=std::max(tmin,a);tmax=std::min(tmax,b);if(tmax<tmin)return std::numeric_limits<double>::infinity();
        }return tmin;
    }
    bool intersect(Ray r,double tmax)const{return std::isfinite(entry(r,tmax));}
};
struct Node {Bounds bounds;int left=-1,right=-1,start=0,count=0;};
struct Scene {
    std::vector<Tri> triangles;std::vector<Material> materials;std::vector<int> order;std::vector<Node> nodes;
    int material(Material m){materials.push_back(m);return int(materials.size())-1;}
    void triangle(V a,V b,V c,int m){triangles.push_back({a,b,c,norm(cross(b-a,c-a)),m});}
    void quad(V a,V b,V c,V d,int m){triangle(a,b,c,m);triangle(a,c,d,m);}
    void box(V c,V h,int m){
        V v[8];for(int i=0;i<8;++i)v[i]=c+V((i&1)?h.x:-h.x,(i&2)?h.y:-h.y,(i&4)?h.z:-h.z);
        const int faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
        for(auto& f:faces)quad(v[f[0]],v[f[1]],v[f[2]],v[f[3]],m);
    }
    void cylinder(V c,double radius,double depth,int m,int segments=64){
        for(int i=0;i<segments;++i){double a=i*2*PI/segments,b=(i+1)*2*PI/segments;
            V p(radius*std::cos(a),radius*std::sin(a),0),q(radius*std::cos(b),radius*std::sin(b),0),z(0,0,depth*.5);
            quad(c+p-z,c+q-z,c+q+z,c+p+z,m);triangle(c+z,c+p+z,c+q+z,m);triangle(c-z,c+q-z,c+p-z,m);}
    }
    void torus(V c,double R,double r,int m){
        auto pos=[&](double u,double v){return c+V((R+r*std::cos(v))*std::cos(u),(R+r*std::cos(v))*std::sin(u),r*std::sin(v));};
        for(int i=0;i<72;++i)for(int j=0;j<12;++j){double a=i*2*PI/72,b=(i+1)*2*PI/72,t=j*2*PI/12,u=(j+1)*2*PI/12;quad(pos(a,t),pos(b,t),pos(b,u),pos(a,u),m);}
    }
    Bounds bounds(int i)const {Bounds b;b.add(triangles[i].a);b.add(triangles[i].b);b.add(triangles[i].c);return b;}
    V centroid(int i)const{return (triangles[i].a+triangles[i].b+triangles[i].c)/3;}
    int build_node(int begin,int end){
        int id=int(nodes.size());nodes.emplace_back();Bounds b,cb;
        for(int i=begin;i<end;++i){b.add(bounds(order[i]));cb.add(centroid(order[i]));}
        nodes[id].bounds=b;int count=end-begin;
        if(count<=4){nodes[id].start=begin;nodes[id].count=count;return id;}
        constexpr int B=12;double best=1e300;int axis=-1,split=-1;
        for(int k=0;k<3;++k){double extent=cb.hi[k]-cb.lo[k];if(extent<1e-10)continue;
            Bounds bins[B];int counts[B]={};
            for(int i=begin;i<end;++i){int bin=std::min(B-1,int(B*(centroid(order[i])[k]-cb.lo[k])/extent));counts[bin]++;bins[bin].add(bounds(order[i]));}
            for(int s=0;s<B-1;++s){Bounds l,r;int nl=0,nr=0;
                for(int j=0;j<=s;++j)if(counts[j]){l.add(bins[j]);nl+=counts[j];}
                for(int j=s+1;j<B;++j)if(counts[j]){r.add(bins[j]);nr+=counts[j];}
                if(!nl||!nr)continue;
                double cost=l.area()*nl+r.area()*nr;
                if(cost<best){best=cost;axis=k;split=s;}}
        }
        int mid=begin+count/2;
        if(axis>=0){double edge=cb.lo[axis]+(cb.hi[axis]-cb.lo[axis])*(split+1)/B;
            auto it=std::partition(order.begin()+begin,order.begin()+end,[&](int i){return centroid(i)[axis]<edge;});mid=int(it-order.begin());}
        if(mid==begin||mid==end)mid=begin+count/2;
        int left=build_node(begin,mid),right=build_node(mid,end);nodes[id].left=left;nodes[id].right=right;return id;
    }
    void build(){order.resize(triangles.size());std::iota(order.begin(),order.end(),0);nodes.clear();if(!order.empty())build_node(0,int(order.size()));}
    bool triangle_hit(int i,Ray ray,Hit& hit)const{
        const Tri& t=triangles[i];V e1=t.b-t.a,e2=t.c-t.a,p=cross(ray.d,e2);double det=dot(e1,p);
        if(std::abs(det)<1e-12)return false;
        double inv=1/det;V tv=ray.o-t.a;double u=dot(tv,p)*inv;if(u<0||u>1)return false;
        V q=cross(tv,e1);double v=dot(ray.d,q)*inv;if(v<0||u+v>1)return false;double d=dot(e2,q)*inv;
        if(d<=1e-5||d>=hit.t)return false;
        hit.t=d;hit.p=ray.o+ray.d*d;hit.front=dot(ray.d,t.n)<0;hit.n=hit.front?t.n:-t.n;hit.material=t.material;return true;
    }
    bool intersect(Ray ray,Hit& hit,bool brute=false,bool any=false,bool ordered=false)const{
        bool found=false;if(brute){for(size_t i=0;i<triangles.size();++i){if(triangle_hit(int(i),ray,hit)){found=true;if(any)return true;}}return found;}
        if(nodes.empty())return false;
        int stack[128],top=0;stack[top++]=0;
        while(top){const Node& n=nodes[stack[--top]];if(!n.bounds.intersect(ray,hit.t))continue;
            if(n.count){for(int j=0;j<n.count;++j)if(triangle_hit(order[n.start+j],ray,hit)){found=true;if(any)return true;}}
            else {if(top>125)throw std::runtime_error("BVH stack overflow");if(ordered){double left=nodes[n.left].bounds.entry(ray,hit.t),right=nodes[n.right].bounds.entry(ray,hit.t);
                if(left<right){if(std::isfinite(right))stack[top++]=n.right;if(std::isfinite(left))stack[top++]=n.left;}
                else {if(std::isfinite(left))stack[top++]=n.left;if(std::isfinite(right))stack[top++]=n.right;}}
                else {stack[top++]=n.left;stack[top++]=n.right;}}}
        return found;
    }
    bool visible(V p,V d,double distance=1e30)const {Hit h;h.t=distance-1e-4;return !intersect({p+d*2e-4,d},h,false,true);}
};

// Piecewise-constant luminance distribution with exact texel solid angles.
struct Environment {
    Image image;std::vector<double> cdf;double total=0,pitch=12*PI/180;
    explicit Environment(Image im,double elevation=12):image(std::move(im)),pitch(elevation*PI/180){
        cdf.reserve(image.p.size());
        for(int y=0;y<image.h;++y){double solid=2*PI/image.w*(std::cos(PI*y/image.h)-std::cos(PI*(y+1)/image.h));
            for(int x=0;x<image.w;++x){total+=(std::max(0.,lum(image.at(x,y)))+1e-5)*solid;cdf.push_back(total);}}
        if(total<=0)throw std::runtime_error("Empty environment distribution");
    }
    V world(V d)const{return {d.x,d.y*std::cos(pitch)+d.z*std::sin(pitch),-d.y*std::sin(pitch)+d.z*std::cos(pitch)};}
    V camera(V d)const{return {d.x,d.y*std::cos(pitch)-d.z*std::sin(pitch),d.y*std::sin(pitch)+d.z*std::cos(pitch)};}
    V lookup(V d)const{return image.direction(world(d));}
    double pdf(V d)const{
        d=world(norm(d));double u=std::atan2(d.z,d.x)/(2*PI)+.5,v=std::acos(clamp(d.y,-1,1))/PI;
        int x=std::min(image.w-1,int(u*image.w)),y=std::min(image.h-1,int(v*image.h));
        return (std::max(0.,lum(image.at(x,y)))+1e-5)/total;
    }
    V sample(RNG& rng,double& pdf_out)const{
        size_t i=std::min(cdf.size()-1,size_t(std::lower_bound(cdf.begin(),cdf.end(),rng.get()*total)-cdf.begin()));
        int x=int(i%image.w),y=int(i/image.w);double u=(x+rng.get())/image.w;
        double t=rng.get(),ct=(1-t)*std::cos(PI*y/image.h)+t*std::cos(PI*(y+1)/image.h);
        V d=camera(sphere_direction(u,std::acos(clamp(ct,-1,1))/PI));pdf_out=pdf(d);return d;
    }
};
inline double power(double a,double b){return a*a/(a*a+b*b+1e-100);}
inline V fresnel(V f0,double c){return f0+(V(1)-f0)*std::pow(1-clamp(c),5);}
inline double ggxD(double nh,double alpha){double a2=alpha*alpha,t=nh*nh*(a2-1)+1;return a2/(PI*t*t);}
inline double smith(double nv,double alpha){return 2*nv/(nv+std::sqrt(alpha*alpha+(1-alpha*alpha)*nv*nv));}
struct BSDF {V f;double pdf=0;};
inline BSDF evaluate(const Material& m,V n,V wo,V wi){
    double nv=dot(n,wo),nl=dot(n,wi);if(nv<=0||nl<=0)return {};
    V h=norm(wo+wi);double nh=std::max(0.,dot(n,h)),vh=std::max(0.,dot(wo,h));
    double alpha=std::max(.025,m.roughness*m.roughness),D=ggxD(nh,alpha),G=smith(nv,alpha)*smith(nl,alpha);
    V F=fresnel(mix(V(.04),m.color,m.metallic),vh);
    V diffuse=(V(1)-F)*m.color*((1-m.metallic)/PI),spec=F*(D*G/(4*nv*nl));
    double prob=.35+.55*m.metallic;
    return {diffuse+spec,(1-prob)*nl/PI+prob*D*nh/std::max(4*vh,1e-12)};
}
inline V sample_bsdf(const Material& m,V n,V wo,RNG& rng){
    double prob=.35+.55*m.metallic;
    if(rng.get()>=prob)return cosine(n,rng);
    double alpha=std::max(.025,m.roughness*m.roughness),u=rng.get(),phi=2*PI*rng.get();
    double ct=std::sqrt((1-u)/(1+(alpha*alpha-1)*u)),st=std::sqrt(std::max(0.,1-ct*ct));
    V h=local(n,{st*std::cos(phi),st*std::sin(phi),ct});return reflect(-wo,h);
}
inline Material at_surface(Material m,V p){
    if(m.textured){double seams=(std::fmod(std::abs(p.x*8),1)<.035||std::fmod(std::abs(p.y*13),1)<.035)? .28:1;
        double wave=.92+.08*std::sin(p.x*130+p.y*17);m.color*=seams*wave;}
    return m;
}

struct Lights {
    // A camera-facing rectangular panel. Its emissive geometry is also in the BVH.
    V center=V(-1.8,2.5,-2.5),u=V(.8,0,0),v=V(0,.35,0),normal=V(0,0,-1),radiance=V(20,24,32);
    V point=V(3,.2,-3),intensity=V(55,38,15);
    double area()const{return 4*length(cross(u,v));}
    double pdf(V origin,V direction)const{
        double den=dot(direction,normal);if(std::abs(den)<1e-12)return 0;
        double t=dot(center-origin,normal)/den;if(t<=1e-5)return 0;V q=origin+direction*t-center;
        if(std::abs(dot(q,u)/dot(u,u))>1||std::abs(dot(q,v)/dot(v,v))>1)return 0;
        return t*t/(std::max(1e-12,std::abs(den))*area());
    }
};
inline Scene make_probe(const Lights& light){
    Scene s;
    int ceramic=s.material({V(.65,.7,.72),.38,.12,false,V(),false});
    int gold=s.material({V(.82,.5,.17),.32,.88,false,V(),false});
    int metal=s.material({V(.45,.53,.58),.2,.95,false,V(),false});
    int dark=s.material({V(.025,.045,.085),.25,.65,false,V(),true});
    int glass=s.material({V(.94,.98,1),.02,0,true,V(),false});
    int lamp=s.material({V(1),.5,0,false,light.radiance,false});
    int label=s.material({V(.8,.06,.012),.6,0,false,V(),false});
    V c(2.15,-1.35,-5.2);
    s.box(c,V(.64,.45,.55),gold);
    s.box(c+V(0,.0,.57),V(.66,.47,.045),ceramic);
    s.cylinder(c+V(0,.02,.67),.32,.15,metal);
    s.cylinder(c+V(0,.02,.76),.245,.04,glass);
    s.cylinder(c+V(0,.02,.71),.23,.015,dark);
    s.torus(c+V(0,.02,.79),.29,.045,metal);
    s.box(c+V(-.43,-.28,.625),V(.12,.028,.008),label);
    s.box(c+V(.43,-.28,.625),V(.1,.028,.008),dark);
    // Segmented solar wings, with physically separated cells and supporting bars.
    for(int side:{-1,1}){
        s.box(c+V(side*1.17,0,-.15),V(.6,.035,.04),metal);
        for(int i=0;i<3;++i)for(int j=0;j<4;++j){V q=c+V(side*(.9+i*.36),-.55+j*.35,-.1);
            s.box(q,V(.165,.16,.025),dark);}
    }
    s.box(c+V(.25,.8,-.2),V(.025,.4,.025),metal);
    s.torus(c+V(.25,1.15,-.2),.24,.022,metal);
    s.box(c+V(0,-.65,-.2),V(.035,.3,.035),metal);
    // Area panel lies outside the hero framing but lights the probe.
    s.quad(light.center-light.u-light.v,light.center+light.u-light.v,
           light.center+light.u+light.v,light.center-light.u+light.v,lamp);
    s.build();return s;
}
struct TraceStats {int invalid=0;};
inline V trace(Ray ray,const Scene& scene,const Environment& env,const Lights& lights,RNG& rng){
    V L,throughput(1);double previous_pdf=0;bool delta=true;V previous;
    for(int depth=0;depth<12;++depth){
        Hit hit;
        if(!scene.intersect(ray,hit)){
            double w=delta?1:power(previous_pdf,env.pdf(ray.d));L+=throughput*env.lookup(ray.d)*w;break;
        }
        Material m=at_surface(scene.materials[hit.material],hit.p);
        if(maxc(m.emission)>0){
            // The panel emits only from the -z side, matching its sampling normal.
            if(dot(lights.normal,-ray.d)>0){double w=delta?1:power(previous_pdf,lights.pdf(previous,ray.d));L+=throughput*m.emission*w;}break;
        }
        V wo=-ray.d,n=hit.n;
        if(m.glass){
            double eta=hit.front?1/1.5:1.5,cosi=clamp(dot(wo,n)),sin2=eta*eta*(1-cosi*cosi);
            double r0=std::pow((1-1.5)/(1+1.5),2),F=r0+(1-r0)*std::pow(1-cosi,5);
            V next;
            if(sin2>=1||rng.get()<F)next=reflect(ray.d,n);
            else {next=ray.d*eta+n*(eta*cosi-std::sqrt(std::max(0.,1-sin2)));throughput*=eta*eta;throughput*=m.color;}
            ray={hit.p+next*2e-4,norm(next)};delta=true;
        }else{
            double epdf;V ed=env.sample(rng,epdf);BSDF eb=evaluate(m,n,wo,ed);double nl=std::max(0.,dot(n,ed));
            if(nl>0&&scene.visible(hit.p,ed))L+=throughput*eb.f*env.lookup(ed)*(nl*power(epdf,eb.pdf)/epdf);
            V lp=lights.center+lights.u*(2*rng.get()-1)+lights.v*(2*rng.get()-1),ld=lp-hit.p;
            double dist=length(ld);ld=ld/dist;double lc=dot(lights.normal,-ld),nd=dot(n,ld);
            if(lc>0&&nd>0&&scene.visible(hit.p,ld,dist)){
                double pdf=dist*dist/(lc*lights.area());BSDF b=evaluate(m,n,wo,ld);
                L+=throughput*b.f*lights.radiance*(nd*power(pdf,b.pdf)/pdf);
            }
            V pd=lights.point-hit.p;double d2=dot(pd,pd);pd=norm(pd);double pc=dot(n,pd);
            if(pc>0&&scene.visible(hit.p,pd,std::sqrt(d2)))L+=throughput*evaluate(m,n,wo,pd).f*lights.intensity*(pc/d2);
            V next=sample_bsdf(m,n,wo,rng);BSDF b=evaluate(m,n,wo,next);
            if(b.pdf<=1e-15||dot(n,next)<=0)break;
            throughput*=b.f*(dot(n,next)/b.pdf);previous=hit.p;previous_pdf=b.pdf;delta=false;
            ray={hit.p+next*2e-4,norm(next)};
        }
        if(depth>=3){double survival=clamp(maxc(throughput),.05,.95);if(rng.get()>survival)break;throughput*=1/survival;}
        if(!finite(throughput)||!finite(L))throw std::runtime_error("Non-finite PT throughput");
    }
    return maxv(L,V(0));
}
inline Image render(int w,int h,int spp,const Scene& scene,const Environment& env,const Lights& lights,uint64_t seed){
    Image image(w,h);double scale=std::tan(54*PI/360),aspect=double(w)/h;
    #pragma omp parallel for schedule(dynamic,1)
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        RNG rng(seed+uint64_t(y*w+x)*104729);V color;
        for(int s=0;s<spp;++s){V d=norm(V((2*(x+rng.get())/w-1)*aspect*scale,(1-2*(y+rng.get())/h)*scale,-1));
            color+=trace({V(),d},scene,env,lights,rng);}
        image.at(x,y)=color/double(spp);
    }
    return image;
}
}
