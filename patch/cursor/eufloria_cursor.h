/* Windows draws the pointer by default. F8 cycles through the alternatives. */
int Eufloria_CursorMode = 0;
static int arrow_size, hot_x, hot_y;
static DWORD frames = 1, frame_ms = 150;
#include "options.h"

HCURSOR Eufloria_LoadArrow(void)
{
    HCURSOR arrow = LoadCursor(NULL, IDC_ARROW);
    ICONINFO info;
    HKEY key;
    WCHAR value[MAX_PATH] = {0}, path[MAX_PATH];
    DWORD size = sizeof(value) - sizeof(WCHAR), type;

    init_options();
    /* Keep the system cursor size and hotspot when drawing in the game. */
    arrow_size = GetSystemMetrics(SM_CXCURSOR);
    if (GetIconInfo(arrow, &info)) {
        BITMAP bitmap;
        hot_x = info.xHotspot;
        hot_y = info.yHotspot;
        if (GetObject(info.hbmColor ? info.hbmColor : info.hbmMask, sizeof(bitmap), &bitmap)) {
            arrow_size = bitmap.bmWidth;
        }
        DeleteObject(info.hbmMask);
        if (info.hbmColor) DeleteObject(info.hbmColor);
    }
    /* Only the fallback renderer needs the timing of fixed-rate ANI files. */
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Cursors", 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExW(key, L"Arrow", NULL, &type, (BYTE *)value, &size) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ) && value[0]) {
            DWORD length = ExpandEnvironmentStringsW(value, path, MAX_PATH);
            if (length && length <= MAX_PATH && path[1] == L':') {
                DWORD header[14], read;
                HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
                if (file != INVALID_HANDLE_VALUE) {
                    if (ReadFile(file, header, sizeof(header), &read, NULL) && read == sizeof(header) &&
                        !SDL_memcmp(header, "RIFF", 4) && !SDL_memcmp(header+2, "ACONanih", 8) &&
                        header[6] && header[6] <= 256 && header[12] && header[12] <= 600) {
                        frames = header[6];
                        frame_ms = header[12] * 1000 / 60;
                    }
                    CloseHandle(file);
                }
            }
        }
        RegCloseKey(key);
    }
    return arrow;
}

/* DrawIconEx returns premultiplied BGRA. Refresh only when the frame changes. */
static SDL_bool Eufloria_DrawTheme(int x, int y)
{
    static DWORD previous = (DWORD)-1;
    static Uint32 pixels[128*128];
    static SDL_bool visible;
    DWORD frame = (GetTickCount() / frame_ms) % frames;
    if (arrow_size < 1 || arrow_size > 128 || !SDL_cursor) return SDL_FALSE;
    if (frame != previous) {
        BITMAPINFO bitmap = {0};
        HDC dc = CreateCompatibleDC(NULL);
        HBITMAP image;
        void *bits = NULL;
        int i, count = arrow_size * arrow_size;
        if (!dc) return SDL_FALSE;
        bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth = bitmap.bmiHeader.biHeight = arrow_size;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        image = CreateDIBSection(dc, &bitmap, DIB_RGB_COLORS, &bits, NULL, 0);
        visible = SDL_FALSE;
        if (image) {
            HGDIOBJ old = SelectObject(dc, image);
            SDL_memset(bits, 0, count*4);
            if (DrawIconEx(dc, 0, 0, SDL_cursor, arrow_size, arrow_size, frame, NULL, DI_NORMAL)) {
                GdiFlush();
                SDL_memcpy(pixels, bits, count*4);
                for (i=0; i<count; ++i) {
                    if (pixels[i] >> 24) { visible = SDL_TRUE; break; }
                }
            }
            SelectObject(dc, old);
            DeleteObject(image);
        }
        DeleteDC(dc);
        previous = frame;
    }
    if (!visible) return SDL_FALSE;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glRasterPos2i(0, 0);
    glBitmap(0, 0, 0, 0, (GLfloat)(x-hot_x), (GLfloat)(hot_y-y-arrow_size), NULL);
    glDrawPixels(arrow_size, arrow_size, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
    return SDL_TRUE;
}

static void Eufloria_DrawContrast(void)
{
    int i;
    /* Leave a white rim between the two outlines. */
    static const GLfloat outer[][2] = {
        {0,0}, {2,29}, {9,22}, {15,35}, {22,32}, {16,19}, {26,19}
    };
    static const GLfloat inner[][2] = {
        {2.3f,4.2f}, {3.6f,24.6f}, {9.6f,18.7f}, {16,32.5f},
        {19.4f,31}, {13,17.2f}, {20.4f,17.2f}
    };
    glColor3ub(255, 255, 255);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(10, 16);
    for (i = 0; i <= 7; ++i) glVertex2fv(outer[i % 7]);
    glEnd();
    glColor3ub(30, 38, 51);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(10, 16);
    for (i = 0; i <= 7; ++i) glVertex2fv(inner[i % 7]);
    glEnd();
}

static void Eufloria_DrawCursor(SDL_Window *window)
{
    int x, y, w, h;
    int draw_mouse;
    Scene scene;
    Menu menu = current_menu(window);
    GLfloat scale;

    if (panel != menu.kind) panel = 0;
    if (!menu.kind) entry_focus = 0;
    if (window != SDL_GetKeyboardFocus()) {
        clear_orders();
        if (!menu.kind) return;
    }
    if (!panel && (orders.phase || orders.quick)) {
        if (get_scene(&scene, window)) advance_orders(&scene);
        else clear_orders();
    }
    SDL_GetMouseState(&x, &y);
    if (orders.phase == DRAGGING) { x = orders.end.x; y = orders.end.y; }
    SDL_GetWindowSize(window, &w, &h);
    if (!w || !h) return;
    draw_mouse = SDL_GetKeyboardFocus() == window && SDL_GetMouseFocus() == window &&
                 SDL_ShowCursor(SDL_QUERY) && !SDL_GetRelativeMouseMode() &&
                 x >= 0 && y >= 0 && x < w && y < h;
    if (draw_mouse && !Eufloria_CursorMode) {
        if (!GetCursor() && SDL_cursor) SetCursor(SDL_cursor);
        draw_mouse = 0;
    }
    if (!draw_mouse && !menu.kind && !orders.phase) return;
    if (draw_mouse && GetCursor() == SDL_cursor && SDL_cursor) SetCursor(NULL);
    scale = SDL_max(0.8f, SDL_min(2.0f, h / 1440.0f));

    /* Restore the OpenGL state for the next game frame. */
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TRANSFORM_BIT | GL_VIEWPORT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_LIGHTING);
    glDisable(GL_STENCIL_TEST);
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    if (menu.kind) paint_menu(menu);
    else if (orders.phase) paint_selection(&scene);
    glDisable(GL_BLEND);
    if (draw_mouse && (Eufloria_CursorMode == 2 || !Eufloria_DrawTheme(x, y))) {
        glTranslatef((GLfloat)x, (GLfloat)y, 0);
        glScalef(scale, scale, 1);
        Eufloria_DrawContrast();
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glPopAttrib();
}
