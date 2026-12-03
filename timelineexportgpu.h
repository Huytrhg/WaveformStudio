#ifndef WFS_TIMELINE_EXPORT_GPU_H
#define WFS_TIMELINE_EXPORT_GPU_H

#include "timelinespectrumframes.h"
#include "timelineexportprofile.h"
#include <QImage>
#include <QString>
#include <cstring>
#include <new>
#include <cmath>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#endif

namespace WfsTimelineExport {
// OPT-3.5b: experimental, independent offscreen D3D11 Bars compositor.
// All operations and resource destruction belong to the export worker.
// No Preview singleton, HWND, asynchronous cached image or encoder change.
// The caller owns eligibility and CPU fallback; a null result is a failure.
class GpuBarsCompositor final {
public:
    struct Stats {
        quint64 attempts=0,success=0,failed=0,resourceBuilds=0,resourceReuses=0;
        quint64 uploadBytes=0,readbackBytes=0;
        quint64 validationFrames=0,validationPixels=0,rgbAbsSum=0,pixelsOver8=0,pixelsOver32=0;
        quint64 alphaMismatch=0,outsideMismatch=0;
        int maxRgbError=0;
    };
    explicit GpuBarsCompositor(WfsExportProfile::Recorder *profile=nullptr,bool validate=false)
        :profile_(profile),validate_(validate){}
    GpuBarsCompositor(const GpuBarsCompositor&)=delete;
    GpuBarsCompositor &operator=(const GpuBarsCompositor&)=delete;
    const Stats &stats()const{return stats_;}
    const QString &error()const{return error_;}
    const QString &adapter()const{return adapter_;}
    bool hardwareDevice()const{return hardwareDevice_;}

    QImage render(const QImage &source,const WfsTimelineSpectrum::Layer &layer)
    {
        if(disabled_)return {};
        ++stats_.attempts;
        try{
#ifdef Q_OS_WIN
            return renderHardware(source,layer);
#else
            Q_UNUSED(source);Q_UNUSED(layer);
            return fail(QStringLiteral("D3D11 hardware is Windows only."));
#endif
        }catch(const std::bad_alloc &){
            return fail(QStringLiteral("GPU prototype allocation failed."));
        }
    }
private:
    QImage fail(const QString &reason)
    {
        ++stats_.failed;disabled_=true;error_=reason;
        // Release the experimental allocation on fallback, leaving the CPU
        // compositor and any retained QImage returned earlier untouched.
#ifdef Q_OS_WIN
        context_.Reset();staging_.Reset();rtv_.Reset();target_.Reset();
        verticesGpu_.Reset();layout_.Reset();vs_.Reset();ps_.Reset();
        blend_.Reset();raster_.Reset();device_.Reset();
        output_=QImage();vertices_.clear();
#endif
        return {};
    }
    WfsExportProfile::Recorder *profile_=nullptr;
    bool validate_=false,disabled_=false,hardwareDevice_=false;
    Stats stats_;
    QString error_,adapter_=QStringLiteral("not initialized");

#ifdef Q_OS_WIN
    using Stage=WfsExportProfile::Stage;
    using Scope=WfsExportProfile::Scope;
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    struct Vertex {float x,y,r,g,b,a,lx,ly,hw,hh,radius;};
    static_assert(sizeof(Vertex)==44,"Bars vertex layout");
    static constexpr int MaxRects=WfsSpectrumShapes::MaxColumns*WfsSpectrumShapes::MaxShapesPerColumn;
    static constexpr DXGI_FORMAT Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    // Same analytic rectangle/rounded-edge shader as the baseline Preview.
    // Keep separate for this isolated prototype; no Preview state is shared.
    static constexpr const char *ShaderSource = R"HLSL(
struct VSIn {
    float2 pos : POSITION; float4 color : COLOR;
    float2 localPos : TEXCOORD0; float3 shape : TEXCOORD1;
};
struct VSOut {
    float4 pos : SV_POSITION; float4 color : COLOR;
    float2 localPos : TEXCOORD0; nointerpolation float3 shape : TEXCOORD1;
};
VSOut VSMain(VSIn input) {
    VSOut o; o.pos=float4(input.pos,0.0,1.0); o.color=input.color;
    o.localPos=input.localPos; o.shape=input.shape; return o;
}
float4 PSMain(VSOut input) : SV_TARGET {
    // Negative radius denotes a legacy unmasked rectangle.
    if (input.shape.z < 0.0) return input.color;
    float2 halfSize=input.shape.xy;
    float2 localPos=input.localPos;
    // Exact pixel/axis-aligned-box overlap prevents subpixel stems from
    // becoming artificially bright. Round edges use a one-pixel SDF ramp.
    float2 overlap=saturate(min(localPos+0.5,halfSize)-max(localPos-0.5,-halfSize));
    float coverage=overlap.x*overlap.y;
    float radius=input.shape.z;
    if(radius>0.0) {
        float2 q=abs(localPos)-halfSize+radius;
        float distance=length(max(q,0.0))+min(max(q.x,q.y),0.0)-radius;
        coverage=min(coverage,saturate(0.5-distance));
    }
    return float4(input.color.rgb,input.color.a*coverage);
}
)HLSL";
    Ptr<ID3D11Device> device_;
    Ptr<ID3D11DeviceContext> context_;
    Ptr<ID3D11VertexShader> vs_;
    Ptr<ID3D11PixelShader> ps_;
    Ptr<ID3D11InputLayout> layout_;
    Ptr<ID3D11Buffer> verticesGpu_;
    Ptr<ID3D11BlendState> blend_;
    Ptr<ID3D11RasterizerState> raster_;
    Ptr<ID3D11Texture2D> target_,staging_;
    Ptr<ID3D11RenderTargetView> rtv_;
    QSize size_;
    QVector<Vertex> vertices_;
    QImage output_;
    QString stepError_;
    bool checked(HRESULT hr,const char *operation)
    {
        if(SUCCEEDED(hr))return true;
        stepError_=QStringLiteral("%1 failed: 0x%2").arg(QString::fromLatin1(operation))
            .arg(static_cast<quint32>(hr),8,16,QLatin1Char('0'));
        return false;
    }

