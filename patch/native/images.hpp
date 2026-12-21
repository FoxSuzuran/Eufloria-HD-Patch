#pragma once
#include "patch.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H

struct Pixel { unsigned char r=0,g=0,b=0,a=0; };
struct Image {
    int w, h;
    vector<Pixel> pixels;
    Image(int width,int height, Pixel fill = {}):w(width),h(height),pixels(size_t(w)*h,fill) {}
    Pixel& at(int x,int y) { return pixels[size_t(y)*w+x]; }
    static Image load(const Path& file);
    static Image embedded(int id);
    void save(const Path& file);
    Image resize(int width,int height);
    void paste(const Image& src,int x,int y);
    void fill(int x,int y,int right,int bottom,int color);
    void glow(float radius, float strength);
};
struct Fonts {
    FT_Library lib{};
    FT_Face zh{}, latin{}, normal{}, bold{};
    Fonts();
    ~Fonts();
    Fonts(const Fonts&)=delete;
    void weight(int value);
    int measure(FT_Face face,wstring_view text,int size);
    void draw(Image& img,FT_Face face,wstring_view text,int size,int x,int baseline,int rgb=0xffffff);
};
Image upscale(Image& input, float strength);
Image symbol(Fonts& fonts, wstring_view name, bool en=false);
void makeFont(const Path& src,const Path& dest,Progress& p);
void makeArt(const Path& src,const Path& dest,Progress& p);
void makeInterface(const Path& src,const Path& dest,Progress& p);
inline wstring tutorial(wstring_view name,bool en=false) {
    return wstring(en? L"Tutorials/EN_Mouse_": L"Tutorials/Mouse_") + wstring(name) + L".png";
}
inline constexpr wstring_view hudLabels[]={L"ok",L"sendall"};
inline wstring hud(wstring_view name,bool en=false) {
    return wstring(en?L"Hud/EN_hud_button_":L"Hud/hud_button_")+wstring(name)+L".png";
}
inline bool hasLabels(wstring_view name) {
    return std::any_of(std::begin(labels),std::end(labels),[&](auto& l){return l.name==name;});
}
