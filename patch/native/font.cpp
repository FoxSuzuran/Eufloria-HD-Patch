#include "images.hpp"
#include FT_MULTIPLE_MASTERS_H
#include <sstream>

Fonts::Fonts() {
    wchar_t windows[MAX_PATH];
    GetWindowsDirectoryW(windows,MAX_PATH);
    Path dir=Path(windows)/L"Fonts";
    require(!FT_Init_FreeType(&lib),L"FreeType");
    auto load=[&](FT_Face& face,const wchar_t* file) {
        require(!FT_New_Face(lib,utf8((dir/file).wstring()).c_str(),0,&face),
                wstring(tr(L"请安装所需的 Windows 字体 · ",L"Install the required Windows font · "))+file);
    };
    try {
        auto font=resource(105);
        require(!FT_New_Memory_Face(lib,font.data(),FT_Long(font.size()),0,&zh),L"Noto Sans SC");
        load(latin,L"segoeuisl.ttf");
        load(normal,L"segoeui.ttf");
        load(bold,L"segoeuib.ttf");
    } catch(...) { FT_Done_FreeType(lib); throw; }
}
Fonts::~Fonts() { FT_Done_FreeType(lib); }
void Fonts::weight(int value) {
    FT_Fixed coord=value<<16;
    require(!FT_Set_Var_Design_Coordinates(zh,1,&coord),L"Noto Sans SC");
}
int Fonts::measure(FT_Face face,wstring_view text,int size) {
    require(!FT_Set_Pixel_Sizes(face,0,size),L"Font size");
    int advance=0;
    for(auto code:text) {
        require(!FT_Load_Char(face,code,FT_LOAD_DEFAULT),L"Glyph metrics");
        advance+=face->glyph->advance.x;
    }
    return (advance+32)/64;
}
void Fonts::draw(Image& img,FT_Face face,wstring_view text,int size,int x,int baseline,int rgb) {
    require(!FT_Set_Pixel_Sizes(face,0,size),L"Font size");
    for(auto code:text) {
        require(!FT_Load_Char(face,code,FT_LOAD_RENDER),L"Font rendering");
        auto g=face->glyph;
        auto& bm=g->bitmap;
        for(int j=0;j<int(bm.rows);j++) for(int i=0;i<int(bm.width);i++) {
            int xx=x+g->bitmap_left+i,yy=baseline-g->bitmap_top+j;
            if(xx<0 || yy<0 || xx>=img.w || yy>=img.h) continue;
            int a=bm.buffer[j*bm.pitch+i];
            auto& p=img.at(xx,yy);
            auto blend=[&](BYTE bg,BYTE fg){return BYTE((bg*(255-a)+fg*a+127)/255);};
            p={blend(p.r,rgb>>16),blend(p.g,rgb>>8),blend(p.b,rgb),blend(p.a,255)};
        }
        x+=(g->advance.x+32)/64;
    }
}

#pragma pack(push,1)
struct Glyph { uint32_t code; uint16_t x,y,w,h; int16_t dx,dy,advance; BYTE page,channel; };
#pragma pack(pop)
static_assert(sizeof(Glyph)==20);
static const std::map<int,wstring> inlineIcons={
    {57345,L"beacontree"},{57346,L"cross"},{57347,L"ok"},{57353,L"send"},
    {57354,L"terraform"},{57355,L"attributes"},{57374,L"help"},{57375,L"pan"},
    {57376,L"pause"},{57381,L"skip"},{57382,L"zoom"},{57383,L"ok"}
};
static Image makeIcon(Fonts& fonts,Image& atlas,const Glyph& g) {
    if(!inlineIcons.contains(g.code) && (g.code<57357 || g.code>57360)) {
        Image tile(g.w,g.h);
        for(int j=0;j<g.h;j++) std::copy_n(&atlas.at(g.x,g.y+j),g.w,&tile.at(0,j));
        return upscale(tile,.5f);
    }
    bool number=!inlineIcons.contains(g.code);
    Image tile(240,240);
    int edge=number?0:40,r=number?40:28;
    for(int y=0;y<240;y++) for(int x=0;x<240;x++) {
        int dx=std::max(0,std::abs(x-120)-edge),dy=std::max(0,std::abs(y-120)-edge);
        if(dx*dx+dy*dy<=r*r) tile.at(x,y)={110,105,95,255};
    }
    if(number) {
        auto s=to_wstring(g.code-57356);
        fonts.draw(tile,fonts.bold,s,64,120-fonts.measure(fonts.bold,s,64)/2,139);
    } else {
        auto badge=symbol(fonts,inlineIcons.at(g.code),g.code==57347).resize(144,144);
        for(int y=0;y<144;y++) for(int x=0;x<144;x++) {
            auto& bg=tile.at(x+48,y+48);
            auto fg=badge.at(x,y);
            int a=fg.a,b=bg.a*(255-a)/255;
            if(!a) continue;
            auto mix=[&](int f,int s){return BYTE((f*a+s*b)/(a+b));};
            bg={mix(fg.r,bg.r),mix(fg.g,bg.g),mix(fg.b,bg.b),BYTE(a+b)};
        }
    }
    return tile;
}

