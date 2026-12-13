#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
using namespace Gdiplus;
using namespace std;
namespace fs=std::filesystem;
const fs::path source="artifacts/pc-feeding-20261204-9d03ef14";
void require(bool ok) { if (!ok) throw runtime_error("Invalid input or output"); }
void draw(Graphics& g, Bitmap& b, Rect target, int col=0, int row=0, int nx=1,int ny=1) {
    const int w=b.GetWidth()/nx,h=b.GetHeight()/ny;
    require(w>0 && h>0);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    ImageAttributes attr;
    attr.SetWrapMode(WrapModeTileFlipXY);
    require(g.DrawImage(&b,target,col*w,row*h,w,h,UnitPixel,&attr)==Ok);
}
int channel(float x,int levels,float noise) {
    return clamp(int(x*levels/255.f+noise),0,levels);
}
void emit(FILE* file,const char* name,Bitmap& b,int scene,bool alpha=false) {
    fprintf(file,"inline constexpr unsigned %sW=%u,%sH=%u;\n",name,b.GetWidth(),name,b.GetHeight());
    fprintf(file,"alignas(4) inline constexpr uint16_t %s[]={\n",name);
    vector<int> opacity;
    unsigned seed=48819;
    for(unsigned y=0;y<b.GetHeight();++y) {
        for(unsigned x=0;x<b.GetWidth();++x) {
            Color c;
            require(b.GetPixel(x,y,&c)==Ok);
            float r=c.GetR(),g=c.GetG(),v=c.GetB();
            float u=x/239.f,t=y/239.f;
            if (scene==0) {
                float shaft=exp(-pow((u-.24f-.29f*t)/.19f,2.f))+.37f*exp(-pow((u-.53f-.28f*t)/.045f,2.f));
                float light=(.55f+shaft)*exp(-2.8f*t);
                float base=clamp((t-.59f)*3.5f,0.f,1.f);
                float edge=clamp((abs(u-.5f)-.28f)*4.6f,0.f,1.f);
                float factor=.09f+.34f*base+.21f*edge;
                r=r*factor+3+light*6; g=g*factor+13+light*46; v=v*factor+20+light*48;
            }
            if(scene==1) { r*=.65f; g=g*.76f+6; v=v*.81f+8; }
            seed=seed*1664525u+1013904223u;
            float dither=alpha?.5f:float(seed>>24)/256;
            unsigned rgb=(channel(r,31,dither)<<11)|(channel(g,63,dither)<<5)|channel(v,31,dither);
            fprintf(file,"%u,",rgb);
            if(alpha) opacity.push_back((c.GetA()+8)/17);
        }
        fprintf(file,"\n");
    }
    fprintf(file,"};\n");
    if(alpha) {
        fprintf(file,"inline constexpr uint8_t %sA[]={\n",name);
        for(size_t i=0;i<opacity.size();++i) fprintf(file,"%d,%s",opacity[i],i%80==79?"\n":"");
        fprintf(file,"};\n");
    }
}
void pack(FILE* file) {
    fprintf(file,"#pragma once\n#include <cstdint>\nnamespace cyberfish::tour::art {\n");
    const char* names[]={"lagoon","forest","reef","pacific","bottom","moon"};
    const fs::path files[]={"assets/backgrounds/aquascape.png","assets/backgrounds/aquascape.png",
        source/"plates/reef_tropical.bmp",source/"plates/open_pacific.bmp",
        source/"plates/benthic_indopacific.bmp","assets/habitats/ocean.png"};
    for(int i=0;i<6;++i) {
        Bitmap b(files[i].c_str()), dest(240,240,PixelFormat32bppARGB);
        { Graphics g(&dest); draw(g,b,{0,0,240,240}); }
        emit(file,names[i],dest,i);
    }
    struct Item { const char* name; int width; bool plant; };
    for (auto item:{Item{"clownfish",38,false},Item{"anemone",62,false},Item{"chromis",17,false},
                    Item{"sardine",17,false},Item{"manta",94,false},Item{"hermit",58,false},
                    Item{"sea_star",50,false},Item{"fern",55,true},Item{"ribbon",40,true},Item{"broadleaf",49,true}}) {
        auto path=item.plant ? fs::path("assets/plants")/(string(item.name)+".png") :
                               source/"atlases"/(string(item.name)+"-side.png");
        Bitmap b(path.c_str());
        require(b.GetWidth() && b.GetHeight());
        int count=item.plant ? 1:24;
        int h=max(2,int(round(item.width*double(b.GetHeight())/b.GetWidth()*(item.plant ? 1.:1.5))));
        Bitmap dest(item.width,h*count,PixelFormat32bppARGB);
        { Graphics g(&dest);
          for(int n=0;n<count;++n)
              draw(g,b,{0,n*h,item.width,h},n%6,n/6,item.plant?1:6,item.plant?1:4); }
        printf("%s %dx%d x %d\n",item.name,item.width,h,count);
        emit(file,item.name,dest,-1,true);
    }
    fprintf(file,"}\n");
}
int main(int argc,char** argv) {
    GdiplusStartupInput in;
    ULONG_PTR token;
    require(GdiplusStartup(&token,&in,nullptr)==Ok);
    if(argc==1) fs::create_directories("build/prism-tour-assets");
    auto out=fopen(argc==2?argv[1]:"build/prism-tour-assets/tour_data.hpp","wb");
    require(out);
    pack(out);
    require(fclose(out)==0);
    GdiplusShutdown(token);
}