    bool initialize()
    {
        if(device_)return true;
        Scope scope(profile_,Stage::GpuInit);
        const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0};
        D3D_FEATURE_LEVEL selected{};
        if(!checked(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,
            UINT(sizeof(levels)/sizeof(levels[0])),D3D11_SDK_VERSION,
            device_.GetAddressOf(),&selected,context_.GetAddressOf()),"D3D11CreateDevice hardware"))
            return false;
        hardwareDevice_=true;
        adapter_=QStringLiteral("D3D11 hardware");
        Ptr<IDXGIDevice> dxgi;
        if(SUCCEEDED(device_.As(&dxgi))){
            Ptr<IDXGIAdapter> adapter;
            DXGI_ADAPTER_DESC desc{};
            if(SUCCEEDED(dxgi->GetAdapter(adapter.GetAddressOf())) &&
                SUCCEEDED(adapter->GetDesc(&desc)))adapter_=QString::fromWCharArray(desc.Description);
        }
        UINT support=0;
        constexpr UINT required=D3D11_FORMAT_SUPPORT_TEXTURE2D |
            D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE;
        if(!checked(device_->CheckFormatSupport(Format,&support),"CheckFormatSupport"))return false;
        if((support&required)!=required){stepError_=QStringLiteral("RGBA8 render/blend format unsupported.");return false;}
        Ptr<ID3DBlob> vsBlob,psBlob;
        if(!checked(D3DCompile(ShaderSource,std::strlen(ShaderSource),nullptr,nullptr,nullptr,
            "VSMain","vs_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,vsBlob.GetAddressOf(),nullptr),"Compile Bars VS") ||
           !checked(D3DCompile(ShaderSource,std::strlen(ShaderSource),nullptr,nullptr,nullptr,
            "PSMain","ps_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,psBlob.GetAddressOf(),nullptr),"Compile Bars PS"))
            return false;
        if(!checked(device_->CreateVertexShader(vsBlob->GetBufferPointer(),vsBlob->GetBufferSize(),nullptr,vs_.GetAddressOf()),"Create VS") ||
           !checked(device_->CreatePixelShader(psBlob->GetBufferPointer(),psBlob->GetBufferSize(),nullptr,ps_.GetAddressOf()),"Create PS"))
            return false;
        const D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",1,DXGI_FORMAT_R32G32B32_FLOAT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        if(!checked(device_->CreateInputLayout(elements,4,vsBlob->GetBufferPointer(),vsBlob->GetBufferSize(),layout_.GetAddressOf()),"Create input layout"))
            return false;
        D3D11_BUFFER_DESC vb{};
        vb.ByteWidth=UINT(MaxRects*6*sizeof(Vertex));vb.Usage=D3D11_USAGE_DYNAMIC;
        vb.BindFlags=D3D11_BIND_VERTEX_BUFFER;vb.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(!checked(device_->CreateBuffer(&vb,nullptr,verticesGpu_.GetAddressOf()),"Create vertex buffer"))
            return false;
        D3D11_BLEND_DESC bd{};
        auto &b=bd.RenderTarget[0];
        b.BlendEnable=TRUE;b.SrcBlend=D3D11_BLEND_SRC_ALPHA;b.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;
        b.BlendOp=D3D11_BLEND_OP_ADD;b.SrcBlendAlpha=D3D11_BLEND_ONE;b.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
        b.BlendOpAlpha=D3D11_BLEND_OP_ADD;b.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        if(!checked(device_->CreateBlendState(&bd,blend_.GetAddressOf()),"Create blend state"))return false;
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
        if(!checked(device_->CreateRasterizerState(&rd,raster_.GetAddressOf()),"Create rasterizer"))return false;
        vertices_.reserve(MaxRects*6);
        return true;
    }

    bool resources(const QSize &size)
    {
        Scope scope(profile_,Stage::GpuResources);
        if(target_ && staging_ && rtv_ && size_==size){++stats_.resourceReuses;return true;}
        target_.Reset();staging_.Reset();rtv_.Reset();
        D3D11_TEXTURE2D_DESC td{};
        td.Width=UINT(size.width());td.Height=UINT(size.height());td.MipLevels=1;td.ArraySize=1;
        td.Format=Format;td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;
        td.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(!checked(device_->CreateTexture2D(&td,nullptr,target_.GetAddressOf()),"Create RGBA target") ||
           !checked(device_->CreateRenderTargetView(target_.Get(),nullptr,rtv_.GetAddressOf()),"Create RTV"))return false;
        td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(!checked(device_->CreateTexture2D(&td,nullptr,staging_.GetAddressOf()),"Create RGBA staging"))return false;
        size_=size;++stats_.resourceBuilds;return true;
    }

    // Validation is deliberately opt-in and sampled. Compare the exact same
    // layer/state against CPU painting, not a second evaluation of FFT history.
    bool validateFrame(const QImage &source,const WfsTimelineSpectrum::Layer &layer,const QRect &affected)
    {
        Scope scope(profile_,Stage::GpuValidate);
        QImage cpu=source.copy();
        if(cpu.isNull()){stepError_=QStringLiteral("CPU validation frame allocation failed.");return false;}
        QPainter p(&cpu);
        if(!p.isActive()){stepError_=QStringLiteral("CPU validation painter failed.");return false;}
        p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        SpectrumRenderer::paint(p,QRectF(cpu.rect()),layer.bands,layer.settings,
                                layer.settings.peakHold?layer.peaks:QVector<float>{});
        p.end();
        ++stats_.validationFrames;
        const auto previousAlpha=stats_.alphaMismatch,previousOutside=stats_.outsideMismatch;
        for(int y=0;y<cpu.height();++y){
            const auto *a=cpu.constScanLine(y),*b=output_.constScanLine(y);
            for(int x=0;x<cpu.width();++x,a+=4,b+=4){
                const int dr=std::abs(int(a[0])-int(b[0])),dg=std::abs(int(a[1])-int(b[1])),db=std::abs(int(a[2])-int(b[2]));
                const int maximum=std::max({dr,dg,db});
                stats_.rgbAbsSum+=quint64(dr+dg+db);
                stats_.maxRgbError=qMax(stats_.maxRgbError,maximum);
                stats_.pixelsOver8+=maximum>8;stats_.pixelsOver32+=maximum>32;
                stats_.alphaMismatch+=a[3]!=b[3];
                stats_.outsideMismatch+=(maximum>0 || a[3]!=b[3]) && !affected.contains(x,y);
                ++stats_.validationPixels;
            }
        }
        if(previousAlpha!=stats_.alphaMismatch || previousOutside!=stats_.outsideMismatch){
            stepError_=QStringLiteral("Validation found alpha or out-of-shape background changes.");return false;
        }
        return true;
    }

    QImage renderHardware(const QImage &source,const WfsTimelineSpectrum::Layer &layer)
    {
        const int width=source.width(),height=source.height();
        const auto &settings=layer.settings;
        if(width<2 || height<2 || width>1920 || height>1080 ||
           source.format()!=QImage::Format_RGBA8888 || source.devicePixelRatio()!=1.0 ||
           source.bytesPerLine()<width*4 || settings.mode!=0)
            return fail(QStringLiteral("Unsupported GPU Bars input."));
        if(!initialize() || !resources(source.size()))return fail(stepError_);
        QRect affected;
        {
            Scope scope(profile_,Stage::GpuGeometry);
            vertices_.clear();bool valid=true;
            SpectrumRenderer::forEachShape(QRectF(source.rect()),layer.bands,settings,
                settings.peakHold?layer.peaks:QVector<float>{},
                [&](const QRectF &bounds,QColor color,qreal radius,WfsSpectrumShapes::Role){
                    const QRectF r=bounds.normalized();
                    if(vertices_.size()>=MaxRects*6 || !color.isValid() ||
                       !std::isfinite(r.x()) || !std::isfinite(r.y()) ||
                       !std::isfinite(r.width()) || !std::isfinite(r.height()) || !std::isfinite(radius)){
                        valid=false;return;
                    }
                    if(r.isEmpty())return;
                    color.setAlphaF(qBound(0.0,color.alphaF()*settings.opacity/100.0,1.0));
                    if(validate_)affected=affected.united(r.toAlignedRect().adjusted(-2,-2,2,2).intersected(source.rect()));
                    const float cx=float(r.center().x()),cy=float(r.center().y());
                    const float hw=float(r.width()/2),hh=float(r.height()/2);
                    const float rad=float(qBound(0.0,radius,qreal(qMin(hw,hh))));
                    const auto vertex=[&](float x,float y){
                        vertices_.push_back({2*(cx+x)/float(width)-1,1-2*(cy+y)/float(height),
                            float(color.redF()),float(color.greenF()),float(color.blueF()),float(color.alphaF()),
                            x,y,hw,hh,rad});
                    };
                    const float x1=-hw-0.5f,x2=hw+0.5f,y1=-hh-0.5f,y2=hh+0.5f;
                    vertex(x1,y1);vertex(x2,y1);vertex(x1,y2);
                    vertex(x1,y2);vertex(x2,y1);vertex(x2,y2);
                });
            if(!valid)return fail(QStringLiteral("Unsupported GPU Bars geometry."));
        }
        // No output view of source or mapped staging storage escapes this call.
        if(output_.size()!=source.size() || !output_.isDetached())
            output_=QImage(source.size(),QImage::Format_RGBA8888);
        if(output_.isNull() || output_.bytesPerLine()!=width*4)
            return fail(QStringLiteral("GPU output allocation/stride failed."));
        uchar *const destination=output_.bits();
        if(!destination)return fail(QStringLiteral("GPU output storage unavailable."));
        const quint64 frameBytes=quint64(width)*quint64(height)*4;
        {
            Scope scope(profile_,Stage::GpuUpload);
            context_->UpdateSubresource(target_.Get(),0,nullptr,source.constBits(),UINT(source.bytesPerLine()),0);
            stats_.uploadBytes+=frameBytes;
        }
        {
            Scope scope(profile_,Stage::GpuDraw);
            if(!vertices_.isEmpty()){
                D3D11_MAPPED_SUBRESOURCE mapped{};
                if(!checked(context_->Map(verticesGpu_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Map vertices"))
                    return fail(stepError_);
                std::memcpy(mapped.pData,vertices_.constData(),std::size_t(vertices_.size())*sizeof(Vertex));
                context_->Unmap(verticesGpu_.Get(),0);
                D3D11_VIEWPORT vp{};vp.Width=float(width);vp.Height=float(height);vp.MaxDepth=1;
                context_->RSSetViewports(1,&vp);context_->RSSetState(raster_.Get());
                ID3D11RenderTargetView *rtv=rtv_.Get();context_->OMSetRenderTargets(1,&rtv,nullptr);
                const float factor[]={0,0,0,0};context_->OMSetBlendState(blend_.Get(),factor,0xffffffff);
                UINT stride=sizeof(Vertex),offset=0;ID3D11Buffer *vb=verticesGpu_.Get();
                context_->IASetInputLayout(layout_.Get());
                context_->IASetVertexBuffers(0,1,&vb,&stride,&offset);
                context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                context_->VSSetShader(vs_.Get(),nullptr,0);context_->PSSetShader(ps_.Get(),nullptr,0);
                context_->Draw(UINT(vertices_.size()),0);
                context_->OMSetRenderTargets(0,nullptr,nullptr);
            }
        }
        D3D11_MAPPED_SUBRESOURCE read{};
        {
            Scope scope(profile_,Stage::GpuMap);
            context_->CopyResource(staging_.Get(),target_.Get());
            // Blocking Map is intentional: must obtain THIS frame. No stale
            // cache or preview-style dropped/queued frame is acceptable.
            if(!checked(context_->Map(staging_.Get(),0,D3D11_MAP_READ,0,&read),"Map current frame"))
                return fail(stepError_);
        }
        {
            Scope scope(profile_,Stage::GpuCopy);
            const std::size_t rowBytes=std::size_t(width)*4;
            if(!read.pData || read.RowPitch<rowBytes){
                context_->Unmap(staging_.Get(),0);return fail(QStringLiteral("Invalid GPU row pitch."));
            }
            for(int y=0;y<height;++y)
                std::memcpy(destination+std::size_t(y)*rowBytes,
                            static_cast<const uchar*>(read.pData)+std::size_t(y)*read.RowPitch,rowBytes);
            context_->Unmap(staging_.Get(),0);
            stats_.readbackBytes+=frameBytes;
        }
        if(!checked(device_->GetDeviceRemovedReason(),"D3D11 device status"))return fail(stepError_);
        if(validate_ && stats_.success%120==0 && !validateFrame(source,layer,affected))
            return fail(stepError_);
        ++stats_.success;return output_;
    }
#endif
};
} // namespace WfsTimelineExport
#endif
