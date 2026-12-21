/* Use the original selection and dispatch sequence from Steam 1.2.1.531. */
typedef unsigned char *Object;
typedef struct { Object selector, camera, game; int w, h; } Scene;
typedef struct { int id, x, y, r, hit; SDL_bool can_send; Object pick; } Planet;
enum { IDLE, AMOUNT };
enum { CANCEL_BUTTON = 16, CONFIRM_BUTTON = 26 };
enum { NONE, READY, DRAGGING, PICK_TARGET, DISPATCH };

static Object image_base;
static int quick_send = 1, box_select = 1;
static struct {
    int phase, ids[256], count, destination;
    int armed, quick, plain;
    POINT start, end;
    HWND capture;
    Object game;
} orders;

/* Offsets come from Eufloria.map and apply only to the matching 32-bit build. */
static void Eufloria_InitOrders(void)
{
    Object base = (Object)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *pe = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (pe->FileHeader.TimeDateStamp == 0x5ef6df8c &&
        pe->OptionalHeader.SizeOfImage == 0x2d3000 &&
        pe->OptionalHeader.AddressOfEntryPoint == 0x1038aa &&
        !SDL_memcmp(base + 0x5c4b5, "\x56\x8b\xf1\x8b\x40\x24", 6) &&
        !SDL_memcmp(base + 0x574f0, "\x55\x8b\xec\x56\x8b\xf1", 6) &&
        !SDL_memcmp(base + 0x58ca0, "\x53\x56\x57\x8b\xf9", 5) &&
        !SDL_memcmp(base + 0x53210, "\x55\x8b\xec\x6a\xff", 5)) {
        image_base = base;
    }
}

static Object field(Object object, int offset)
{
    return object ? *(Object *)(object + offset) : NULL;
}

static int number(Object object, int offset) { return *(int *)(object + offset); }
static float coord(Object object, int offset) { return *(float *)(object + offset); }

static int get_scene(Scene *scene, SDL_Window *window)
{
    Object app = field(image_base, 0x131294);
    Object game, pause, selector, camera;
    if (!app || field(app, 0) != image_base + 0x110f68) return 0;
    game = field(field(app, 0x24), 4);
    if (!game || number(game, 0xc) != 2 || game[0x50] || game[0x209] ||
        !game[0x20c] || field(game, 0x5c)) return 0;
    pause = field(game, 0x3c);
    if (pause && pause[4]) return 0;
    selector = field(game, 0x34);
    camera = field(game, 0x10);
    if (field(selector, 0) != image_base + 0x1114f4 || field(selector, 4) != game ||
        !camera || coord(camera, 0x74) <= 0 || coord(camera, 0x78) <= 0) return 0;
    scene->game = game;
    scene->selector = selector;
    scene->camera = camera;
    SDL_GetWindowSize(window, &scene->w, &scene->h);
    return scene->w > 0 && scene->h > 0;
}

static int planet_id(Object selectable)
{
    Object body = field(selectable, 0x14);
    return field(body, 0) == image_base + 0x10eea0 ? number(body, 0x50) : -1;
}

static int can_box_select(const Scene *scene)
{
    /* The tutorial unlocks button and drag orders separately. */
    return box_select && scene->game[0x20e] && scene->game[0x210];
}

/* Project selectable objects through the same camera rectangle as the game. */
static int planets(const Scene *scene, Planet *list)
{
    Object camera = scene->camera, head = field(field(scene->selector, 0xf4), 0);
    Object entry;
    float sx = scene->w / coord(camera, 0x74), sy = scene->h / coord(camera, 0x78);
    int n = 0;
    if (!head) return 0;
    for (entry = field(head, 0); entry && entry != head && n < 256; entry = field(entry, 0)) {
        Object pick = field(entry, 8), body = field(pick, 0x14), counts;
        Planet *p = &list[n];
        p->id = planet_id(pick);
        if (p->id < 0 || !body[0x21]) continue;
        p->pick = pick;
        p->x = (int)((coord(pick, 4) - coord(camera, 0x6c)) * sx + 0.5f);
        p->y = (int)((coord(pick, 8) - coord(camera, 0x70)) * sy + 0.5f);
        /* Outline the surface. The hit area also includes nearby seedlings. */
        p->r = SDL_max(2, (int)(coord(body, 0x3c) * sy));
        p->hit = (int)(coord(pick, 0xc) * sy);
        counts = field(body, 0xec);
        /* The Send button checks visibility and team 1's present seedlings, regardless of ownership. */
        p->can_send = (number(body, 0xc) & number(scene->game, 0x48)) &&
                      counts && number(counts, 4) > 0;
        ++n;
    }
    return n;
}

