"""Build HUD artwork and the tutorial label table."""

from PIL import Image, ImageDraw, ImageFilter

GREEN = "#33e580"
HUD = """back beacontree cross doublespeed filter filterh help ok pad_dec pad_down
         pad_inc pad_up pause plus send send1 sendall skip speed1 speed2 speed3
         terraform x1""".split()
TUTORIALS = """ArtifactIntroduce Attributes Battles BeaconPlant ButtonSendMode DefenseTree
               DragSendMode DysonTree EnhancedSeedlings FilterByAttribute FilterByType
               Flower MineSend PanZoom PreciseSend Scouting SelectAsteroid SendMode
               SpeedControl Terraform""".split()
ILLUSTRATIONS = ("Artifact2.png", "endpic_flatA.png", "endpic_flatB.png")
PAD_MASKS = ("Hud/hud_button_face.png", "Hud/hud_button_dpad.png")
LABELED = ("Attributes", "Battles", "BeaconPlant", "MineSend", "SelectAsteroid", "Terraform")
EN_LABELS = {
    "能量": "Energy", "力量": "Strength", "速度": "Speed", "树木": "Trees",
    "幼苗": "Seedlings", "敌军": "Enemies", "指引树": "BEACON PLANT", "花朵": "FLOWER",
    "阿维塔": "AVITAR", "改造树": "TERRAFORM TREE", "＋提升": "+ Increase", "确定": "OK",
}


def glow(image, radius):
    halo = image.filter(ImageFilter.GaussianBlur(radius))
    halo.putalpha(halo.getchannel("A").point(lambda a: a * 0.55))
    return Image.alpha_composite(halo, image)


def symbol(name, size):
    # Draw in 64-unit coordinates and downsample for smooth edges.
    s = 8
    im = Image.new("RGBA", (64*s, 64*s), (255, 255, 255, 0))
    draw = ImageDraw.Draw(im)

    def coords(values):
        return tuple(round(n*s) for n in values)

    def stroke(points, width=4, color="white"):
        draw.line(coords(points), fill=color, width=width*s, joint="curve")

    def dot(x, y, r, color="white"):
        draw.ellipse(coords((x-r, y-r, x+r, y+r)), fill=color)

    if name in ("speed1", "speed2", "speed3"):
        count = int(name[-1])
        for i in range(count):
            x = 25 + 14*i - 7*(count-1)
            stroke((x, 17, x+14, 32, x, 47))
    elif name == "skip":
        stroke((20, 18, 34, 32, 20, 46, 20, 16))
        stroke((43, 16, 43, 48))
    elif name == "pause":
        for x in (25, 40):
            stroke((x, 16, x, 48))
    elif name == "zoom":
        draw.ellipse(coords((10, 10, 37, 37)), outline="white", width=4*s)
        stroke((34, 34, 53, 53), 7)
    elif name == "pan":
        for x, y in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            stroke((32, 32, 32+26*x, 32+26*y), 6)
            stroke((32+17*x-9*y, 32+17*y+9*x, 32+26*x, 32+26*y,
                    32+17*x+9*y, 32+17*y-9*x), 6)
    elif name == "attributes":
        for y, color in ((16, "#ffff80"), (32, "#ff8080"), (48, "#8080ff")):
            draw.rounded_rectangle(coords((12, y-5, 52, y+5)), 4*s, color)
    elif name == "send":
        dot(45, 20, 6.5, GREEN)
        stroke((16, 49, 37, 28), 7, GREEN)
        stroke((16, 28, 37, 28, 37, 49), 6, GREEN)
        for x, y in ((16, 49), (16, 28), (37, 28), (37, 49)):
            dot(x, y, 3, GREEN)
    elif name in ("pad_up", "pad_down"):
        dy = 7 if name == "pad_down" else -7
        stroke((18, 32-dy, 32, 32+dy, 46, 32-dy), 5)
    elif name in ("pad_dec", "pad_inc", "plus"):
        c = 18 if name == "plus" else 32
        stroke((c-12, c, c+12, c), 8)
        if name != "pad_dec":
            stroke((c, c-12, c, c+12), 8)
    elif name == "cross":
        stroke((17, 49, 49, 17), 7, "#72abdb")
        stroke((17, 17, 49, 49), 7, "#d12b2b")
    elif name == "filter":
        for x, y, d in ((7, 57, 13), (57, 7, -13)):
            draw.polygon(coords((x, y, x+d, y, x, y-d)), fill=GREEN)
    elif name in ("back", "filterh"):
        box = coords((13, 14, 51, 52))
        draw.arc(box, 206, 317 if name == "filterh" else 493, fill="white", width=6*s)
        draw.polygon(coords((10, 15, 10, 33, 28, 33)), fill="white")
        if name == "filterh":
            draw.arc(box, 27, 133, fill="white", width=6*s)
            draw.polygon(coords((54, 50, 54, 32, 36, 32)), fill="white")
    elif name in ("terraform", "beacontree"):
        for x, y, w in ((32, 34, 22), (38 if name == "terraform" else 32, 26, 12)):
            draw.arc(coords((x-w, y-9, x+w, y+10)), 0, 180, fill="white", width=4*s)
        if name == "terraform":
            stroke((28, 43, 28, 56))
            stroke((40, 35, 40, 40))
            for x, y, col in ((11, 22, "#ffff80"), (30, 15, "#ff8080"), (51, 17, "#8080ff")):
                dot(x, y, 5, col)
        else:
            stroke((32, 28, 32, 52))
            for x, y in ((10, 26), (20, 18), (32, 20), (44, 18), (54, 26)):
                draw.rounded_rectangle(coords((x-2, y-4, x+2, y+4)), radius=2*s, fill="white")
    else:
        raise ValueError(name)
    return glow(im, 2.5*s).resize((size, size), Image.Resampling.LANCZOS)


def labels_for(name):
    labels = []

    def label(rect, text, px, color="#ffffff", bg="#403e38"):
        labels.append((*rect, text, EN_LABELS[text], px, color, bg))

    def stats(x, y, w, step, px, bg="#403e38"):
        for i, word in enumerate(("能量", "力量", "速度")):
            top = y+i*step
            label((x, top, x+w, top+step), word, px, bg=bg)

    if name == "Attributes":
        for y in (104, 244, 384):
            stats(61, y, 78, 20, 15, "#3d3d3b")
    elif name == "Battles":
        for i, word in enumerate(("树木", "幼苗", "敌军")):
            y = 377+22*i
            label((139, y, 222, y+22), word, 16, "#ff8181" if i == 2 else "#ffffff")
    elif name == "BeaconPlant":
        label((92, 366, 212, 385), "指引树", 15)
        stats(92, 388, 76, 19, 14)
    elif name == "MineSend":
        label((123, 388, 174, 403), "花朵", 11)
        stats(123, 405, 56, 14, 11)
    elif name == "SelectAsteroid":
        # AVITAR is the name of the example asteroid.
        label((112, 388, 182, 402), "阿维塔", 11)
        stats(112, 405, 57, 14, 11)
        for i, word in enumerate(("树木", "幼苗", "敌军")):
            y = 405+14*i
            label((308, y, 359, y+14), word, 11, "#898681" if i == 2 else "#ffffff")
    elif name == "Terraform":
        label((86, 375, 220, 395), "改造树", 14, bg="#313130")
        stats(86, 395, 53, 17, 12, "#313130")
        for i in range(3):
            y = 395+17*i
            label((368, y, 429, y+17), "＋提升", 12, bg="#313130")
        label((387, 290, 436, 322), "确定", 20, bg="#6e695f")

    return labels
