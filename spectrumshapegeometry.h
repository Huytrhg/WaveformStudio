#ifndef WFS_SPECTRUM_SHAPE_GEOMETRY_H
#define WFS_SPECTRUM_SHAPE_GEOMETRY_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numeric>
namespace WfsSpectrumShapes {
constexpr int MaxColumns=128,MaxShapesPerColumn=6;
constexpr double TimelineReferenceWidth=1920.0;
enum class Role { BarHalo,Bar,Peak,ParticleHalo,Stem,Dot };
struct Stage {double x=0,y=0,width=0,height=0;};
struct Settings {
    int mode=0,positionX=50,positionY=78,scale=72,columns=64,height=100,thickness=75;
    int particleSize=35,glow=0,glowRadius=50,glowIntensity=100;
    bool peakHold=false;
    double referenceWidth=0; // Zero retains the legacy pixel units.
};
struct Shape {
    double x,y,width,height,radius;
    int band;
    Role role;
    double level,alphaOverride; // Negative alpha means keep the band color's alpha.
};
inline double sample(const float *values,int size,double index){
    if(!values || size<=0)return 0;
    const int lo=std::clamp(int(index),0,size-1),hi=std::min(lo+1,size-1);
    return std::clamp(double(values[lo])*(1-(index-lo))+double(values[hi])*(index-lo),0.0,1.0);
}
inline std::uint32_t particleHash(std::uint32_t x){
    x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;x^=x>>16;return x;
}
inline const std::array<int,MaxColumns> &particleOrder(int count){
    // Only the FFT levels change per frame. Cache the stable permutation
    // per thread; Preview and Export cannot race on it.
    static thread_local int cachedCount=0;
    static thread_local std::array<int,MaxColumns> order{};
    count=std::clamp(count,8,MaxColumns);
    if(cachedCount!=count){
        std::iota(order.begin(),order.begin()+count,0);
        std::sort(order.begin(),order.begin()+count,[](int a,int b){
            return particleHash(std::uint32_t(a)+0x9e3779b9U)<particleHash(std::uint32_t(b)+0x9e3779b9U);
        });
        cachedCount=count;
    }
    return order;
}
template<class Emit>
void forEach(const Stage &stage,const Settings &s,const float *bands,int bandCount,
             const float *peaks,int peakCount,Emit &&appendShape){
    if((s.mode!=0 && s.mode!=4) || !bands || bandCount<=0 || stage.width<2 || stage.height<2)return;
    const int count=std::clamp(s.columns,8,MaxColumns);
    const double unit=s.referenceWidth>0?stage.width/s.referenceWidth:1.0;
    const double cx=stage.x+stage.width*s.positionX/100.0,cy=stage.y+stage.height*s.positionY/100.0;
    const double maxW=stage.width*s.scale/100.0,maxH=stage.height*0.42*(s.scale/72.0)*(s.height/100.0);
    const double cell=maxW/count,start=cx-maxW/2;
    const double strength=s.glow/100.0*s.glowIntensity/100.0;
    std::array<double,MaxColumns> levels{};
    for(int i=0;i<count;++i)levels[i]=sample(bands,bandCount,double(i)*(bandCount-1)/(count-1));
    if(s.mode==4){
        std::sort(levels.begin(),levels.begin()+count,std::greater<double>());
        std::array<double,MaxColumns> shuffled{};
        const auto &order=particleOrder(count);
        for(int i=0;i<count;++i)shuffled[order[i]]=levels[i];
        levels=shuffled;
    }
    const double barWidth=std::max(0.6*unit,cell*s.thickness/100.0);
    const double stemWidth=std::clamp(stage.width*0.0011*s.thickness/75.0,0.75*unit,3.0*unit);
    const double minDot=std::clamp(stemWidth*1.55,1.8*unit,5.0*unit);
    const double sizeScale=0.35+1.65*std::clamp(s.particleSize,1,100)/100.0;
    for(int i=0;i<count;++i){
        const double v=levels[i],x=start+(i+0.5)*cell,h=std::max(unit,v*maxH),y=cy-h;
        const auto rect=[&](double left,double top,double w,double ht,double radius,Role role,double alpha=-1.0){
            appendShape(Shape{left,top,w,ht,std::clamp(radius,0.0,std::min(w,ht)*0.5),i,role,v,alpha});
        };
        if(s.mode==4){
            const double dot=minDot*sizeScale*(1.0+0.85*v),r=stemWidth*0.5;
            if(strength>0){
                const double halo=dot+(1.0+8.0*s.glowRadius/100.0)*unit*0.65;
                rect(x-halo,y-halo,2*halo,2*halo,halo,Role::ParticleHalo,std::clamp(strength*(0.10+0.10*v),0.0,1.0));
            }
            rect(x-r,y-r,stemWidth,h+stemWidth,r,Role::Stem);
            rect(x-dot,y-dot,2*dot,2*dot,dot,Role::Dot);
        }else{
            const double left=x-barWidth/2;
            if(strength>0){
                constexpr double radii[]={1.0,0.72,0.46,0.22},alphas[]={0.045,0.085,0.16,0.30};
                const double spread=(1.0+12.0*s.glowRadius/100.0)*unit;
                for(int layer=0;layer<4;++layer){
                    const double r=spread*radii[layer];
                    const double alpha=std::clamp(std::round(255*strength*alphas[layer]),0.0,90.0)/255.0;
                    rect(left-r,y-r,barWidth+2*r,h+2*r,3*unit,Role::BarHalo,alpha);
                }
            }
            rect(left,y,barWidth,h,2.5*unit,Role::Bar);
            if(s.peakHold && peaks && peakCount>0){
                const double peak=sample(peaks,peakCount,double(i)*(peakCount-1)/(count-1));
                rect(left,cy-std::max(unit,peak*maxH)-3*unit,barWidth,1.6*unit,0,Role::Peak);
            }
        }
    }
}

// OPT-5.2a: exact Bars geometry, with one bounded layout per consumer.
// The original forEach() above stays the independent reference used by
// Preview, other Spectrum modes and pixel/geometry regression tests.
class CachedBarsLayout {
public:
    // Returns true for a hit. Call with a nonempty band array, valid stage
    // and mode 0. Peak count may be zero. No FFT level is cached.
    bool prepare(const Stage &stage,const Settings &s,int bandCount,int peakCount){
        const int count=std::clamp(s.columns,8,MaxColumns);
        const int peaks=s.peakHold?peakCount:0;
        if(valid_ && stage.x==stage_.x && stage.y==stage_.y &&
           stage.width==stage_.width && stage.height==stage_.height &&
           s.positionX==settings_.positionX && s.positionY==settings_.positionY &&
           s.scale==settings_.scale && count==count_ && s.height==settings_.height &&
           s.thickness==settings_.thickness && s.glow==settings_.glow &&
           s.glowRadius==settings_.glowRadius && s.glowIntensity==settings_.glowIntensity &&
           s.referenceWidth==settings_.referenceWidth && s.peakHold==settings_.peakHold &&
           bandCount==bandCount_ && peaks==peakCount_)return true;
        valid_=true;stage_=stage;settings_=s;count_=count;bandCount_=bandCount;peakCount_=peaks;
        unit_=s.referenceWidth>0?stage.width/s.referenceWidth:1.0;
        const double cx=stage.x+stage.width*s.positionX/100.0;
        cy_=stage.y+stage.height*s.positionY/100.0;
        const double maxW=stage.width*s.scale/100.0;
        maxH_=stage.height*0.42*(s.scale/72.0)*(s.height/100.0);
        const double cell=maxW/count,start=cx-maxW/2;
        width_=std::max(0.6*unit_,cell*s.thickness/100.0);
        const double strength=s.glow/100.0*s.glowIntensity/100.0;
        haloCount_=strength>0?4:0;
        if(haloCount_){
            constexpr double radii[]={1.0,0.72,0.46,0.22},alphas[]={0.045,0.085,0.16,0.30};
            const double spread=(1.0+12.0*s.glowRadius/100.0)*unit_;
            for(int j=0;j<4;++j){
                haloRadius_[j]=spread*radii[j];
                haloWidth_[j]=width_+2*haloRadius_[j];
                haloAlpha_[j]=std::clamp(std::round(255*strength*alphas[j]),0.0,90.0)/255.0;
            }
        }else haloAlpha_.fill(0);
        for(int i=0;i<count_;++i){
            const double x=start+(i+0.5)*cell;
            left_[i]=x-width_/2;
            bandIndex_[i]=double(i)*(bandCount_-1)/(count_-1);
            peakIndex_[i]=peakCount_>0?double(i)*(peakCount_-1)/(count_-1):0;
        }
        return false;
    }
    int columns()const{return count_;}
    int halos()const{return haloCount_;}
    const std::array<double,4> &haloAlphas()const{return haloAlpha_;}
    template<class Emit>
    void forEachBar(const float *bands,const float *peaks,Emit &&appendShape)const{
        if(!valid_ || !bands || bandCount_<=0)return;
        for(int i=0;i<count_;++i){
            const double v=sample(bands,bandCount_,bandIndex_[i]);
            const double h=std::max(unit_,v*maxH_),y=cy_-h,left=left_[i];
            const auto rect=[&](double x,double top,double w,double ht,double radius,Role role,double alpha=-1.0){
                appendShape(Shape{x,top,w,ht,std::clamp(radius,0.0,std::min(w,ht)*0.5),i,role,v,alpha});
            };
            for(int j=0;j<haloCount_;++j){
                const double r=haloRadius_[j];
                rect(left-r,y-r,haloWidth_[j],h+2*r,3*unit_,Role::BarHalo,haloAlpha_[j]);
            }
            rect(left,y,width_,h,2.5*unit_,Role::Bar);
            if(peakCount_>0 && peaks){
                const double peak=sample(peaks,peakCount_,peakIndex_[i]);
                rect(left,cy_-std::max(unit_,peak*maxH_)-3*unit_,width_,1.6*unit_,0,Role::Peak);
            }
        }
    }
private:
    bool valid_=false;
    Stage stage_{};
    Settings settings_{};
    int count_=0,bandCount_=0,peakCount_=0,haloCount_=0;
    double unit_=0,cy_=0,maxH_=0,width_=0;
    std::array<double,MaxColumns> left_{},bandIndex_{},peakIndex_{};
    std::array<double,4> haloRadius_{},haloWidth_{},haloAlpha_{};
};
}
#endif
