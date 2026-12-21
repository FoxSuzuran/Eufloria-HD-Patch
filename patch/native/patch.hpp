#pragma once
#include <windows.h>
#include <objbase.h>
#include <exception>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <thread>
#include <vector>
#include "generated.hpp"

namespace fs = std::filesystem;
using Path = fs::path;
using std::wstring, std::wstring_view, std::string, std::to_wstring, std::vector;
using Bytes = std::span<const unsigned char>;
inline constexpr auto exeName = L"EufloriaHD.exe", backupName = L"EufloriaHD.Patch.backup",
                      statusName = L"EufloriaHD.Patch.txt", workName = L".eufloria-patch-work";
inline bool english;
inline const wchar_t* tr(const wchar_t* zh, const wchar_t* en) { return english ? en : zh; }
inline void require(bool ok, const wstring& message) { if (!ok) throw message; }
inline void check(HRESULT hr) {
    if (FAILED(hr)) throw wstring(tr(L"Windows 组件错误 ", L"Windows component error ")) + to_wstring(hr);
}
struct Com {
    Com() { check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); }
    ~Com() { CoUninitialize(); }
};
inline Bytes resource(int id) {
    auto r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    auto ptr = r ? LockResource(LoadResource(nullptr,r)) : nullptr;
    require(ptr, tr(L"安装包不完整。",L"Incomplete installer."));
    return {static_cast<const unsigned char*>(ptr), SizeofResource(nullptr,r)};
}
inline string data(int id) {
    auto b = resource(id);
    return {reinterpret_cast<const char*>(b.data()),b.size()};
}
string utf8(wstring_view text);
wstring wide(std::string_view text);
string readFile(const Path& file);
void writeFile(const Path& file, std::string_view bytes);
Path findGame();
struct Detection { bool supported = false, backup = false, interrupted = false; wstring installed; };
Detection detect(const Path& game);
struct Progress {
    std::atomic_bool cancelled{};
    std::function<void(int,const wstring&)> show;
    int done = 0, total = 1;
    std::mutex lock;
    void poll() const { if (cancelled) throw wstring(tr(L"已取消。",L"Cancelled.")); }
    void step(const wstring& what, int count = 1) {
        std::lock_guard guard(lock);
        poll();
        done += count;
        show(std::min(98, done*98/total),what);
    }
};
enum class Mode { install, rebuild, restore, recover };
wstring apply(Path game, Mode mode, Progress& p);
void selfTest();