// Keep the original English column and check that the translated control codes match.
static std::set<int> languageTable(const Path& src,const Path& dest) {
    std::istringstream en(readFile(src/L"lang.csv")),zh(data(104));
    string line,row;
    std::set<int> codes;
    auto marks=[&](const wstring& s) {
        wstring result;
        for(size_t i=0;i<s.size();i++) {
            if(s[i]==L'{') {
                auto end=s.find(L'}',i);
                require(end!=wstring::npos,L"Inline icon");
                result+=s.substr(i,end-i+1);
                i=end;
            } else if(s[i]==L'~' || s[i]==L'|' || s[i]==L'#') result+=s[i];
            else codes.insert(s[i]);
        }
        return result;
    };
    auto error=tr(L"请使用原版英文语言表。",L"Expected the original English language file.");
    require(std::getline(en,line) && line=="ID^English\r",error);
    string out="ID^Chinese^English";
    int count=0;
    while(std::getline(zh,row)) {
        require(bool(std::getline(en,line)) && !line.empty(),error);
        if(line.back()=='\r') line.pop_back();
        auto sep=row.find('\t');
        auto key=row.substr(0,sep);
        require(sep!=string::npos && line.starts_with(key+"^") && line.find('^',sep+1)==string::npos,error);
        auto chinese=row.substr(sep+1);
        auto original=wide(line.substr(sep+1));
        wstring spaced;
        for(auto c:original) { if(c==L' ') spaced+=L'\u2005'; spaced+=c; }
        require(marks(wide(chinese))==marks(spaced),error);
        // Both languages use one atlas. Keep the original OK glyph in English.
        for(auto i=chinese.find("{u57347}");i!=string::npos;i=chinese.find("{u57347}",i+8))
            chinese.replace(i,8,"{u57383}");
        if(key=="Previous") out+="\r\nPrev^"+chinese+"^"+line.substr(sep+1);
        out+="\r\n"+key+"^"+chinese+"^"+utf8(spaced);
        count++;
    }
    require(count==588 && !std::getline(en,line),error);
    writeFile(dest/L"lang.csv",out);
    return codes;
}

void makeFont(const Path& src,const Path& dest,Progress& p) {
    auto codes=languageTable(src,dest);
    auto raw=readFile(src/L"Myriad Pro Light.fnt");
    auto original=Image::load(src/L"Myriad Pro Light_0.png");
    auto error=tr(L"需要原版字库。",L"Expected the original font atlas.");
    require(raw.starts_with("BMF\x03") && original.w==512 && original.h==512,error);
    std::map<int,string> blocks;
    for(size_t pos=4;pos<raw.size();) {
        require(pos+5<=raw.size(),error);
        int id=raw[pos++]; uint32_t n;
        memcpy(&n,&raw[pos],4); pos+=4;
        require(n<=raw.size()-pos,error);
        blocks[id]=raw.substr(pos,n); pos+=n;
    }
    require(!blocks[1].empty() && blocks[2].size()==15 && !blocks[3].empty() && blocks[4].size()==151*sizeof(Glyph),error);
    std::map<int,Glyph> glyphs;
    for(size_t i=0;i<blocks[4].size();i+=sizeof(Glyph)) {
        Glyph g; memcpy(&g,&blocks[4][i],sizeof(g));
        require(g.x+g.w<=512 && g.y+g.h<=512 && g.advance>=0 && g.advance<=128 && g.code<=65535,error);
        if(g.code>=0xe000) require(g.w==60 && g.h==60,error);
        codes.insert(g.code); glyphs.emplace(g.code,g);
    }
    require(glyphs.size()==151,error);
    glyphs.emplace(57383,glyphs.at(57347));
    codes.insert(57383);
    Image atlas(8192,4096,{255,255,255,0});
    Fonts fonts;
    fonts.weight(385);
    int x=0,y=0,row=0;
    blocks[4].clear();
    for(int code:codes) {
        p.poll();
        bool known=glyphs.contains(code);
        Glyph g=known?glyphs.at(code):Glyph{};
        g.code=code; g.channel=15;
        Image tile(0,0);
        if(code>=0xe000) {
            require(known,error);
            tile=makeIcon(fonts,original,g);
        } else {
            wchar_t c=(code>=0x3400 && code<0x3400+int(std::size(punctuation))-1)?punctuation[code-0x3400]:wchar_t(code);
            wstring text(1,c);
            auto face=known?fonts.latin:fonts.zh;
            int size=known?104:96;
            int width=fonts.measure(face,text,size);
            if(code==32) g.advance=0;
            else if(code==0x2005) g.advance=6;
            else if(!known) g.advance=int(std::nearbyint(width/4.));
            g.w=g.advance+12; g.h=38; g.dx=-6; g.dy=-3;
            tile=Image(g.w*4,g.h*4,{255,255,255,0});
            if(code!=32 && code!=0x2005) {
                fonts.draw(tile,face,text,size,(tile.w-width+1)/2,116);
                tile.glow(10.4f,.48f);
            }
        }
        if(x+g.w>2048) { x=0; y+=row+1; row=0; }
        require(y+g.h<=1024,tr(L"字形超出图集。",L"Font atlas is full."));
        atlas.paste(tile,x*4,y*4);
        g.x=x; g.y=y;
        blocks[4].append(reinterpret_cast<const char*>(&g),sizeof(g));
        x+=g.w+1; row=std::max(row,int(g.h));
    }
    uint16_t dimensions[]={2048,1024};
    memcpy(&blocks[2][4],dimensions,4);
    blocks[5]=string(" \0\0\0 \0\0\0\0\0",10);
    string font="BMF\x03";
    for(int id=1;id<=5;id++) {
        uint32_t n=blocks[id].size();
        font+=char(id); font.append(reinterpret_cast<char*>(&n),4); font+=blocks[id];
    }
    writeFile(dest/L"Myriad Pro Light.fnt",font);
    atlas.save(dest/L"Myriad Pro Light_0.png");
    p.step(tr(L"高清字库",L"Font atlas"));
}
