/* Share one settings panel between the main and pause menus. */
#include <windowsx.h>
#include "../../events/SDL_mouse_c.h"

static WCHAR settings[MAX_PATH];
static int panel, row, block_up, mode_changed, entry_focus;
static int quality, startup_quality, display_change, display_error;
int Eufloria_English;
#include "orders.h"

enum { LANGUAGE, DISPLAY_MODE, RESOLUTION, QUALITY, CURSOR_STYLE, QUICK, BOX, BACK, ROWS };
enum { PREVIOUS_SIZE = -1, NEXT_SIZE = 1, SWITCH_MODE = 2 };
enum { PANEL_WIDTH = 680, PANEL_HEIGHT = 752, ROW_TOP = -280, ROW_STEP = 72, ROW_HEIGHT = 62 };
enum { NO_MENU, MAIN_MENU, PAUSE_MENU };
#define LOCAL(zh,en) (Eufloria_English ? L##en : L##zh)

static void init_options(void)
{
    DWORD length = GetModuleFileNameW(NULL, settings, MAX_PATH);
    HMODULE sdl = GetModuleHandleW(L"SDL2.dll");
    HRSRC font = FindResourceW(sdl, MAKEINTRESOURCEW(106), MAKEINTRESOURCEW(10));
    DWORD count;
    int mode;
    if (font) AddFontMemResourceEx(LockResource(LoadResource(sdl, font)), SizeofResource(sdl, font), NULL, &count);
    Eufloria_English = PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_CHINESE;
    Eufloria_InitOrders();
    if (!length || length >= MAX_PATH) { settings[0] = 0; return; }
    while (length && settings[length-1] != L'\\') --length;
    if (!length || length + 24 >= MAX_PATH) { settings[0] = 0; return; }
    SDL_wcslcpy(settings+length, L"EufloriaHD.Patch.ini", MAX_PATH-length);
    mode = GetPrivateProfileIntW(L"Patch", L"Cursor", 0, settings);
    Eufloria_CursorMode = mode >= 0 && mode <= 2 ? mode : 0;
    quick_send = GetPrivateProfileIntW(L"Patch", L"QuickSend", 1, settings) == 1;
    box_select = GetPrivateProfileIntW(L"Patch", L"BoxSelect", 1, settings) == 1;
    Eufloria_English = GetPrivateProfileIntW(L"Patch", L"English", Eufloria_English, settings) == 1;
    mode = GetPrivateProfileIntW(L"Patch", L"Quality", 0, settings);
    startup_quality = quality = mode >= 0 && mode <= 2 ? mode : 0;
}

/* The window pixel format fixes the MSAA level at creation. */
static int Eufloria_Samples(SDL_Window *window)
{
    if (!settings[0]) init_options();
    if (quality) return quality == 1 ? 2 : 4;
    return window->w * window->h > 2560*1440 ? 2 : 4;
}

/* Both language columns share a font atlas. */
static void apply_language(Object app)
{
    Object dict = field(app, 0xa8);
    if (dict && number(dict, 8) == 2 && field(dict, 0x28) && number(dict, 0x24) != Eufloria_English)
        *(int *)(dict + 0x24) = Eufloria_English;
}

typedef struct {
    int kind, w, h, x, y, width, height, quit, fullscreen;
    int *selected;
    float opacity;
} Menu;

