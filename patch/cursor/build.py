"""Build the patched 32-bit SDL library from SDL 2.0.12."""

import hashlib
import os
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path
from urllib.request import urlopen

HERE = Path(__file__).resolve().parent
WORK = HERE.parents[1] / ".work"
SRC = WORK / "SDL2-2.0.12"
BUILD = WORK / "sdl-build"
ARCHIVE = WORK / "SDL2-2.0.12.tar.gz"
DIGEST = "349268f695c02efbc9b9148a70b85e58cefbbf704abd3e91be654db7f1e2c863"


def prepare():
    WORK.mkdir(exist_ok=True)
    if not ARCHIVE.exists():
        with urlopen("https://www.libsdl.org/release/" + ARCHIVE.name, timeout=60) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != DIGEST:
            raise ValueError("SDL 源码包与指定版本不符")
        ARCHIVE.write_bytes(data)
    with tarfile.open(ARCHIVE) as archive:
        if not (SRC / "CMakeLists.txt").exists():
            archive.extractall(WORK, filter="data")

        # Always apply edits to the upstream file to keep rebuilds idempotent.
        def edit(name, *changes):
            path = SRC / "src" / name
            revised = archive.extractfile(path.relative_to(WORK).as_posix()).read()
            for old, new in changes:
                if revised.count(old.encode()) != 1:
                    raise ValueError(f"SDL 源码不匹配，未找到唯一的 {old}")
                revised = revised.replace(old.encode(), new.encode())
            # Ninja does not track the font and license referenced by the resource script.
            if path.suffix == ".rc" or path.read_bytes() != revised:
                path.write_bytes(revised)

        edit("video/windows/SDL_windowsopengl.c",
             ('#include "SDL_opengl.h"', '#include "SDL_opengl.h"\n#include "eufloria_cursor.h"'),
             ("    /* Choose and set the closest available pixel format */", """    /* Eufloria HD: use the selected MSAA level when available. */
    if (!_this->gl_config.multisamplebuffers && !_this->gl_config.multisamplesamples) {
        iAttr[0] = WGL_SAMPLE_BUFFERS_ARB;
        iAttr[1] = 1;
        iAttr[2] = WGL_SAMPLES_ARB;
        iAttr[3] = Eufloria_Samples(window);
        iAttr[4] = 0;
    }"""),
             ("    /* App said \"don't care about accel\" and FULL accel failed. Try NO. */",
              """    if (!pixel_format && *iAttr && iAttr[3] == 4) {
        iAttr[3] = 2;
        pixel_format = WIN_GL_ChoosePixelFormatARB(_this, iAttribs, fAttribs);
    }
    if (!pixel_format && *iAttr) {
        *iAttr = 0;
        pixel_format = WIN_GL_ChoosePixelFormatARB(_this, iAttribs, fAttribs);
    }"""),
             ("    if (!SwapBuffers(hdc))", "    Eufloria_DrawCursor(window);\n    if (!SwapBuffers(hdc))"),
             ('        return WIN_SetError("SwapBuffers()");\n    }',
              '        return WIN_SetError("SwapBuffers()");\n    }\n    Eufloria_ApplyDisplay(window);'))
        edit("file/SDL_rwops.c", ("#elif defined(__WIN32__)\n    rwops = SDL_AllocRW();", """#elif defined(__WIN32__)
    /* Read translated art without changing the game's resource names. */
    {
        extern int Eufloria_English;
        const char *name = SDL_strrchr(file, '/');
        const char *back = SDL_strrchr(file, '\\\\');
        if (back && (!name || back > name)) name = back;
        if (Eufloria_English && name && mode[0] == 'r' &&
            ((!SDL_strncasecmp(name+1, "Mouse_", 6) && name-file >= 9 && !SDL_strncasecmp(name-9, "Tutorials", 9)) ||
             !SDL_strcasecmp(name+1, "hud_button_ok.png") || !SDL_strcasecmp(name+1, "hud_button_sendall.png"))) {
            char path[1024];
            if (SDL_strlen(file) + 4 <= sizeof(path)) {
                SDL_snprintf(path, sizeof(path), "%.*sEN_%s", (int)(name-file+1), file, name+1);
                rwops = SDL_RWFromFile(path, mode);
                if (rwops) return rwops;
                SDL_ClearError();
            }
        }
    }
    rwops = SDL_AllocRW();"""))
        edit("video/windows/SDL_windowsmouse.h", ("extern HCURSOR SDL_cursor;", """extern HCURSOR SDL_cursor;
extern int Eufloria_CursorMode;
extern HCURSOR Eufloria_LoadArrow(void);
extern int Eufloria_Input(SDL_Window *, HWND, UINT, WPARAM, LPARAM);

/* Eufloria HD: only the active OpenGL client area uses the in-frame arrow. */
static SDL_INLINE HCURSOR Eufloria_ClientCursor(SDL_Window *window)
{
    return Eufloria_CursorMode && window && (window->flags & SDL_WINDOW_OPENGL) && (window->flags & SDL_WINDOW_INPUT_FOCUS)
        ? NULL : SDL_cursor;
}"""))
        edit("video/windows/SDL_windowsmouse.c",
             ("cursor->driverdata = LoadCursor(NULL, IDC_ARROW);", "cursor->driverdata = Eufloria_LoadArrow();"),
             ("SetCursor(SDL_cursor);", "SetCursor(Eufloria_ClientCursor(SDL_GetMouseFocus()));"))
        edit("video/windows/SDL_windowsevents.c",
             ("SetCursor(SDL_cursor);", "SetCursor(Eufloria_ClientCursor(data->window));"),
             ("#ifdef WMMSG_DEBUG\n    {\n        char message[1024];", """    if (Eufloria_Input(data->window, hwnd, msg, wParam, lParam)) return 0;

#ifdef WMMSG_DEBUG
    {
        char message[1024];"""))
        # Windows dialog callbacks use stdcall on x86.
        edit("video/windows/SDL_windowsmessagebox.c",
             ("static INT_PTR MessageBoxDialogProc(", "static INT_PTR CALLBACK MessageBoxDialogProc("))
        edit("main/windows/version.rc",
             ('#include "winresrc.h"', f'''#include "winresrc.h"
106 RCDATA "{(WORK / 'menu.ttf').as_posix()}"
107 RCDATA "{(HERE.parent / 'NotoSansSC-OFL.txt').as_posix()}"'''),
             ('"FileDescription", "SDL\\0"',
             '"FileDescription", "SDL 2.0.12 - Eufloria HD cursor and MSAA mod\\0"'))
    for name in ("eufloria_cursor.h", "orders.h", "options.h"):
        shutil.copyfile(HERE / name, SRC / "src/video/windows" / name)