static Planet *by_id(Planet *list, int count, int id)
{
    int i;
    for (i=0; i<count; ++i) if (list[i].id == id) return &list[i];
    return NULL;
}

static void button(Object selector, int id)
{
    typedef unsigned char (__thiscall *OnButton)(Object, unsigned, int);
    ((OnButton)field(field(selector, 0), 0x24))(selector, id, 0);
}

static void clear_orders(void)
{
    HWND capture = orders.capture;
    SDL_zero(orders);
    if (capture) block_up |= MK_LBUTTON;
    if (capture && GetCapture() == capture) ReleaseCapture();
}

static int inside_box(const Planet *p)
{
    POINT a = orders.start, b = orders.end;
    return p->x >= SDL_min(a.x,b.x) && p->x <= SDL_max(a.x,b.x) &&
           p->y >= SDL_min(a.y,b.y) && p->y <= SDL_max(a.y,b.y);
}

static void finish_box(const Scene *scene)
{
    Planet list[256];
    int i, n = planets(scene, list);
    orders.count = 0;
    for (i=0; i<n; ++i) {
        if (list[i].can_send && inside_box(&list[i])) orders.ids[orders.count++] = list[i].id;
    }
    if (orders.count) orders.phase = PICK_TARGET;
    else clear_orders();
}

static void pick_target(const Scene *scene, int x, int y)
{
    Planet list[256];
    int i, n = planets(scene, list), nearest = -1;
    float best = 0;
    for (i=0; i<n; ++i) {
        float dx = list[i].x - x, dy = list[i].y - y;
        float distance = dx*dx + dy*dy;
        if (distance <= (float)list[i].hit * list[i].hit && (nearest < 0 || distance < best)) {
            nearest = i;
            best = distance;
        }
    }
    if (nearest < 0) { clear_orders(); return; }
    orders.destination = list[nearest].id;
    orders.phase = DISPATCH;
}

/* Run the game's complete line gesture between draws, including its route and unit checks. */
static void dispatch_box(const Scene *scene)
{
    typedef unsigned char (__thiscall *StateTouchGestureLine)(Object);
    typedef void (__thiscall *SetCurrentlySelected)(Object, Object);
    typedef void (__thiscall *DropToSelectAsteroidMode)(Object);
    Object s = scene->selector, selected = field(s, 0xe0);
    Object info = field(scene->game, 0x38), history[2];
    Planet list[256], *from, *to;
    int i, n, dispatched = 0;
    if (!can_box_select(scene) || number(s, 0xdc) != IDLE || s[0x60] || !info) return;
    n = planets(scene, list);
    to = by_id(list, n, orders.destination);
    if (!to) return;
    /* The info panel fades between its current and previous asteroids. */
    SDL_memcpy(history, info + 0xc, sizeof(history));
    for (i = 0; i < orders.count; ++i) {
        from = by_id(list, n, orders.ids[i]);
        if (!from || !from->can_send || from == to) continue;
        *(Object *)(s + 0x64) = from->pick;
        *(Object *)(s + 0x68) = to->pick;
        s[0x61] = 1;  /* Completed gesture. */
        s[0x7e4] = 1; /* Send all. */
        ((StateTouchGestureLine)(image_base + 0x5c4b0))(s);
        dispatched = 1;
    }
    if (dispatched) {
        ((SetCurrentlySelected)(image_base + 0x574f0))(s, selected);
        ((DropToSelectAsteroidMode)(image_base + 0x58ca0))(s);
        SDL_memcpy(info + 0xc, history, sizeof(history));
    }
}

static void advance_orders(const Scene *scene)
{
    Object s = scene->selector;
    if (orders.game != scene->game) { clear_orders(); return; }
    if (orders.phase == DISPATCH) {
        dispatch_box(scene);
        clear_orders();
    } else if (orders.quick) {
        if (quick_send && number(s, 0xdc) == AMOUNT && s[0x7c4] && s[0x7d5] &&
            planet_id(field(s, 0xe0)) >= 0 && planet_id(field(s, 0xe4)) >= 0) {
            button(s, CONFIRM_BUTTON);
            orders.quick = 0;
        } else --orders.quick;
    }
}