static Menu current_menu(SDL_Window *window)
{
    Menu m = {0};
    Object app = field(image_base, 0x131294), loop, title, game, pause, quit;
    float scale;
    if (!app || field(app, 0) != image_base + 0x110f68 || !field(app, 0xc)) return m;
    loop = field(app, 0x24);
    title = field(loop, 0);
    game = field(loop, 4);
    if (title && !game && field(title, 0) == image_base + 0x114604) {
        apply_language(app);
        if (number(title, 0x389c) || number(title, 0x10) || field(title, 0x14) != title+0x280) return m;
        m.kind = MAIN_MENU;
        m.selected = (int *)(title + 0x280 + 0x60);
        m.quit = 7;
        quit = title + 0x280 + 0x124 + m.quit*16;
        m.opacity = 1;
    } else if (game && number(game, 0xc) == 2 && game[0x50]) {
        pause = field(game, 0x3c);
        if (!pause || !pause[4] || number(pause, 0x10) != -1 || field(pause, 0x30c) ||
            pause[0x310] || pause[0x311] || pause[0x312] || pause[0x313]) return m;
        m.kind = PAUSE_MENU;
        m.selected = (int *)(pause + 8);
        m.quit = 5;
        quit = pause + 0x348 + m.quit*16;
        m.opacity = coord(pause, 0x320);
    } else return m;
    SDL_GetWindowSize(window, &m.w, &m.h);
    m.fullscreen = (window->flags & SDL_WINDOW_FULLSCREEN) != 0;
    /* Center the new row between Help and Quit, including the seven-pixel margins. */
    scale = coord(quit,12)/48;
    if (scale <= 0 || coord(quit,4) - coord(quit-16,4) < 140*scale) {
        m.kind = NO_MENU;
        return m;
    }
    m.width = (int)(coord(quit,8) + 14*scale + 0.5f);
    m.height = (int)(62*scale + 0.5f);
    m.x = (m.w-m.width)/2;
    m.y = (int)((coord(quit,4) + coord(quit-16,4))*0.5f - 7*scale + 0.5f);
    return m;
}

static int over_entry(Menu m, int x, int y)
{
    return m.kind && x >= m.x && x < m.x+m.width && y >= m.y && y < m.y+m.height;
}

/* Cycle through 16:9 and desktop-aspect sizes that fit in the work area. */
static void window_size(SDL_Window *window, int display, SDL_Rect area, int change, int *w, int *h)
{
    SDL_DisplayMode mode, desktop;
    int i, count = SDL_GetNumDisplayModes(display);
    int current = window->w*window->h, best = 0;
    RECT frame = {0};
    int max_w, max_h;
    AdjustWindowRectEx(&frame,WS_OVERLAPPEDWINDOW,FALSE,0);
    max_w = area.w - (frame.right-frame.left);
    max_h = area.h - (frame.bottom-frame.top);
    if (change == SWITCH_MODE && window->windowed.w > 0 && window->windowed.h > 0 &&
        window->windowed.w <= max_w && window->windowed.h <= max_h) {
        *w = window->windowed.w;
        *h = window->windowed.h;
        return;
    }
    if (change == SWITCH_MODE) change = PREVIOUS_SIZE;
    if (SDL_GetDesktopDisplayMode(display,&desktop)) SDL_zero(desktop);
    for (i=0; i<count; ++i) {
        int size;
        if (SDL_GetDisplayMode(display,i,&mode) || mode.w > max_w || mode.h > max_h ||
            mode.w < 960 || mode.h < 540 || (mode.h < 720 && max_h >= 720)) continue;
        if (mode.w*9 != mode.h*16 && mode.w*desktop.h != mode.h*desktop.w) continue;
        size = mode.w*mode.h;
        if ((size-current)*change <= 0 && !(window->flags & SDL_WINDOW_FULLSCREEN)) continue;
        if (!best || (size-best)*change < 0) {
            best = size;
            *w = mode.w;
            *h = mode.h;
        }
    }
    /* Remote desktops may expose a single mode. */
    if (!best && (window->flags & SDL_WINDOW_FULLSCREEN)) {
        *w = max_w*4/5;
        *h = max_h*4/5;
    }
}

