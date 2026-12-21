#include "images.hpp"
#include <bcrypt.h>
#include <sstream>

string utf8(wstring_view s) {
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    require(n || s.empty(),L"Unicode");
    string out(n,0);
    if(n) WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr);
    return out;
}
wstring wide(std::string_view s) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    require(n || s.empty(),L"UTF-8");
    wstring out(n,0);
    if(n) MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),n);
    return out;
}
string readFile(const Path& file) {
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    require(size>=0 && size<128*1024*1024,tr(L"无法读取 · ",L"Cannot read · ")+file.filename().wstring());
    string bytes(size_t(size),0);
    in.seekg(0); in.read(bytes.data(),size);
    require(in.good(),tr(L"读取失败 · ",L"Read failed · ")+file.filename().wstring());
    return bytes;
}
void writeFile(const Path& file,std::string_view bytes) {
    std::ofstream out(file,std::ios::binary);
    out.write(bytes.data(),bytes.size()); out.close();
    require(out.good(),tr(L"写入失败 · ",L"Write failed · ")+file.filename().wstring());
}
static bool supported(string& exe,bool patch=false) {
    if(exe.size()!=2947584) return false;
    for(auto& e:edits) {
        if(e.offset+e.size>exe.size() || memcmp(exe.data()+e.offset,e.before,e.size)) return false;
        if(patch) memcpy(exe.data()+e.offset,e.after,e.size);
    }
    return true;
}
static void runtime(const Path& src,const Path& dest) {
    auto exe=readFile(src/exeName);
    require(supported(exe,true),tr(L"请使用 Steam 版 1.2.1.531。",L"Steam 1.2.1.531 is required."));
    Path file=dest/exeName;
    writeFile(file,exe);
    auto manifest=FindResourceW(nullptr,MAKEINTRESOURCEW(1),RT_MANIFEST);
    auto handle=BeginUpdateResourceW(file.c_str(),FALSE);
    require(handle,L"BeginUpdateResource");
    BOOL ok=UpdateResourceW(handle,RT_MANIFEST,MAKEINTRESOURCEW(1),1033,
                          LockResource(LoadResource(nullptr,manifest)),SizeofResource(nullptr,manifest));
    require(EndUpdateResourceW(handle,!ok) && ok,tr(L"无法写入 DPI 设置。",L"Could not write DPI settings."));
    writeFile(dest/L"SDL2.dll",data(101));
}
Path findGame() {
    wchar_t buf[32768]{};
    GetModuleFileNameW(nullptr,buf,std::size(buf));
    vector<Path> roots={Path(buf).parent_path(),fs::current_path()};
    DWORD len=sizeof(buf);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",RRF_RT_REG_SZ,nullptr,buf,&len)==ERROR_SUCCESS) {
        Path apps=Path(buf)/L"steamapps";
        roots.push_back(apps/L"common/Eufloria HD");
        try {
            std::istringstream libraries(readFile(apps/L"libraryfolders.vdf"));
            string line;
            while(std::getline(libraries,line)) {
                auto key=line.find("\"path\"");
                if(key==string::npos) continue;
                auto l=line.find('"',key+6),r=line.rfind('"');
                if(l<r) roots.push_back(Path(wide(line.substr(l+1,r-l-1))).lexically_normal()/L"steamapps/common/Eufloria HD");
            }
        } catch(...) { /* Steam can be installed without a library index. */ }
    }
    roots.emplace_back(L"C:/Program Files (x86)/Steam/steamapps/common/Eufloria HD");
    for(auto& dir:roots) {
        std::error_code ec;
        if(fs::is_regular_file(dir/exeName,ec)) return dir.make_preferred();
    }
    return {};
}
static std::set<string> records(const Path& path,wstring& installed) {
    std::set<string> lines;
    if(!fs::is_regular_file(path)) return lines;
    std::istringstream input(readFile(path));
    string line;
    while(std::getline(input,line)) {
        if(line.ends_with('\r')) line.pop_back();
        if(line.starts_with("Patch ")) installed=wide(line.substr(6,line.find(' ',6)-6));
        else lines.insert(line);
    }
    return lines;
}
Detection detect(const Path& game) {
    Detection d;
    if(game.empty()) return d;
    try {
        d.interrupted=fs::exists(game/workName/L"pending");
        auto backup=game/backupName;
        d.backup=fs::is_regular_file(backup/L"original.txt");
        auto bytes=readFile((d.backup?backup:game)/exeName);
        d.supported=fs::is_regular_file(game/exeName) && supported(bytes);
        records(game/statusName,d.installed);
    } catch(...) { d.supported=false; }
    return d;
}