def build():
    prepare()
    compiler = "i686-w64-mingw32-clang"
    os.environ["PATH"] = str(Path(sys.executable).parent) + os.pathsep + os.environ["PATH"]
    if not shutil.which(compiler):
        packages = Path(os.environ["LOCALAPPDATA"]) / "Microsoft/WinGet/Packages"
        tool = next(packages.glob(f"MartinStorsjo.LLVM-MinGW*/**/bin/{compiler}.exe"), None)
        if not tool:
            raise RuntimeError("请将 LLVM-MinGW 的 bin 目录加入 PATH")
        os.environ["PATH"] = str(tool.parent) + os.pathsep + os.environ["PATH"]
    subprocess.run(["cmake", "-S", SRC, "-B", BUILD, "-G", "Ninja",
                    "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_C_COMPILER={compiler}",
                    "-DCMAKE_RC_COMPILER=i686-w64-mingw32-windres", "-DCMAKE_COMPILER_IS_MINGW=ON",
                    f'-DCMAKE_C_FLAGS="-ffile-prefix-map={SRC.as_posix()}=SDL2"',
                    "-DSDL_STATIC=OFF", "-DSDL_SHARED=ON",
                    "-DCMAKE_SHARED_LINKER_FLAGS=-static -s -lopengl32 -Wl,--no-insert-timestamp"],
                   check=True)
    subprocess.run(["cmake", "--build", BUILD, "--target", "SDL2", "-j", "8"], check=True)


if __name__ == "__main__":
    build()
