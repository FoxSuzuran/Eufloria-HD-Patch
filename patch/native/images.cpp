#include "images.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#undef WIN32_LEAN_AND_MEAN
#include <net.h>

using Microsoft::WRL::ComPtr;
static ComPtr<IWICImagingFactory> factory() {
    ComPtr<IWICImagingFactory> f;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)));
    return f;
}
static Image decode(IWICBitmapDecoder* decoder) {
    ComPtr<IWICBitmapFrameDecode> frame;
    check(decoder->GetFrame(0,&frame));
    UINT w,h;
    check(frame->GetSize(&w,&h));
    require(w && h && w<=512 && h<=512,tr(L"原图尺寸错误。",L"Unexpected source image size."));
    ComPtr<IWICFormatConverter> rgba;
    check(factory()->CreateFormatConverter(&rgba));
    check(rgba->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    Image image(w,h);
    check(rgba->CopyPixels(nullptr,w*4,w*h*4,reinterpret_cast<BYTE*>(image.pixels.data())));
    return image;
}
Image Image::load(const Path& file) {
    ComPtr<IWICBitmapDecoder> decoder;
    check(factory()->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder));
    return decode(decoder.Get());
}
Image Image::embedded(int id) {
    auto bytes=resource(id);
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    check(factory()->CreateStream(&stream));
    check(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()),DWORD(bytes.size())));
    check(factory()->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
    return decode(decoder.Get());
}
void Image::save(const Path& file) {
    auto f=factory();
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    check(f->CreateStream(&stream));
    check(stream->InitializeFromFilename(file.c_str(),GENERIC_WRITE));
    check(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
    check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    check(encoder->CreateNewFrame(&frame,nullptr));
    check(frame->Initialize(nullptr));
    check(frame->SetSize(w,h));
    auto format=GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&format));
    require(format==GUID_WICPixelFormat32bppBGRA,L"PNG BGRA");
    for(auto& px:pixels) std::swap(px.r,px.b);
    check(frame->WritePixels(h,4*w,4*w*h,reinterpret_cast<BYTE*>(pixels.data())));
    for(auto& px:pixels) std::swap(px.r,px.b);
    check(frame->Commit());
    check(encoder->Commit());
}
Image Image::resize(int width,int height) {
    auto f=factory();
    ComPtr<IWICBitmap> bitmap;
    ComPtr<IWICBitmapScaler> scaler;
    check(f->CreateBitmapFromMemory(w,h,GUID_WICPixelFormat32bppRGBA,4*w,4*w*h,reinterpret_cast<BYTE*>(pixels.data()),&bitmap));
    check(f->CreateBitmapScaler(&scaler));
    check(scaler->Initialize(bitmap.Get(),width,height,WICBitmapInterpolationModeCubic));
    ComPtr<IWICFormatConverter> rgba;
    check(f->CreateFormatConverter(&rgba));
    check(rgba->Initialize(scaler.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    Image result(width,height);
    check(rgba->CopyPixels(nullptr,width*4,width*height*4,reinterpret_cast<BYTE*>(result.pixels.data())));
    return result;
}
void Image::paste(const Image& src,int x,int y) {
    require(x>=0 && y>=0 && x+src.w<=w && y+src.h<=h,L"Image bounds");
    for(int j=0;j<src.h;j++) std::copy_n(src.pixels.data()+j*src.w,src.w,&at(x,y+j));
}
void Image::fill(int x,int y,int right,int bottom,int color) {
    require(x>=0 && y>=0 && right<=w && bottom<=h,L"Label bounds");
    Pixel p{BYTE(color>>16),BYTE(color>>8),BYTE(color),255};
    for(int j=y;j<bottom;j++) std::fill_n(&at(x,j),right-x,p);
}

// Three fractional box passes approximate the original Gaussian glow.
static vector<BYTE> blur(const Image& image,float sigma,BYTE Pixel::*channel) {
    vector<BYTE> a(image.pixels.size()),b(a.size());
    for(size_t i=0;i<a.size();i++) a[i]=image.pixels[i].*channel;
    const float variance=sigma*sigma/3;
    const int r=int((std::sqrt(12*variance+1)-1)/2);
    const float f=(2*r+1)*(r*(r+1)-3*variance)/(6*(variance-(r+1)*(r+1)));
    const float inv=1/(2*r+1+2*f);
    int w=image.w,h=image.h;
    for(int direction=0;direction<2;direction++) {
        for(int pass=0;pass<3;pass++) {
            for(int j=0;j<h;j++) {
                auto pixel=[&](int i) {return a[j*w+std::clamp(i,0,w-1)];};
                int sum=0;
                for(int i=-r;i<=r;i++) sum+=pixel(i);
                for(int i=0;i<w;i++) {
                    int next=pixel(i+r+1);
                    b[pass==2 ? i*h+j : j*w+i]=BYTE((sum+f*(pixel(i-r-1)+next))*inv+.5f);
                    sum+=next-pixel(i-r);
                }
            }
            a.swap(b);
        }
        std::swap(w,h);
    }
    return a;
}
void Image::glow(float radius,float strength) {
    auto halo=blur(*this,radius,&Pixel::a);
    for(size_t i=0;i<pixels.size();i++) {
        auto& a=pixels[i].a;
        a=255-(255-a)*(255-int(halo[i]*strength+.5f))/255;
    }
}
static void sharpen(Image& image, BYTE Pixel::*channel,float radius,float amount,int threshold,bool title) {
    auto low=blur(image,radius,channel);
    for(size_t i=0;i<low.size();i++) {
        auto& px=image.pixels[i];
        auto& v=px.*channel;
        int diff=v-low[i];
        if(std::abs(diff)<=threshold) continue;
        float mask=title? std::clamp((128-px.g)*4,0,255)*px.a/65025.f:1;
        v=BYTE(std::clamp(v+int(amount*diff*mask),0,255));
    }
}

Image upscale(Image& input,float strength) {
    // Each worker owns its network. The model data stays in the EXE for its lifetime.
    thread_local ncnn::UnlockedPoolAllocator pool;
    thread_local ncnn::Net net;
    auto error=tr(L"插图超分失败。",L"Could not upscale artwork.");
    if(net.blobs().empty()) {
        net.opt.num_threads=1;
        net.opt.blob_allocator=&pool;
        net.opt.workspace_allocator=&pool;
        auto weights=resource(103);
        require(net.load_param_mem(data(102).c_str())==0 && net.load_model(weights.data())==int(weights.size()),error);
    }
    auto rgb=ncnn::Mat::from_pixels(reinterpret_cast<BYTE*>(input.pixels.data()),ncnn::Mat::PIXEL_RGBA2RGB,input.w,input.h);
    for(int c=0;c<3;c++) {
        float* pixels=rgb.channel(c);
        for(int i=0;i<input.w*input.h;i++) pixels[i]*=1.f/255;
    }
    auto engine=net.create_extractor();
    ncnn::Mat out;
    require(engine.input("data",rgb)==0 && engine.extract("output",out)==0 && out.w==4*input.w && out.h==4*input.h && out.c==3,error);
    Image image=input.resize(out.w,out.h);
    for(int c=0;c<3;c++) {
        const float* values=out.channel(c);
        for(size_t i=0;i<image.pixels.size();i++) {
            Pixel& px=image.pixels[i];
            int alpha=int(std::max(0,px.a*2-255)*strength+.5f);
            auto& value=c==0? px.r:c==1? px.g:px.b;
            int sr=int(std::clamp(values[i],0.f,1.f)*255+.5f);
            value=BYTE(((255-alpha)*value+alpha*sr+127)/255);
        }
    }
    return image;
}

Image symbol(Fonts& fonts,wstring_view name,bool en) {
    for(auto& icon:icons) if(icon.name==name && icon.id) return Image::embedded(icon.id);
    const bool cn=!en && (name==L"ok" || name==L"sendall");
    auto face=cn?fonts.zh:fonts.bold;
    auto text=name==L"ok"?(en?L"OK":L"确定"):name==L"sendall"?(en?L"All":L"全部"):
              name==L"help"?L"?":name==L"send1"?L"1":name==L"x1"?L"×1":L">>";
    int size=4*(cn?21:name==L"help"?43:name==L"send1"?30:name==L"x1"?27:29);
    if(cn) fonts.weight(540);
    Image img(256,256,{255,255,255,0});
    int width=fonts.measure(face,text,size);
    int middle=(face->size->metrics.ascender+face->size->metrics.descender)/128;
    fonts.draw(img,face,text,size,(256-width)/2,(cn?128:124)+middle);
    img.glow(10,.55f);
    return img;
}
void makeInterface(const Path& src,const Path& dest,Progress& p) {
    Fonts fonts;
    for(int i=0;i<hudCount;i++) {
        p.poll();
        symbol(fonts,icons[i].name).save(dest/hud(icons[i].name));
    }
    for(auto name:hudLabels) symbol(fonts,name,true).save(dest/hud(name,true));
    for(auto name:masks) {
        Image mask=Image::load(src/name).resize(1024,1024);
        for(auto& px:mask.pixels) px.r=px.g=px.b=255;
        sharpen(mask,&Pixel::a,6,.7f,5,false);
        mask.save(dest/name);
    }
    auto title=Image::load(src/L"EufloriaTitle.png").resize(2048,1024);
    for(auto channel:{&Pixel::r,&Pixel::b,&Pixel::g}) sharpen(title,channel,3.4f,.85f,8,true);
    title.save(dest/L"EufloriaTitle.png");
    p.step(tr(L"界面图标",L"Interface icons"));
}
static void makeTutorial(Fonts& fonts,const Path& src,const Path& dest,wstring_view name,Progress& p) {
    auto original=Image::load(src/tutorial(name));
    require(original.w==512 && original.h==512,tr(L"教程原图尺寸错误。",L"Unexpected tutorial dimensions."));
    for(auto& l:labels) if(l.name==name) original.fill(l.l,l.t,l.r,l.b,l.bg);
    auto art=upscale(original,.65f);
    // Paint type at the final resolution, after the illustration has been upscaled.
    for(int en=0;en<=(hasLabels(name)?1:0);en++) {
        p.poll();
        for(auto& l:labels) if(l.name==name) {
            art.fill(l.l*4,l.t*4,l.r*4,l.b*4,l.bg);
            auto face=en?fonts.normal:fonts.zh;
            auto text=en?l.en:l.zh;
            int size=l.px*4,limit=(l.r-l.l-3)*4;
            int width=fonts.measure(face,text,size);
            if(width>limit) { size=size*limit/width; fonts.measure(face,text,size); }
            int middle=(face->size->metrics.ascender+face->size->metrics.descender)/128;
            fonts.draw(art,face,text,size,l.l*4+8,(l.t+l.b)*2+middle,l.fg);
        }
        art.save(dest/tutorial(name,en));
    }
}
void makeArt(const Path& src,const Path& dest,Progress& p) {
    constexpr int count=std::size(tutorials)+std::size(illustrations);
    MEMORYSTATUSEX mem{}; mem.dwLength=sizeof(mem); GlobalMemoryStatusEx(&mem);
    unsigned concurrency=std::clamp<unsigned>(std::min<unsigned>(mem.ullAvailPhys>>30,std::thread::hardware_concurrency()/2),1,3);
    std::atomic_int next{};
    std::exception_ptr failure;
    vector<std::jthread> workers;
    for(unsigned i=0;i<concurrency;i++) workers.emplace_back([&] {
        try {
            Com com;
            Fonts fonts;
            fonts.weight(430);
            for(int j;(j=next++)<count;) {
                p.poll();
                bool tut=j>=int(std::size(illustrations));
                wstring name=tut?tutorials[j-std::size(illustrations)]:illustrations[j];
                p.step(tr(L"处理插图 · ",L"Upscaling · ")+name,0);
                if(tut) makeTutorial(fonts,src,dest,name,p);
                else {
                    auto image=Image::load(src/name);
                    upscale(image,.55f).save(dest/name);
                }
                p.step(tr(L"已完成 · ",L"Completed · ")+name);
            }
        } catch(...) {
            std::lock_guard guard(p.lock);
            if(!failure) failure=std::current_exception();
            p.cancelled=true;
        }
    });
    workers.clear();
    if(failure) std::rethrow_exception(failure);
}