// Match the size and nanosecond timestamps written by the previous installer.
static string record(const Path& root,const Path& file) {
    WIN32_FILE_ATTRIBUTE_DATA info{};
    require(GetFileAttributesExW((root/file).c_str(),GetFileExInfoStandard,&info),
            tr(L"缺少文件 · ",L"Missing file · ")+file.wstring());
    auto ft=info.ftLastWriteTime;
    auto ns=(((int64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime)-116444736000000000LL)*100;
    return std::to_string((uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow)+" "+std::to_string(ns)+" "+file.generic_string();
}
static void checkSDL(const Path& file) {
    auto bytes=readFile(file);
    BYTE digest[32];
    require(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,reinterpret_cast<BYTE*>(bytes.data()),ULONG(bytes.size()),digest,32)==0,L"SHA-256");
    string hex;
    for(auto v:digest) { hex+="0123456789abcdef"[v/16];hex+="0123456789abcdef"[v%16]; }
    require(hex=="ce15334fe253ff38b887214f57bc76a7d4286a346ad09e909f21c4a640003f86",
            tr(L"请先还原 Steam 版 SDL2.dll。",L"Restore the original Steam SDL2.dll first."));
}
static void safe(const Path& root,const Path& file) {
    auto full=root;
    for(const auto& part:file) {
        full/=part;
        auto a=GetFileAttributesW(full.c_str());
        require(a==INVALID_FILE_ATTRIBUTES || !(a&FILE_ATTRIBUTE_REPARSE_POINT),
                tr(L"请移除链接 · ",L"Unexpected link · ")+full.wstring());
    }
}
static void moveFile(const Path& from,const Path& to) {
    require(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),
            tr(L"文件被占用或不可写 · ",L"File in use or read-only · ")+to.filename().wstring());
}
using Files=vector<Path>;
static void copyExact(const Path& source,const Path& dest) {
    fs::create_directories(dest.parent_path());
    fs::copy_file(source,dest,fs::copy_options::overwrite_existing);
    // The installation record uses this time to distinguish player edits.
    fs::last_write_time(dest,fs::last_write_time(source));
}
static void copy(const Path& from,const Path& to,const Path& name) {
    copyExact(from/name,to/name);
}
struct Assets {
    Files text={L"res/lang.csv",L"res/Myriad Pro Light.fnt",L"res/Myriad Pro Light_0.png"};
    Files ui={L"res/EufloriaTitle.png"},art,extra,core={exeName,L"SDL2.dll"};
    Files original,all;
    Assets() {
        for(int i=0;i<hudCount;i++) ui.push_back(Path(L"res")/hud(icons[i].name));
        for(auto name:tutorials) {
            art.push_back(Path(L"res")/tutorial(name));
            if(hasLabels(name)) extra.push_back(Path(L"res")/tutorial(name,true));
        }
        for(auto name:illustrations) art.push_back(Path(L"res")/name);
        for(auto name:masks) ui.push_back(Path(L"res")/name);
        for(auto* list:{&text,&ui,&art,&core}) original.insert(original.end(),list->begin(),list->end());
        art.insert(art.end(),extra.begin(),extra.end());
        for(auto name:hudLabels) {
            extra.push_back(Path(L"res")/hud(name,true));
            ui.push_back(extra.back());
        }
        all=original;
        all.insert(all.end(),extra.begin(),extra.end()); all.emplace_back(statusName);
    }
};
static const Assets files;
static constexpr auto marker="Eufloria HD 1.2.1.531 patch workspace\n";

