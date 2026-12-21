#pragma once
#include "core.h"
#include "sky.h"
#include "disk.h"
#include "transfer.h"
#include <map>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>

namespace gpu {
// Hidden WGL context. No window is shown; all rendering is compute dispatches.
struct Context {
    HWND window=nullptr;HDC dc=nullptr;HGLRC rc=nullptr;
    bool own_window=true;
    std::vector<GLuint> buffers,programs;std::map<std::string,GLuint> programCache;GLuint heroBuffer=0;int heroWidth=0,heroHeight=0;
    std::string renderer;
    GLuint flowTexture=0,volumeTexture=0;std::string flowLoaded;float flowExtent=0;int flowKind=0;
    std::array<float,4> volumeBounds{2.7f,16.f,-1.8f,1.8f};
    float volumeStretch=0;int volumeChannels=2;
    bool generatedSurface=false;float generatedSurfaceBound=0;
    bool referenceKernel=false;
    double referenceRadialExponent=1.8;
    bool referenceCorona=false;double coronaStrength=0;
    GLuint skyTexture=0,blackbodyTexture=0,orbitTexture=0,endpointTexture=0;bool transferEnabled=false;double transferRadius=0,transfer_prepare_seconds=0;
    uint64_t skySeed=0;std::string skyDirectory,skyFile;bool skyProcedural=false,loadedProcedural=false;
    std::vector<uint32_t> adaptiveBudgets;
    int adaptiveMin=0;double adaptive_prepare_seconds=0;uint64_t actual_samples=0;
    int bvhMode=2;
    int dispatchRows=64,sampleBatch=1,sampler=1;bool synchronous=false;
    double diskShutter=0;
    double setup_seconds=0,submit_seconds=0,gpu_seconds=0,readback_seconds=0;
    #define GPU_FN(TYPE,NAME) TYPE NAME=nullptr;
    GPU_FN(PFNGLCREATESHADERPROC,glCreateShader)
    GPU_FN(PFNGLSHADERSOURCEPROC,glShaderSource)
    GPU_FN(PFNGLCOMPILESHADERPROC,glCompileShader)
    GPU_FN(PFNGLGETSHADERIVPROC,glGetShaderiv)
    GPU_FN(PFNGLGETSHADERINFOLOGPROC,glGetShaderInfoLog)
    GPU_FN(PFNGLCREATEPROGRAMPROC,glCreateProgram)
    GPU_FN(PFNGLATTACHSHADERPROC,glAttachShader)
    GPU_FN(PFNGLLINKPROGRAMPROC,glLinkProgram)
    GPU_FN(PFNGLGETPROGRAMIVPROC,glGetProgramiv)
    GPU_FN(PFNGLGETPROGRAMINFOLOGPROC,glGetProgramInfoLog)
    GPU_FN(PFNGLDELETESHADERPROC,glDeleteShader)
    GPU_FN(PFNGLDELETEPROGRAMPROC,glDeleteProgram)
    GPU_FN(PFNGLUSEPROGRAMPROC,glUseProgram)
    GPU_FN(PFNGLGETUNIFORMLOCATIONPROC,glGetUniformLocation)
    GPU_FN(PFNGLUNIFORM1IPROC,glUniform1i)
    GPU_FN(PFNGLUNIFORM1FPROC,glUniform1f)
    GPU_FN(PFNGLGENBUFFERSPROC,glGenBuffers)
    GPU_FN(PFNGLBINDBUFFERPROC,glBindBuffer)
    GPU_FN(PFNGLBUFFERDATAPROC,glBufferData)
    GPU_FN(PFNGLBINDBUFFERBASEPROC,glBindBufferBase)
    GPU_FN(PFNGLGETBUFFERSUBDATAPROC,glGetBufferSubData)
    GPU_FN(PFNGLDELETEBUFFERSPROC,glDeleteBuffers)
    GPU_FN(PFNGLDISPATCHCOMPUTEPROC,glDispatchCompute)
    GPU_FN(PFNGLMEMORYBARRIERPROC,glMemoryBarrier)
    GPU_FN(PFNGLGENVERTEXARRAYSPROC,glGenVertexArrays)
    GPU_FN(PFNGLBINDVERTEXARRAYPROC,glBindVertexArray)
    GPU_FN(PFNGLDELETEVERTEXARRAYSPROC,glDeleteVertexArrays)
    GPU_FN(PFNGLCOPYBUFFERSUBDATAPROC,glCopyBufferSubData)
    GPU_FN(PFNGLACTIVETEXTUREPROC,glActiveTexture)
    GPU_FN(PFNGLTEXIMAGE3DPROC,glTexImage3D)
    GPU_FN(PFNGLGENQUERIESPROC,glGenQueries)
    GPU_FN(PFNGLBEGINQUERYPROC,glBeginQuery)
    GPU_FN(PFNGLENDQUERYPROC,glEndQuery)
    GPU_FN(PFNGLGETQUERYOBJECTUI64VPROC,glGetQueryObjectui64v)
    GPU_FN(PFNGLDELETEQUERIESPROC,glDeleteQueries)
    #undef GPU_FN
    template<class T> void load(T& ptr,const char* name){
        PROC raw=wglGetProcAddress(name);auto address=reinterpret_cast<intptr_t>(raw);
        if(address==0||address==1||address==2||address==3||address==-1)throw std::runtime_error(std::string("Missing OpenGL function: ")+name);
        static_assert(sizeof(ptr)==sizeof(raw));std::memcpy(&ptr,&raw,sizeof(ptr));
    }
    explicit Context(HWND viewport=nullptr){
        WNDCLASSA wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=DefWindowProcA;wc.hInstance=GetModuleHandle(nullptr);wc.lpszClassName="BlackholeComputeHidden";
        RegisterClassA(&wc);
        own_window=viewport==nullptr;
        window=viewport?viewport:CreateWindowA(wc.lpszClassName,"Blackhole compute",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
        if(!window)throw std::runtime_error("Cannot create hidden WGL window");
        dc=GetDC(window);
        PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof(pfd);pfd.nVersion=1;pfd.dwFlags=PFD_SUPPORT_OPENGL|PFD_DRAW_TO_WINDOW|PFD_DOUBLEBUFFER;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=24;
        int pf=ChoosePixelFormat(dc,&pfd);if(!pf||!SetPixelFormat(dc,pf,&pfd))throw std::runtime_error("WGL pixel format failed");
        HGLRC bootstrap=wglCreateContext(dc);if(!bootstrap||!wglMakeCurrent(dc,bootstrap))throw std::runtime_error("WGL bootstrap failed");
        using Create=HGLRC(WINAPI*)(HDC,HGLRC,const int*);Create create=nullptr;load(create,"wglCreateContextAttribsARB");
        const int attributes[]={0x2091,4,0x2092,3,0x9126,1,0};rc=create(dc,nullptr,attributes);
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(bootstrap);
        if(!rc||!wglMakeCurrent(dc,rc))throw std::runtime_error("OpenGL 4.3 core context failed");
        renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        std::cout<<"GPU compute: "<<renderer<<" / "<<glGetString(GL_VERSION)<<std::endl;
        #define LOAD(NAME) load(NAME,#NAME)
        LOAD(glCreateShader);LOAD(glShaderSource);LOAD(glCompileShader);LOAD(glGetShaderiv);LOAD(glGetShaderInfoLog);
        LOAD(glCreateProgram);LOAD(glAttachShader);LOAD(glLinkProgram);LOAD(glGetProgramiv);LOAD(glGetProgramInfoLog);LOAD(glDeleteShader);LOAD(glDeleteProgram);LOAD(glUseProgram);
        LOAD(glGetUniformLocation);LOAD(glUniform1i);LOAD(glUniform1f);LOAD(glGenBuffers);LOAD(glBindBuffer);LOAD(glBufferData);LOAD(glBindBufferBase);LOAD(glGetBufferSubData);LOAD(glDeleteBuffers);LOAD(glDispatchCompute);LOAD(glMemoryBarrier);
        LOAD(glGenVertexArrays);LOAD(glBindVertexArray);LOAD(glDeleteVertexArrays);
        LOAD(glCopyBufferSubData);LOAD(glActiveTexture);LOAD(glTexImage3D);LOAD(glGenQueries);LOAD(glBeginQuery);LOAD(glEndQuery);LOAD(glGetQueryObjectui64v);LOAD(glDeleteQueries);
        #undef LOAD
    }
    ~Context(){if(volumeTexture)glDeleteTextures(1,&volumeTexture);if(flowTexture)glDeleteTextures(1,&flowTexture);if(orbitTexture)glDeleteTextures(1,&orbitTexture);if(endpointTexture)glDeleteTextures(1,&endpointTexture);if(blackbodyTexture)glDeleteTextures(1,&blackbodyTexture);if(skyTexture)glDeleteTextures(1,&skyTexture);for(GLuint b:buffers)glDeleteBuffers(1,&b);for(GLuint p:programs)glDeleteProgram(p);wglMakeCurrent(nullptr,nullptr);if(rc)wglDeleteContext(rc);if(dc)ReleaseDC(window,dc);if(own_window&&window)DestroyWindow(window);}
    void sky(GLuint p,const std::string& directory,uint64_t seed=42){
        std::string sourceFile=skyFile.empty()?background::asset(directory):skyFile;
        if(skyTexture&&(skySeed!=seed||skyDirectory!=sourceFile||loadedProcedural!=skyProcedural)){glDeleteTextures(1,&skyTexture);skyTexture=0;}
        if(!skyTexture){background::Sky source(sourceFile,seed,skyProcedural);GLint maxSize=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
            if(source.levels[0].w>maxSize||source.levels[0].h>maxSize)throw std::runtime_error("Sky exceeds GL_MAX_TEXTURE_SIZE; use --sky-texture with a smaller asset");
            glGenTextures(1,&skyTexture);glBindTexture(GL_TEXTURE_2D,skyTexture);
            for(size_t l=0;l<source.levels.size();++l){const Image& a=source.levels[l];std::vector<float> pixels(a.p.size()*3);
                for(size_t i=0;i<a.p.size();++i)for(int k=0;k<3;++k)pixels[i*3+k]=float(a.p[i][k]);
                glTexImage2D(GL_TEXTURE_2D,int(l),GL_RGB32F,a.w,a.h,0,GL_RGB,GL_FLOAT,pixels.data());}
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Sky texture upload failed");
            skySeed=seed;skyDirectory=sourceFile;loadedProcedural=skyProcedural;
        }
        glBindTexture(GL_TEXTURE_2D,skyTexture);integer(p,"skyMap",0);integer(p,"useSkyMap",1);
    }
    void photosphere(const std::vector<float>& field,int size,float extent,float heightBound){
        if(size<16||field.size()!=size_t(size)*size*4||extent<=0||heightBound<=0)throw std::runtime_error("Invalid generated photosphere dimensions");
        for(size_t i=0;i<field.size();i+=4)if(!std::isfinite(field[i+2])||field[i+2]<0||field[i+2]>heightBound)throw std::runtime_error("Invalid generated height");
        glActiveTexture(GL_TEXTURE0+4);if(!flowTexture)glGenTextures(1,&flowTexture);glBindTexture(GL_TEXTURE_2D,flowTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,size,size,0,GL_RGBA,GL_FLOAT,field.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        generatedSurface=true;generatedSurfaceBound=heightBound;flowExtent=extent;flowKind=2;flowLoaded.clear();glActiveTexture(GL_TEXTURE0);
    }
    void thermal(GLuint p,const disk::Parameters& parameters){
        real(p,"generatedSurfaceBound",0);
        integer(p,"volumeMap",5);
        integer(p,"useFlow",parameters.flow_file.empty()?0:1);
        if(!parameters.flow_file.empty()){
            glActiveTexture(GL_TEXTURE0+4);
            if(flowLoaded!=parameters.flow_file){std::ifstream input(parameters.flow_file,std::ios::binary);char magic[4]{};uint32_t w=0,h=0;float extent=0;
                input.read(magic,4);
                std::string format(magic,4);
                if(format=="VOL1"||format=="VOL2"||format=="VOL3"){
                    uint32_t nz=0;input.read(reinterpret_cast<char*>(&w),4);input.read(reinterpret_cast<char*>(&h),4);input.read(reinterpret_cast<char*>(&nz),4);input.read(reinterpret_cast<char*>(volumeBounds.data()),16);
                    volumeStretch=0;if(format!="VOL1")input.read(reinterpret_cast<char*>(&volumeStretch),4);
                    volumeChannels=format=="VOL3"?3:2;
                    size_t count=size_t(w)*h*nz;GLint limit=0;glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE,&limit);
                    if(!input||w<8||h<8||nz<8||w>2048||h>512||nz>512||w>uint32_t(limit)||h>uint32_t(limit)||nz>uint32_t(limit)||count>32*1024*1024)throw std::runtime_error("Invalid volume dimensions");
                    for(float v:volumeBounds)if(!std::isfinite(v))throw std::runtime_error("Non-finite volume bounds");
                    if(volumeBounds[0]<2||volumeBounds[1]<=volumeBounds[0]||volumeBounds[2]>=0||volumeBounds[3]<=0)throw std::runtime_error("Invalid volume bounds");
                    if(!std::isfinite(volumeStretch)||volumeStretch<0||volumeStretch>8)throw std::runtime_error("Invalid volume coordinate stretch");
                    std::vector<uint16_t> data(count*volumeChannels);input.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size()*2));if(!input)throw std::runtime_error("Truncated volume field");
                    for(size_t i=0;i<data.size();++i)if((data[i]&0x8000u)||(data[i]&0x7c00u)==0x7c00u||(i%volumeChannels==1&&data[i]==0))throw std::runtime_error("Invalid volume density/emission");
                    glActiveTexture(GL_TEXTURE0+5);if(!volumeTexture)glGenTextures(1,&volumeTexture);glBindTexture(GL_TEXTURE_3D,volumeTexture);
                    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
                    glTexImage3D(GL_TEXTURE_3D,0,volumeChannels==3?GL_RGB16F:GL_RG16F,w,h,nz,0,volumeChannels==3?GL_RGB:GL_RG,GL_HALF_FLOAT,data.data());
                    glPixelStorei(GL_UNPACK_ALIGNMENT,4);
                    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
                    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Volume texture upload failed");
                    flowKind=3;flowExtent=volumeBounds[1];
                }else{
                input.read(reinterpret_cast<char*>(&w),4);input.read(reinterpret_cast<char*>(&h),4);input.read(reinterpret_cast<char*>(&extent),4);
                if(!input||(format!="FLW1"&&format!="PHS1")||w<16||h<16||w>2048||h>2048||!std::isfinite(extent)||extent<=0)throw std::runtime_error("Invalid fluid field: "+parameters.flow_file);
                std::vector<float> data(size_t(w)*h*4);input.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size()*4));
                if(!input)throw std::runtime_error("Truncated fluid field");
                for(float v:data)if(!std::isfinite(v))throw std::runtime_error("Non-finite fluid field");
                if(format=="PHS1")for(size_t i=0;i<data.size();i+=4)if(data[i]<=0||data[i+1]<=0||data[i+2]<0||data[i+2]>.2f*extent)throw std::runtime_error("Invalid photosphere density/emission/height");
                if(!flowTexture){glGenTextures(1,&flowTexture);}glBindTexture(GL_TEXTURE_2D,flowTexture);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,w,h,0,GL_RGBA,GL_FLOAT,data.data());
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                flowExtent=extent;flowKind=format=="PHS1"?2:1;}
                flowLoaded=parameters.flow_file;
            }else if(flowKind==3){glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_3D,volumeTexture);}else glBindTexture(GL_TEXTURE_2D,flowTexture);
            real(p,"volumeInner",volumeBounds[0]);real(p,"volumeOuter",volumeBounds[1]);real(p,"volumeBottom",volumeBounds[2]);real(p,"volumeTop",volumeBounds[3]);
            real(p,"volumeStretch",volumeStretch);
            integer(p,"volumeHasDepth",volumeChannels==3);
            integer(p,"useFlow",flowKind);integer(p,"flowMap",4);real(p,"flowExtent",flowExtent);glActiveTexture(GL_TEXTURE0);
        }
        if(generatedSurface&&parameters.flow_file.empty()){
            glActiveTexture(GL_TEXTURE0+4);glBindTexture(GL_TEXTURE_2D,flowTexture);integer(p,"useFlow",2);integer(p,"flowMap",4);
            real(p,"flowExtent",flowExtent);real(p,"generatedSurfaceBound",generatedSurfaceBound);glActiveTexture(GL_TEXTURE0);
        }
        integer(p,"eruptionMode",parameters.eruption);
        integer(p,"animationEnabled",parameters.animate);real(p,"diskTime",parameters.time);real(p,"animationSpeed",parameters.speed);real(p,"activity",parameters.activity);integer(p,"diskModel",parameters.model);integer(p,"diskTexture",parameters.texture);real(p,"diskTemperature",parameters.peak_temperature);real(p,"diskTau",parameters.normal_tau);
        integer(p,"blackbodyMap",1);if(parameters.model==0)return;
        glActiveTexture(GL_TEXTURE1);
        if(!blackbodyTexture){const auto& source=disk::spectrum();std::vector<float> pixels;pixels.reserve(source.table.size()*3);
            for(V c:source.table)for(int k=0;k<3;++k)pixels.push_back(float(c[k]));
            glGenTextures(1,&blackbodyTexture);glBindTexture(GL_TEXTURE_1D,blackbodyTexture);glTexImage1D(GL_TEXTURE_1D,0,GL_RGB32F,disk::Spectrum::size,0,GL_RGB,GL_FLOAT,pixels.data());
            glTexParameteri(GL_TEXTURE_1D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_1D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_1D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        }else glBindTexture(GL_TEXTURE_1D,blackbodyTexture);
        integer(p,"blackbodyMap",1);glActiveTexture(GL_TEXTURE0);
    }
    void transferTable(GLuint p,double radius,bool thin){integer(p,"orbitMap",2);integer(p,"endpointMap",3);integer(p,"useTransfer",transferEnabled&&thin);
        if(!transferEnabled||!thin)return;
        if(transferRadius!=radius){auto start=std::chrono::steady_clock::now();transfer::Table table(radius);
            if(!orbitTexture)glGenTextures(1,&orbitTexture);
            if(!endpointTexture)glGenTextures(1,&endpointTexture);
            glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,orbitTexture);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,transfer::Table::phases,transfer::Table::angles,0,GL_RGBA,GL_FLOAT,table.orbit.data());
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_1D,endpointTexture);glTexImage1D(GL_TEXTURE_1D,0,GL_RGBA32F,transfer::Table::angles,0,GL_RGBA,GL_FLOAT,table.endpoints.data());
            glTexParameteri(GL_TEXTURE_1D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_1D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);transferRadius=radius;
            transfer_prepare_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        }
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,orbitTexture);glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_1D,endpointTexture);glActiveTexture(GL_TEXTURE0);
    }
    GLuint program(const std::string& path){bool specialized=referenceKernel&&std::filesystem::path(path).filename()=="blackhole.comp";std::string key=path+(specialized?"#reference":"");auto existing=programCache.find(key);if(existing!=programCache.end()){glUseProgram(existing->second);return existing->second;}
        std::ifstream f(path);if(!f)throw std::runtime_error("Cannot read compute shader "+path);
        std::string source((std::istreambuf_iterator<char>(f)),{});if(specialized)source.insert(source.find('\n')+1,"#define REFERENCE_KERNEL 1\n");const char* text=source.c_str();GLuint sh=glCreateShader(GL_COMPUTE_SHADER);
        glShaderSource(sh,1,&text,nullptr);glCompileShader(sh);GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[16000];glGetShaderInfoLog(sh,sizeof(log),nullptr,log);throw std::runtime_error(std::string("Compute compile: ")+log);}
        GLuint p=glCreateProgram();glAttachShader(p,sh);glLinkProgram(p);glDeleteShader(sh);glGetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok){char log[16000];glGetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(std::string("Compute link: ")+log);}
        programs.push_back(p);programCache[key]=p;glUseProgram(p);integer(p,"skyMap",0);integer(p,"blackbodyMap",1);integer(p,"orbitMap",2);integer(p,"endpointMap",3);return p;
    }
    void integer(GLuint p,const char* n,int value){glUniform1i(glGetUniformLocation(p,n),value);}
    void real(GLuint p,const char* n,double value){glUniform1f(glGetUniformLocation(p,n),float(value));}
    GLuint buffer(int binding,size_t bytes,const void* data=nullptr){
        GLint limit=0;glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&limit);
        if(bytes>size_t(limit))throw std::runtime_error("GPU SSBO size exceeds driver limit; reduce resolution");
        GLuint b;glGenBuffers(1,&b);buffers.push_back(b);glBindBuffer(GL_SHADER_STORAGE_BUFFER,b);glBufferData(GL_SHADER_STORAGE_BUFFER,GLsizeiptr(std::max(size_t(16),bytes)),data,GL_DYNAMIC_DRAW);glBindBufferBase(GL_SHADER_STORAGE_BUFFER,binding,b);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GPU allocation failed; reduce environment/image dimensions");
        return b;
    }
    Image read(GLuint output,int w,int h,bool normalize=false){
        auto begin=std::chrono::steady_clock::now();
        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT);glFinish();std::vector<float> values(size_t(w)*h*4);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER,output);glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,GLsizeiptr(values.size()*sizeof(float)),values.data());
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GPU buffer readback failed");
        Image image(w,h);if(normalize&&!adaptiveBudgets.empty()){if(adaptiveBudgets.size()!=image.p.size())throw std::runtime_error("Adaptive budget dimensions changed");for(size_t i=0;i<image.p.size();++i)if(uint32_t(values[i*4+3])!=adaptiveBudgets[i])throw std::runtime_error("GPU sample counts disagree with allocated budget");}
        for(size_t i=0;i<image.p.size();++i)image.p[i]=V(values[i*4],values[i*4+1],values[i*4+2])/(normalize?std::max(1.f,values[i*4+3]):1.f);
        readback_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();return image;
    }
    void dispatch(GLuint program,int w,int h,int samples,int batch=0){
        if(batch==0)batch=sampleBatch;
        auto begin=std::chrono::steady_clock::now();GLuint query;glGenQueries(1,&query);glBeginQuery(GL_TIME_ELAPSED,query);
        integer(program,"width",w);integer(program,"height",h);
        // Small row/sample batches keep individual dispatches well below Windows TDR.
        for(int s=0;s<samples;s+=batch){integer(program,"sampleStart",s);integer(program,"sampleCount",std::min(batch,samples-s));
            for(int y=0;y<h;y+=dispatchRows){integer(program,"rowOffset",y);glDispatchCompute(GLuint((w+7)/8),GLuint((std::min(dispatchRows,h-y)+7)/8),1);}
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            if(synchronous)glFinish();
        }
        glEndQuery(GL_TIME_ELAPSED);GLuint64 nanoseconds=0;glGetQueryObjectui64v(query,GL_QUERY_RESULT,&nanoseconds);glDeleteQueries(1,&query);
        gpu_seconds=double(nanoseconds)*1.e-9;submit_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    }
};
struct Camera {double inclination=8,roll=24,fov=34,azimuth=0,yaw=0,pitch=0,distance=18;};
inline Image blackhole(Context& gl,const std::string& directory,int w,int h,int spp,uint64_t seed,Camera camera,bool panorama,bool cinematic,double step,double disk,double stars,int filtering=1,disk::Parameters material={}){
    if(material.eruption)cinematic=false;
    if(!material.flow_file.empty())cinematic=true;
    auto begin=std::chrono::steady_clock::now();
    GLuint p=gl.program(directory+"/blackhole.comp");if(!gl.heroBuffer||size_t(gl.heroWidth)*gl.heroHeight<size_t(w)*h){gl.heroBuffer=gl.buffer(0,size_t(w)*h*4*sizeof(float));gl.heroWidth=w;gl.heroHeight=h;}GLuint result=gl.heroBuffer;gl.glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,result);
    gl.integer(p,"samplerMode",gl.sampler);gl.integer(p,"seed",int(seed));gl.integer(p,"panorama",panorama);gl.integer(p,"cinematic",cinematic);
    gl.real(p,"inclination",camera.inclination*PI/180);gl.real(p,"roll",camera.roll*PI/180);gl.real(p,"fov",camera.fov*PI/180);
    gl.real(p,"azimuth",camera.azimuth*PI/180);gl.real(p,"lookYaw",camera.yaw*PI/180);gl.real(p,"lookPitch",camera.pitch*PI/180);
    gl.real(p,"stepScale",step);gl.real(p,"diskGain",disk);gl.real(p,"starGain",stars);
    gl.real(p,"observerDistance",camera.distance);
    gl.real(p,"diskShutter",gl.diskShutter);
    gl.sky(p,directory,seed);gl.integer(p,"filterMode",filtering);gl.thermal(p,material);gl.transferTable(p,camera.distance,cinematic&&material.model==1);
    gl.real(p,"coronaStrength",gl.coronaStrength);if(gl.referenceCorona)gl.integer(p,"useFlow",0);
    gl.real(p,"referenceRadialExponent",gl.referenceRadialExponent);
    gl.real(p,"diskInner",material.inner);gl.real(p,"diskOuter",material.outer);gl.real(p,"diskThickness",material.thickness);
    gl.setup_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    gl.adaptiveBudgets.clear();gl.actual_samples=0;gl.adaptive_prepare_seconds=0;double pilotGPU=0,pilotSubmit=0;gl.integer(p,"adaptiveEnabled",0);gl.integer(p,"pilotMode",0);gl.integer(p,"sampleStream",0);
    if(gl.adaptiveMin>0&&gl.adaptiveMin<spp){auto preparation=std::chrono::steady_clock::now();int pilot=4;GLuint moment=gl.buffer(7,size_t(w)*h*16);
        gl.integer(p,"pilotMode",1);gl.integer(p,"sampleStream",1);gl.dispatch(p,w,h,pilot);pilotGPU=gl.gpu_seconds;pilotSubmit=gl.submit_seconds;
        Image mean=gl.read(result,w,h,true),squares=gl.read(moment,w,h);std::vector<uint32_t> budget(size_t(w)*h),dilated(budget.size());
        #pragma omp parallel for
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){size_t i=size_t(y)*w+x;V variance=maxv(squares.p[i]/pilot-mean.p[i]*mean.p[i],V())*(double(pilot)/(pilot-1));double level=lum(mean.p[i]);
            double edge=0;for(int k=0;k<4;++k){int xx=std::clamp(x+(k==0?1:(k==1?-1:0)),0,w-1),yy=std::clamp(y+(k==2?1:(k==3?-1:0)),0,h-1);edge=std::max(edge,std::abs(level-lum(mean.at(xx,yy))));}
            double score=clamp(std::max(std::sqrt(std::max(0.,lum(variance))),edge)/std::max(.03,level));int n=gl.adaptiveMin+int(std::ceil((spp-gl.adaptiveMin)*score));budget[i]=std::min(spp,(n+3)/4*4);}
        uint64_t total=0;
        #pragma omp parallel for reduction(+:total)
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){uint32_t n=0;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)n=std::max(n,budget[size_t(std::clamp(y+j,0,h-1))*w+std::clamp(x+i,0,w-1)]);dilated[size_t(y)*w+x]=n;total+=n;}gl.actual_samples=total;
        gl.buffer(6,dilated.size()*4,dilated.data());gl.adaptiveBudgets=std::move(dilated);gl.integer(p,"pilotMode",0);gl.integer(p,"sampleStream",0);gl.integer(p,"adaptiveEnabled",1);
        gl.adaptive_prepare_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-preparation).count();
    }else gl.actual_samples=uint64_t(w)*h*spp;
    gl.dispatch(p,w,h,spp);gl.gpu_seconds+=pilotGPU;gl.submit_seconds+=pilotSubmit;return gl.read(result,w,h,true);
}
inline Image pathtrace(Context& gl,const std::string& directory,int w,int h,int spp,uint64_t seed,const pt::Scene& scene,const pt::Environment& environment,double fov=54,bool transparent=false,bool mask=false,double lightScale=1){
    size_t bufferMark=gl.buffers.size();
    GLuint p=gl.program(directory+"/pathtrace.comp");GLuint result=gl.buffer(0,size_t(w)*h*4*sizeof(float));
    std::vector<float> triangles,nodes,materials,env,cdf;
    auto vec=[](std::vector<float>& out,V p,double w){out.insert(out.end(),{float(p.x),float(p.y),float(p.z),float(w)});};
    for(int i:scene.order){const auto& t=scene.triangles[i];vec(triangles,t.a,t.material);vec(triangles,t.b,0);vec(triangles,t.c,0);vec(triangles,t.n,0);}
    for(const auto& n:scene.nodes){vec(nodes,n.bounds.lo,n.left);vec(nodes,n.bounds.hi,n.right);vec(nodes,V(n.start,n.count,0),0);}
    for(const auto& m:scene.materials){vec(materials,m.color,m.roughness);vec(materials,m.emission,m.metallic);vec(materials,V(m.glass,m.textured,0),0);}
    for(V c:environment.image.p)vec(env,c,0);
    for(double v:environment.cdf)cdf.push_back(float(v/environment.total));
    gl.buffer(1,triangles.size()*4,triangles.empty()?nullptr:triangles.data());
    gl.buffer(2,nodes.size()*4,nodes.empty()?nullptr:nodes.data());
    gl.buffer(3,materials.size()*4,materials.empty()?nullptr:materials.data());
    gl.buffer(4,env.size()*4,env.data());gl.buffer(5,cdf.size()*4,cdf.data());
    gl.integer(p,"bvhMode",gl.bvhMode);gl.integer(p,"seed",int(seed));gl.integer(p,"nodeCount",int(scene.nodes.size()));
    gl.integer(p,"envWidth",environment.image.w);gl.integer(p,"envHeight",environment.image.h);
    gl.real(p,"pitch",environment.pitch);
    gl.real(p,"cameraFov",fov);gl.real(p,"practicalLightScale",lightScale);gl.integer(p,"transparentBackground",transparent);gl.integer(p,"primaryMaskOnly",mask);
    gl.dispatch(p,w,h,spp,4);Image sum=gl.read(result,w,h);for(V& c:sum.p)c=c/double(spp);
    gl.glDeleteBuffers(GLsizei(gl.buffers.size()-bufferMark),gl.buffers.data()+bufferMark);gl.buffers.resize(bufferMark);return sum;
}
}
#endif