/* Defer resizing until after the frame to avoid reentering the window procedure. */
static void Eufloria_ApplyDisplay(SDL_Window *window)
{
    int change = display_change, display, w = 0, h = 0;
    Object renderer;
    SDL_Rect area;
    SDL_Event event;
    if (!change) return;
    display_change = 0;
    display_error = mode_changed = 1;
    renderer = field(field(image_base,0x1313b8),0xc);
    display = SDL_GetWindowDisplayIndex(window);
    if (!renderer || field(renderer,4) != (Object)window || display < 0 ||
        SDL_GetDisplayUsableBounds(display,&area)) return;
    if (change != SWITCH_MODE || (window->flags & SDL_WINDOW_FULLSCREEN))
        window_size(window,display,area,change,&w,&h);
    if (SDL_SetWindowFullscreen(window,w ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    if (w) {
        SDL_RestoreWindow(window);
        SDL_SetWindowSize(window,w,h);
        SDL_SetWindowPosition(window,area.x+(area.w-w)/2,area.y+(area.h-h)/2);
    }
    /* The game saves the fullscreen flag and processes only RESIZED events. */
    *(int *)(renderer+0x64) = (window->flags & SDL_WINDOW_FULLSCREEN) != 0;
    SDL_zero(event);
    event.type = SDL_WINDOWEVENT;
    event.window.windowID = window->id;
    event.window.event = SDL_WINDOWEVENT_RESIZED;
    SDL_GetWindowSize(window,&event.window.data1,&event.window.data2);
    display_error = SDL_PushEvent(&event) != 1;
}

static void toggle_option(int index, int step)
{
    static const WCHAR *keys[] = { L"English", NULL, NULL, L"Quality", L"Cursor", L"QuickSend", L"BoxSelect" };
    static const WCHAR *values[] = { L"0", L"1", L"2" };
    int value;
    display_error = 0;
    mode_changed = 1;
    switch (index) {
    case LANGUAGE:
        value = Eufloria_English = !Eufloria_English;
        apply_language(field(image_base, 0x131294));
        break;
    case DISPLAY_MODE: display_change = SWITCH_MODE; return;
    case RESOLUTION: display_change = step; return;
    case QUALITY: value = quality = (quality+step+3)%3; break;
    case CURSOR_STYLE:
        value = Eufloria_CursorMode = (Eufloria_CursorMode + step + 3) % 3;
        SDL_SetCursor(NULL);
        break;
    case QUICK: value = quick_send = !quick_send; break;
    case BOX: value = box_select = !box_select; break;
    default: panel = 0; return;
    }
    if (settings[0]) WritePrivateProfileStringW(L"Patch", keys[index], values[value], settings);
}

static float panel_scale(int w, int h)
{
    return SDL_min(w / 720.0f, SDL_min(h / 800.0f, SDL_max(0.85f, h / 1080.0f)));
}

static int option_at(int w, int h, int x, int y)
{
    float scale = panel_scale(w,h);
    float local_y;
    if (scale <= 0 || SDL_abs(x-w/2) > 310*scale) return -1;
    local_y = (y-h/2)/scale - ROW_TOP;
    if (local_y < 0 || local_y >= ROWS*ROW_STEP || (int)local_y%ROW_STEP >= ROW_HEIGHT) return -1;
    return (int)local_y / ROW_STEP;
}

static int menu_key(Menu m, WPARAM key)
{
    if (panel) {
        if (key == VK_ESCAPE) panel = 0;
        if (key == VK_UP || key == VK_DOWN) row = (row + (key == VK_UP ? ROWS-1 : 1)) % ROWS;
        if (key == VK_RETURN || key == VK_SPACE || key == VK_RIGHT || key == VK_LEFT)
            toggle_option(row,key == VK_LEFT ? PREVIOUS_SIZE : NEXT_SIZE);
        return 1;
    }
    if (!m.kind) return 0;
    if (entry_focus) {
        if (key == VK_RETURN || key == VK_SPACE) { panel = m.kind; row = 0; return 1; }
        if (key == VK_UP || key == VK_DOWN) {
            *m.selected = key == VK_UP ? m.quit-1 : m.quit;
            entry_focus = 0;
            return 1;
        }
    } else if ((key == VK_DOWN && *m.selected == m.quit-1) ||
               (key == VK_UP && *m.selected == m.quit)) {
        *m.selected = -1;
        entry_focus = 1;
        return 1;
    }
    return 0;
}

static int menu_mouse(Menu m, UINT msg, WPARAM key, int x, int y)
{
    int hit;
    if (!panel) {
        if (msg == WM_MOUSEMOVE) entry_focus = over_entry(m,x,y);
        if ((msg != WM_LBUTTONDOWN && msg != WM_LBUTTONDBLCLK) || !over_entry(m,x,y)) return 0;
        panel = m.kind;
        row = 0;
        block_up |= MK_LBUTTON;
        clear_orders();
        return 1;
    }
    hit = option_at(m.w, m.h, x, y);
    if (hit >= 0 && msg == WM_MOUSEMOVE) row = hit;
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
        block_up |= MK_LBUTTON;
        if (hit >= 0) {
            float dx = (x-m.w/2)/panel_scale(m.w,m.h);
            row = hit;
            toggle_option(hit, dx >= 0 && dx < 100 ? PREVIOUS_SIZE : NEXT_SIZE);
        }
    }
    if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) {
        block_up |= MK_RBUTTON;
        panel = 0;
    }
    return msg != WM_MOUSEMOVE || (key & (MK_LBUTTON | MK_RBUTTON));
}