static void cleanup(const Path& work) {
    // Windows may briefly keep a deleted file open after the last move.
    for(int attempt=0;;attempt++) {
        std::error_code error;
        fs::remove_all(work,error);
        if(!error) return;
        if(error.value()!=ERROR_DIR_NOT_EMPTY || attempt==3)
            throw fs::filesystem_error("Cleanup",work,error);
        Sleep(50);
    }
}

// The journal is published only after every rollback copy is complete.
static void recover(const Path& game) {
    auto work=game/workName;
    safe(game,workName);
    if(!fs::exists(work)) return;
    safe(work,L"owner");
    require(readFile(work/L"owner")==marker,tr(L"临时文件夹冲突。",L"Working directory already in use."));
    safe(work,L"pending");
    if(fs::exists(work/L"pending")) {
        std::istringstream journal(readFile(work/L"pending"));
        string line;
        while(std::getline(journal,line)) {
            require(line.starts_with("+ ") || line.starts_with("- "),L"Invalid journal");
            auto it=std::find_if(files.all.begin(),files.all.end(),[&](const Path& f){return f.generic_string()==line.substr(2);});
            require(it!=files.all.end(),L"Invalid filename");
            const auto& name=*it;
            safe(game,name); safe(work,Path(L"before")/name);
            // An atomic move consumes the staged file. Unmoved targets are still intact.
            safe(work,Path(L"ready")/name);
            if(fs::exists(work/L"ready"/name)) continue;
            if(line[0]=='+') {
                safe(work,L"rollback");
                if(fs::exists(game/name) && record(game,name)==record(work/L"before",name)) continue;
                copyExact(work/L"before"/name,work/L"rollback");
                moveFile(work/L"rollback",game/name);
            } else {
                require(name==statusName || std::find(files.extra.begin(),files.extra.end(),name)!=files.extra.end(),L"Unexpected rollback entry");
                fs::remove(game/name);
            }
        }
        fs::remove(work/L"pending");
    }
    cleanup(work);
}
static void closed(const Path& game) {
    auto h=CreateFileW((game/exeName).c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    require(h!=INVALID_HANDLE_VALUE,tr(L"请退出游戏，并确认游戏目录可写。",L"Close the game and check folder permissions."));
    CloseHandle(h);
}

wstring apply(Path game,Mode mode,Progress& p) {
    require(!game.empty() && fs::is_regular_file(game/exeName),tr(L"请选择游戏安装目录。",L"Select your game folder."));
    game=fs::canonical(game);
    auto work=game/workName, staged=work/L"ready";
    auto mutex=CreateMutexW(nullptr,FALSE,L"Local\\EufloriaHD-Patch-Installer");
    struct Guard { HANDLE h; ~Guard(){ if(h) CloseHandle(h); } } guard{mutex};
    require(mutex && GetLastError()!=ERROR_ALREADY_EXISTS,tr(L"另一份安装器正在工作。",L"Another installer is running."));
    safe(game,backupName);
    closed(game);
    recover(game);
    if(mode==Mode::recover) return tr(L"已恢复到上次操作前的状态。",L"The previous operation was rolled back.");
    auto backup=game/backupName;
    safe(backup,L"original.txt");
    for(auto& f:files.all) { safe(game,f); safe(backup,f); }
    bool restore=mode==Mode::restore, fresh=!fs::exists(backup);
    require(!restore || !fresh,tr(L"找不到备份。",L"No backup found."));
    if(!fresh) require(readFile(backup/L"original.txt").find("Steam 1.2.1.531")==0,tr(L"原版备份不完整。",L"Incomplete backup."));
    auto src=fresh?game:backup;
    auto base=readFile(src/exeName);
    require(supported(base),tr(L"需要 Steam 原版 1.2.1.531。",L"Expected Steam version 1.2.1.531."));
    wstring installed;
    auto history=records(game/statusName,installed);
    if(fresh) checkSDL(game/L"SDL2.dll");
    const auto& originals=files.original;
    std::set<Path> changed;
    for(auto& f:originals) {
        auto original=src/f;
        require(fs::is_regular_file(original),tr(L"缺少备份 · ",L"Missing source · ")+f.wstring());
        if(!fresh && !history.contains(record(game,f))) {
            require(readFile(game/f)==readFile(original),tr(L"请先另存已修改的文件 · ",L"Back up your modified file first · ")+f.wstring());
            changed.insert(f);
        }
    }
    for(auto& f:files.extra) {
        if(!fs::exists(game/f)) changed.insert(f);
        else require(!fresh && history.contains(record(game,f)),tr(L"请先另存同名文件 · ",L"File already exists · ")+f.wstring());
    }
    require(fs::space(game).available>=384ULL*1024*1024,tr(L"请预留 384 MiB 可用空间。",L"Please free up 384 MiB of disk space."));
    Files targets;
    auto add=[&](const Files& names) { targets.insert(targets.end(),names.begin(),names.end()); };
    string revisions;
    auto need=[&](string key,const char* value,const Files& names) {
        string rev="@"+key+" "+value;
        revisions+=rev+"\n";
        bool build=mode==Mode::rebuild || fresh || !history.contains(rev) ||
            std::any_of(names.begin(),names.end(),[&](auto& f){return changed.contains(f);});
        if(build && !restore) add(names);
        return build;
    };
    bool core=need("game",gameRevision,files.core),text=need("text",textRevision,files.text),
         ui=need("ui",uiRevision,files.ui),art=need("art",artRevision,files.art);
    if(restore) {
        add(originals);
        for(auto& f:files.extra) if(fs::exists(game/f)) targets.push_back(f);
    }
    p.total=restore?2:2+core+text+ui+art*int(std::size(illustrations)+std::size(tutorials));
    p.step(tr(L"检查原版和备份",L"Checking game and backup"));
    fs::create_directory(work);
    writeFile(work/L"owner",marker);
    try {
        fs::create_directories(staged/L"res/Hud"); fs::create_directories(staged/L"res/Tutorials");
        if(restore) {
            for(auto& f:originals) { p.poll(); copy(backup,staged,f); }
        } else {
            if(core) { runtime(src,staged); p.step(tr(L"游戏组件",L"Game components")); }
            if(text) makeFont(src/L"res",staged/L"res",p);
            if(ui) makeInterface(src/L"res",staged/L"res",p);
            if(art) makeArt(src/L"res",staged/L"res",p);
            string status="Patch "+utf8(version)+"\n";
            for(auto& f:files.all) if(f!=statusName) {
                bool stagedFile=std::find(targets.begin(),targets.end(),f)!=targets.end();
                status+=record(stagedFile?staged:game,f)+"\n";
            }
            writeFile(staged/statusName,status+revisions);
        }
        closed(game);
        if(fresh) {
            for(auto& f:originals) copy(game,work/L"original",f);
            writeFile(work/L"original/original.txt","Steam 1.2.1.531\n");
            fs::rename(work/L"original",backup);
        }
        targets.push_back(statusName);
        string journal;
        for(auto& f:targets) {
            bool present=fs::exists(game/f);
            if(present) copy(game,work/L"before",f);
            journal+=(present?"+ ":"- ")+f.generic_string()+"\n";
        }
        writeFile(work/L"journal",journal);
        p.step(restore?tr(L"还原原版",L"Restoring originals"):tr(L"写入游戏目录",L"Applying patch"));
        moveFile(work/L"journal",work/L"pending");
        for(auto& f:targets) {
            if(fs::exists(staged/f)) moveFile(staged/f,game/f);
            else if(restore) fs::remove(game/f);
            else throw f.wstring();
        }
        fs::remove(work/L"pending");
    } catch(...) {
        recover(game);
        throw;
    }
    cleanup(work);
    if(restore) return tr(L"已还原原版。",L"Original files restored.");
    return tr(L"安装完成。",L"Installation complete.");
}
