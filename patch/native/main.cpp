#include "images.hpp"
#include <shellapi.h>

wstring failure() {
    try { throw; }
    catch(const wstring& message) {return message;}
    catch(const fs::filesystem_error& e) {return wstring(tr(L"文件操作失败 · ",L"File operation failed · "))+e.path1().filename().wstring()+L" ("+to_wstring(e.code().value())+L")";}
    catch(const std::exception& e) {return wide(e.what());}
    catch(...) {return tr(L"操作失败。",L"Operation failed.");}
}
int gui();
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    english=PRIMARYLANGID(GetUserDefaultUILanguage())!=LANG_CHINESE;
    Path log;
    try {
        Com com;
        if(argc==1) { LocalFree(argv); return gui(); }
        Path game=findGame();
        wstring mode=argv[1];
        for(int i=2;i<argc;i++) {
            wstring option=argv[i];
            if(option==L"--game" && i+1<argc) game=argv[++i];
            else if(option==L"--log" && i+1<argc) log=argv[++i];
            else throw wstring(L"Invalid argument: ")+option;
        }
        LocalFree(argv);
        Progress p;
        p.show=[&](int n,const wstring& s){ if(!log.empty()) writeFile(log,utf8(to_wstring(n)+L"% "+s)); };
        wstring message;
        if(mode==L"self-test") { selfTest(); message=L"OK"; }
        else {
            require(mode==L"install" || mode==L"restore" || mode==L"rebuild" || mode==L"recover",L"install | restore | rebuild | recover");
            message=apply(game,mode==L"restore"?Mode::restore:mode==L"rebuild"?Mode::rebuild:mode==L"recover"?Mode::recover:Mode::install,p);
        }
        if(!log.empty()) writeFile(log,utf8(message));
        return 0;
    } catch(...) {
        auto error=failure();
        if(argc==1) MessageBoxW(nullptr,error.c_str(),L"Eufloria HD Patch",MB_ICONERROR);
        if(!log.empty()) { try {writeFile(log,utf8(error));} catch(...) {} }
        return 1;
    }
}
void selfTest() {
    Fonts fonts;
    fonts.weight(385);
    require(FT_Get_Char_Index(fonts.zh,L'树') && resource(106).size()>0,L"Font test failed");
    Image input=Image::embedded(201).resize(16,16);
    auto art=upscale(input,.65f);
    require(art.w==64 && art.h==64 && data(101).starts_with("MZ") && data(104).find("Dummy\tDummy")!=string::npos,L"Resource test failed");
}