/* Start a box on empty space so the game still handles planets, dialogs and HUD clicks. */
static int empty_space(const Scene *scene, int x, int y)
{
    Planet list[256];
    int i, n;
    Object app = field(image_base, 0x131294);
    float unit = scene->h / 1080.0f * coord(field(app, 0xc), 0x3c);
    if (y < 100*unit && (x < 340*unit || x > scene->w-110*unit)) return 0;
    if (y > scene->h-172*unit && field(scene->selector,0xe0) && SDL_abs(x-scene->w/2)<660*unit) return 0;
    if (y > scene->h-110*unit && (x < 280*unit || x > scene->w-130*unit)) return 0;
    n = planets(scene,list);
    for (i=0; i<n; ++i) {
        float dx = list[i].x-x, dy = list[i].y-y;
        if (dx*dx + dy*dy <= (float)list[i].hit * list[i].hit) return 0;
    }
    return 1;
}

int Eufloria_Input(SDL_Window *window, HWND hwnd, UINT msg, WPARAM key, LPARAM param)
{
    Scene scene;
    Menu m;
    int x, y, forced;
    if (!window || !(window->flags & SDL_WINDOW_OPENGL)) return 0;
    if (msg == WM_KILLFOCUS || msg == WM_CANCELMODE || msg == WM_DESTROY) {
        clear_orders();
        panel = block_up = entry_focus = 0;
        return 0;
    }
    if (msg == WM_CAPTURECHANGED && orders.capture) clear_orders();
    if (msg == WM_KEYDOWN) {
        if (param & (1L << 30)) return panel || entry_focus || key == VK_F8 || (orders.phase && key == 'B');
        if (key == VK_F8) { toggle_option(CURSOR_STYLE,NEXT_SIZE); return 1; }
        if (menu_key(current_menu(window), key)) return 1;
        if (key == VK_ESCAPE && orders.phase) { clear_orders(); return 1; }
        if (key == 'B' && box_select && get_scene(&scene,window) && scene.game[0x20e]) {
            int enabled = !orders.phase;
            clear_orders();
            if (enabled) { orders.phase = READY; orders.game = scene.game; }
            return 1;
        }
    }
    if (msg < WM_MOUSEFIRST || msg > WM_MOUSELAST) return 0;
    x = GET_X_LPARAM(param);
    y = GET_Y_LPARAM(param);
    if (msg == WM_LBUTTONUP && (block_up & MK_LBUTTON)) { block_up &= ~MK_LBUTTON; return 1; }
    if (msg == WM_RBUTTONUP && (block_up & MK_RBUTTON)) { block_up &= ~MK_RBUTTON; return 1; }
    /* Suppress the button bits too, or SDL will reconstruct a click from mouse motion. */
    if (msg == WM_MOUSEMOVE && (key & block_up)) return 1;
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) block_up &= ~MK_LBUTTON;
    if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) block_up &= ~MK_RBUTTON;
    m = current_menu(window);
    if (m.kind) return menu_mouse(m,msg,key,x,y);
    if (orders.phase && (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK)) {
        block_up |= MK_RBUTTON;
        clear_orders();
        return 1;
    }
    if (orders.phase == DRAGGING) {
        if (msg != WM_MOUSEMOVE && msg != WM_LBUTTONUP) return 1;
        orders.end.x = x;
        orders.end.y = y;
        if (msg == WM_LBUTTONUP) {
            int click = orders.plain && SDL_abs(x-orders.start.x)<5 && SDL_abs(y-orders.start.y)<5;
            orders.capture = NULL;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (!get_scene(&scene,window) || orders.game != scene.game) clear_orders();
            else if (click) {
                /* Replay a short drag as a normal click. */
                clear_orders();
                SDL_SendMouseMotion(window,0,0,x,y);
                SDL_SendMouseButton(window,0,SDL_PRESSED,SDL_BUTTON_LEFT);
                SDL_SendMouseButton(window,0,SDL_RELEASED,SDL_BUTTON_LEFT);
            } else finish_box(&scene);
        }
        return 1;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
        if (!get_scene(&scene, window)) { clear_orders(); return 0; }
        if (orders.phase == PICK_TARGET) {
            if (orders.game == scene.game) pick_target(&scene,x,y);
            else clear_orders();
            block_up |= MK_LBUTTON;
            return 1;
        }
        forced = orders.phase == READY || (key & MK_SHIFT);
        clear_orders();
        if (box_select && scene.game[0x20e] && !(key & MK_RBUTTON) &&
            (forced || (number(scene.selector,0xdc) == IDLE && empty_space(&scene,x,y)))) {
            if (number(scene.selector,0xdc) != IDLE) button(scene.selector, CANCEL_BUTTON);
            orders.game = scene.game;
            orders.phase = DRAGGING;
            orders.plain = !forced;
            orders.start.x = x;
            orders.start.y = y;
            orders.end = orders.start;
            orders.capture = hwnd;
            SetCapture(hwnd);
            return 1;
        }
        if (quick_send && !(GetKeyState(VK_MENU) & 0x8000) && number(scene.selector,0xdc) != AMOUNT) {
            orders.armed = 1;
            orders.game = scene.game;
        }
    }
    if (msg == WM_LBUTTONUP && orders.armed) {
        orders.armed = 0;
        if (!(GetKeyState(VK_MENU) & 0x8000)) orders.quick = 5;
    }
    return 0;
}

/* Blend a faint halo into the cached image without softening the text. */
static void soften_entry(Uint32 *pixels, int w, int h, int radius)
{
    Uint32 *tmp = (Uint32 *)SDL_calloc(w*h,sizeof(*tmp));
    int pass, x, y, j, count = 2*radius+1;
    if (!tmp) return;
    for (pass=0; pass<2; ++pass) {
        Uint8 *src = (Uint8 *)(pass ? tmp : pixels);
        Uint8 *dst = (Uint8 *)(pass ? pixels : tmp);
        int step = pass ? 4*w : 4;
        for (y=pass ? radius : 0; y<h-(pass ? radius : 0); ++y) {
            for (x=4*radius; x<4*(w-radius); ++x) {
                int i = y*4*w+x, sum = 0;
                for (j=-radius; j<=radius; ++j) sum += src[i+j*step];
                if (x%4 == 3) dst[i] = src[i] == 255 ? 255 : (src[i] + sum/count)/2;
                else dst[i] = SDL_min(src[i], (3*src[i] + sum/count)/4);
            }
        }
    }
    SDL_free(tmp);
}

/* Rebuild the cache only when the visible menu changes. */
static void paint_menu(Menu m)
{
    static const WCHAR *labels[2][ROWS] = {
        {L"语言", L"显示模式", L"分辨率", L"画质", L"鼠标指针", L"快速派遣", L"框选小行星", L"返回"},
        {L"Language", L"Display mode", L"Resolution", L"Quality", L"Pointer", L"Quick send", L"Box selection", L"Back"}
    };
    static const WCHAR *levels[2][3] = {
        {L"自动", L"高", L"极高"}, {L"Auto", L"High", L"Ultra"}
    };
    static const WCHAR *cursor[2][3] = {
        {L"系统指针", L"游戏内主题", L"黑白箭头"},
        {L"System", L"In-game", L"High contrast"}
    };
    static const WCHAR *hint[2][ROWS] = {
        {L"切换游戏和 Mod 菜单的语言，即时生效。", L"无边框全屏使用当前显示器的桌面分辨率。",
         L"左右切换窗口尺寸，选到桌面分辨率即进入无边框全屏。", L"抗锯齿：高 2×，极高 4×。更改后重启游戏生效。",
         L"按 F8 也可以切换指针", L"选定目标就出发。按住 Alt 可调节数量。",
         L"从空白处拖框，松开后单击目标。右键取消。", L"按 Esc 也可以返回上一级"},
        {L"Change the language of the game and this menu instantly.", L"Borderless mode uses your desktop resolution.",
         L"Cycle window sizes. Desktop resolution switches to borderless.", L"High: 2× MSAA. Ultra: 4× MSAA. Restart to apply.",
         L"F8 also cycles through pointer styles.",
         L"Send on target selection. Hold Alt to choose how many.", L"Drag from empty space, then click a target. Right-click to cancel.", L"Esc also returns to the previous menu."}
    };
    static int old_width, old_height, old_state = -1;
    static HBITMAP image;
    static Uint32 *pixels;
    int active = entry_focus;
    int state = (m.kind*2 + m.fullscreen)*(ROWS+2) + (panel ? row+2 : active);
    float scale = panel_scale(m.w,m.h);
    int blur = SDL_max(1,m.height/20), pad = panel ? 0 : blur*2;
    int width = panel ? (int)(PANEL_WIDTH*scale) : m.width+2*pad;
    int height = panel ? (int)(PANEL_HEIGHT*scale) : m.height+2*pad;
    int left = panel ? (m.w-width)/2 : m.x-pad, top = panel ? (m.h-height)/2 : m.y-pad;
    if (width <= 0 || height <= 0 || top < 0) return;
    if (!pixels || old_width != width || old_height != height || old_state != state || mode_changed) {
        BITMAPINFO bi = {0};
        HDC dc = CreateCompatibleDC(NULL);
        HGDIOBJ old, old_font;
        HFONT title, body, note;
        const WCHAR *caption = LOCAL("Mod 选项", "Mod Options");
        const WCHAR *face = Eufloria_English ? (panel ? L"Segoe UI" : L"Segoe UI Semilight") : L"Eufloria SC";
        int font_size = panel ? (int)(26*scale) : (int)(m.height*(Eufloria_English ? 0.59f : 0.54f)+0.5f);
        int i, radius = SDL_max(4,m.height/5);
        Uint32 tint;
        if (!dc) return;
        if (image) DeleteObject(image);
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = width;
        bi.bmiHeader.biHeight = height;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        pixels = NULL;
        image = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
        if (!image) { DeleteDC(dc); return; }
        old = SelectObject(dc, image);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, GetStockObject(NULL_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, panel ? RGB(63,89,116) : (active ? RGB(236,255,252) : RGB(214,251,246)));
        RoundRect(dc,pad,pad,width-pad+1,height-pad+1,radius,radius);
        title = CreateFontW(-(int)(34*scale),0,0,0,500,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,face);
        body = CreateFontW(-font_size,0,0,0,panel ? 400 : 385,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,face);
        note = CreateFontW(-(int)(18*scale),0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,face);
        old_font = SelectObject(dc, panel ? title : body);
        SetTextColor(dc, panel ? RGB(255,255,255) : (m.kind == MAIN_MENU ? RGB(24,65,75) : RGB(12,47,56)));
        SetTextAlign(dc, TA_CENTER | TA_BASELINE);
        TextOutW(dc,width/2,panel ? height/2-(int)(313*scale) : pad+(int)(m.height*0.70f+0.5f),caption,lstrlenW(caption));
        if (panel) {
            int x = width/2-(int)(310*scale);
            WCHAR size[40];
            const WCHAR *help = hint[Eufloria_English][row];
            const WCHAR *values[ROWS];
            wsprintfW(size,L"%d × %d",m.w,m.h);
            values[LANGUAGE] = LOCAL("简体中文","English");
            values[DISPLAY_MODE] = m.fullscreen ? LOCAL("无边框全屏","Borderless") : LOCAL("窗口化","Windowed");
            values[RESOLUTION] = size;
            values[QUALITY] = levels[Eufloria_English][quality];
            values[CURSOR_STYLE] = cursor[Eufloria_English][Eufloria_CursorMode];
            values[QUICK] = quick_send ? LOCAL("开启","On") : LOCAL("关闭","Off");
            values[BOX] = box_select ? LOCAL("开启","On") : LOCAL("关闭","Off");
            values[BACK] = L"";
            if (row == LANGUAGE && m.kind == PAUSE_MENU)
                help = LOCAL("文字立即切换，按钮图标在下次载入关卡时更新。","Text changes now. Button icons update on level load.");
            if (display_error && (row == DISPLAY_MODE || row == RESOLUTION))
                help = LOCAL("切换失败，请选择其他尺寸。","Could not change the display. Try another size.");
            if (quality != startup_quality && row == BACK)
                help = LOCAL("画质已保存，下次启动游戏时生效。","Quality saved. Restart the game to apply it.");
            SelectObject(dc, body);
            for (i=0; i<ROWS; ++i) {
                int y = height/2 + (int)((ROW_STEP*i+ROW_TOP)*scale);
                const WCHAR *value = values[i];
                const WCHAR *label = labels[Eufloria_English][i];
                SetDCBrushColor(dc, i == row ? RGB(255,255,255) : RGB(202,219,235));
                RoundRect(dc,x,y,width-x,y+(int)(ROW_HEIGHT*scale),radius,radius);
                SetTextAlign(dc, TA_LEFT | TA_BASELINE);
                SetTextColor(dc, RGB(24,40,54));
                TextOutW(dc,x+22*scale,y+41*scale,label,lstrlenW(label));
                SetTextAlign(dc, TA_CENTER | TA_BASELINE);
                SetTextColor(dc, RGB(15,89,97));
                TextOutW(dc,width/2+156*scale,y+41*scale,value,lstrlenW(value));
                if (i != BACK) {
                    TextOutW(dc,width/2+32*scale,y+39*scale,L"‹",1);
                    TextOutW(dc,width/2+280*scale,y+39*scale,L"›",1);
                }
            }
            SelectObject(dc, note);
            SetTextAlign(dc, TA_CENTER | TA_BASELINE);
            SetTextColor(dc, RGB(239,247,255));
            TextOutW(dc,width/2,height/2+337*scale,help,lstrlenW(help));
        }
        GdiFlush();
        /* Extend the fill color into transparent pixels to prevent dark corners. */
        tint = panel ? 0 : pixels[height/2*width+pad+radius];
        for (i=0; i<width*height; ++i) {
            if (pixels[i]) pixels[i] |= panel || (pixels[i] & 255)<220 ? 0xff000000u :
                (m.kind == PAUSE_MENU ? (active ? 0xf8000000u : 0xa8000000u) :
                                        (active ? 0xbd000000u : 0x74000000u));
            else pixels[i] = tint;
        }
        if (!panel) soften_entry(pixels,width,height,blur);
        SelectObject(dc, old_font);
        SelectObject(dc, old);
        DeleteObject(title); DeleteObject(body); DeleteObject(note); DeleteDC(dc);
        old_width = width; old_height = height; old_state = state; mode_changed = 0;
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (panel) {
        glColor4ub(30,48,73,72);
        glRecti(0,0,m.w,m.h);
    }
    glRasterPos2i(left, top+height);
    if (!panel && m.opacity < 1) {
        glPushAttrib(GL_PIXEL_MODE_BIT);
        glPixelTransferf(GL_ALPHA_SCALE, m.opacity);
    }
    glDrawPixels(width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels);
    if (!panel && m.opacity < 1) glPopAttrib();
}

static void paint_selection(const Scene *scene)
{
    Planet list[256];
    int i, n, j, dragging = orders.phase == DRAGGING;
    int line = SDL_max(2, scene->h/540);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (dragging) {
        POINT a = orders.start, b = orders.end;
        glColor4ub(30,205,165,52);
        glRecti(a.x,a.y,b.x,b.y);
        glColor4ub(9,116,103,255);
        glRecti(a.x,a.y,b.x,a.y+line); glRecti(a.x,b.y,b.x,b.y+line);
        glRecti(a.x,a.y,a.x+line,b.y); glRecti(b.x,a.y,b.x+line,b.y);
    }
    if (orders.phase == READY || orders.phase == DRAGGING) {
        int x, y;
        if (orders.phase == DRAGGING) { x = orders.end.x; y = orders.end.y; }
        else SDL_GetMouseState(&x, &y);
        glColor4ub(15,114,103,255);
        glRecti(x-10,y-1,x+11,y+2); glRecti(x-1,y-10,x+2,y+11);
    }
    if (!orders.count && !dragging) return;
    n = planets(scene,list);
    for (i=orders.next; i<(dragging ? n : orders.count); ++i) {
        Planet *p = dragging ? &list[i] : by_id(list, n, orders.ids[i]);
        if (!p || !p->can_send || (dragging && !inside_box(p))) continue;
        glColor4ub(0,165,116,255);
        glBegin(GL_TRIANGLE_STRIP);
        for (j=0; j<=96; ++j) {
            float t = (float)j * 6.2831853f / 96, dx = SDL_cosf(t), dy = SDL_sinf(t);
            glVertex2f(p->x+(p->r+2*line)*dx,p->y+(p->r+2*line)*dy);
            glVertex2f(p->x+(p->r+5*line)*dx,p->y+(p->r+5*line)*dy);
        }
        glEnd();
    }
}
