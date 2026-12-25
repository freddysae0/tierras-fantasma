"""The pieces of the portraits (gen_portraits.py): lines, eyes, hair and beards."""

W, H = 600, 760
INK = "#1b1220"
SK, SH, LI = "{skin}", "{skin_shade}", "{skin_light}"
HA, HL, HD = "{hair}", "{hair_light}", "{hair_dark}"
STEEL, BRASS = "#a9aebb", "#c99a4a"
SKINS = {
    "human": ["d9a07c b0705c eebf98", "c98d5a 9a6044 e0ae7c", "a86e48 7c4a3a c48a60", "85583f 5f3a32 a37253", "644233 462a28 82594a"],
    "elf": ["e9cfc0 b893a6 fbeadd"], "gnome": ["e0ad90 b3766e f3cbb0"], "orc": ["6b7f57 43543f 91a272"],
    "troll": ["6f8ea3 475f7c 9bb8c4"], "goblin": ["98a24a 66703a c0c670"], "undead": ["aab09e 767f80 ccd0bb"],
}
SKINS["dwarf"] = SKINS["human"]
HAIRS = ["2b2230 483a4c 120b16", "4a2c22 6d4634 24130f", "8a4426 b06a3e 532314", "c79a4c e6c47c 8b6430", "b8502a dc7c48 74290f", "c9cbd6 f4f3f2 8b8aa6"]
BACKS = {"human": "c98a5c 3a2a3c", "dwarf": "c08a4e 33263a", "elf": "7fb0a8 1f3044", "gnome": "d0a860 3a3048",
         "orc": "b5523c 2a1626", "troll": "7f9a86 1f2a3a", "goblin": "a5739a 2a1a38", "undead": "6f9a90 181c30"}
_clips = [0]


def path(d, fill="none", stroke=INK, width=4, extra=""):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round" {extra}/>'


def flat(d, colour, opacity=1):
    return f'<path d="{d}" fill="{colour}" fill-opacity="{opacity}"/>'


def line(d, width=3, colour=INK, extra=""):
    return path(d, "none", colour, width, extra)


def cased(d, width, colour):
    """A line with ink at both sides."""
    return line(d, width + 5) + line(d, width, colour)


def dot(x, y, r, colour, opacity=1):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{colour}" fill-opacity="{opacity}"/>'


def ball(x, y, r, colour, width=4):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{colour}" stroke="{INK}" stroke-width="{width}"/>'


def clipped(d, inner):
    _clips[0] += 1
    return f'<clipPath id="c{_clips[0]}"><path d="{d}"/></clipPath><g clip-path="url(#c{_clips[0]})">{inner}</g>'


def mirror(s):
    return s + f'<g transform="translate({W} 0) scale(-1 1)">{s}</g>'


def move(s, dx=0, dy=0, sx=1, sy=1, cy=250):
    """Moved, and scaled from the middle of the head."""
    return f'<g transform="translate({300 + dx} {cy + dy}) scale({sx} {sy}) translate(-300 {-cy})">{s}</g>' if s else ""


def eye(cx, cy, w, h, slant, iris, dark, side, lid=0.25, white="#efe6dc", slit=False):
    """side 1: its outer corner is at the right. lid: how low the eyelid is.
    Returns it open and closed."""
    o, top, bottom, r, ix = w / 2, -h * (0.62 - lid), h * 0.42, h * 0.56, -w * 0.03
    shape = f"M{-o} {h*.12} C{-o*.55} {top*1.15} {o*.45} {top*1.25} {o} {-slant} C{o*.72} {bottom*.95} {-o*.3} {bottom*1.25} {-o} {h*.12} Z"
    ell = lambda y, rx, ry, c, q=1: f'<ellipse cx="{ix:.1f}" cy="{y:.1f}" rx="{rx:.1f}" ry="{ry:.1f}" fill="{c}" fill-opacity="{q}"/>'
    inside = f'<rect x="{-w}" y="{-h}" width="{2*w}" height="{2*h}" fill="{white}"/>' + ell(-h*.04, r*.88, r, dark) + ell(h*.02, r*.72, r*.82, iris)
    inside += ell(h*.26, r*.5, r*.36, "#fff", .38) + ell(-h*.02, r*(.13 if slit else .33), r*(.6 if slit else .43), INK)
    inside += flat(f"M{-w} {-h} H{w} V{-h*.16} Q0 {-h*.34} {-w} {-h*.02} Z", INK, .34)
    inside += dot(ix - r*.3*side, -h*.24, r*.2, "#fff") + dot(ix + r*.36*side, h*.2, r*.09, "#fff", .85)
    t = 5 + h * .09
    lash = f"M{-o-1} {h*.14} C{-o*.55} {top*1.15-1} {o*.45} {top*1.25-1} {o+7} {-slant-5} C{o*.55} {top*1.25-t*.6} {-o*.45} {top*1.15-t*1.15} {-o-1} {h*.14} Z"
    opened = clipped(shape, inside) + flat(lash, INK) + line(f"M{o*.9} {-slant+h*.14} C{o*.6} {bottom*.95} {o*.1} {bottom*1.12} {-o*.35} {bottom}", 2.2)
    opened += line(f"M{-o*.5} {top*1.15-t-3} C{-o*.1} {top*1.3-t-5} {o*.5} {top*1.2-t-3} {o*.95} {-slant-t-6}", 2, INK, 'stroke-opacity=".55"')
    shut = flat(shape, SH, .55) + line(f"M{-o} {h*.12} C{-o*.4} {bottom*1.1} {o*.4} {bottom*1.05} {o+4} {-slant+2}", 5)
    place = lambda s: f'<g transform="translate({cx} {cy}) scale({side} 1)">{s}</g>'
    return place(opened), place(shut)


def lashes(cx, cy, w, h, slant, side):
    """Of the second body: longer, on both eyelids open or shut."""
    o = w / 2
    s = "".join(flat(f"M{o*a:.1f} {y:.1f} L{o*a+dx:.1f} {y+dy:.1f} L{o*a-7:.1f} {y-2:.1f} Z", INK) for a, y, dx, dy in ((1.02, -slant - 1, 13, -9), (.86, -slant - 6, 9, -12)))
    return f'<g transform="translate({cx} {cy}) scale({side} 1)">{s}</g>'


def faces(left, right, paint):
    """The three faces: as it is, a veteran with wrinkles and one with paint."""
    old, painted = "", ""
    for (x, y, w, h), side in ((left, -1), (right, 1)):
        o = w / 2
        old += line(f"M{x-o*.7*side:.0f} {y+h*.62:.0f} q{o*.7*side:.0f} {h*.24:.0f} {o*1.4*side:.0f} {-h*.06:.0f}", 2.4, INK, 'stroke-opacity=".6"')
        old += line(f"M{x+(o+8)*side:.0f} {y+2} l{9*side} -5 M{x+(o+8)*side:.0f} {y+9} l{10*side} 2 M{x+(o+6)*side:.0f} {y+16} l{7*side} 7", 2.2, INK, 'stroke-opacity=".6"')
        painted += flat(f"M{x-o*.6*side:.0f} {y+h*.6:.0f} L{x+o*.85*side:.0f} {y+h*.5:.0f} L{x+o*.7*side:.0f} {y+h*.5+9:.0f} L{x-o*.5*side:.0f} {y+h*.6+7:.0f} Z", paint, .88)
        painted += flat(f"M{x-o*.4*side:.0f} {y+h*.6+13:.0f} L{x+o*.6*side:.0f} {y+h*.5+15:.0f} L{x+o*.4*side:.0f} {y+h*.5+23:.0f} L{x-o*.25*side:.0f} {y+h*.6+19:.0f} Z", paint, .88)
    top = min(left[1], right[1]) - 78
    old += line(f"M268 {top} q32 -7 64 0 M276 {top+11} q24 -5 48 0", 2.4, INK, 'stroke-opacity=".55"')
    return ["", old, painted]


def pair(*eyes):
    return [eyes[0][0] + eyes[1][0], eyes[0][1] + eyes[1][1]]


# --- Hair: six styles for a head of the size of the human one -----------------

def hair_styles():
    fringe = "M190 268 C170 190 214 120 300 112 C392 104 440 176 412 272 C404 254 398 244 388 238 C392 252 390 262 384 272 C370 238 352 222 330 214 C336 232 334 250 324 268 C314 236 296 222 276 216 C276 238 266 256 246 270 C250 252 248 240 242 230 C224 246 214 262 210 290 C202 286 194 280 190 268 Z"
    short = path(fringe, HA) + path("M300 112 C284 90 262 86 244 92 C262 98 268 106 270 120", HA)
    short += clipped(fringe, flat("M210 214 C230 160 280 138 340 142 C300 156 262 180 246 226 C240 206 226 206 210 214Z", HL) + flat("M352 150 C384 168 396 196 396 226 C384 200 368 186 344 180Z", HL))
    for d in ("M284 210 C290 182 306 160 330 148", "M238 226 C240 200 250 180 270 160", "M388 236 C386 210 376 190 360 176"):
        short += line(d, 2.6, HD)
    nape = path("M196 230 C176 290 180 340 200 372 L400 372 C420 340 424 290 404 230 Z", HD)

    side = "M214 226 C194 232 180 258 172 292 C184 288 188 296 184 314 C196 306 204 312 208 328 C212 298 218 272 226 248 Z"
    bald = mirror(path(side, HA) + line("M206 246 C200 262 198 278 200 296", 2.4, HL)) + flat("M244 214 C258 190 286 178 316 180 C290 188 266 204 254 228 Z", LI, .8)

    long_back = path("M196 210 C140 330 150 520 104 700 L96 800 H504 L496 700 C450 520 460 330 404 210 Z", HD)
    for d in ("M150 480 C146 580 132 680 124 790", "M176 440 C176 560 168 680 162 790", "M450 480 C454 580 468 680 476 790", "M424 440 C424 560 432 680 438 790"):
        long_back += line(d, 3, HA, 'stroke-opacity=".6"')
    left = "M304 120 C216 116 168 176 180 262 C184 330 176 420 184 520 C188 560 180 600 170 640 C206 600 222 540 214 470 C202 400 212 340 211 300 C240 270 288 226 304 160 Z"
    right = "M296 120 C390 112 438 176 422 262 C416 330 424 420 418 520 C414 570 422 620 436 660 C396 620 378 550 388 470 C400 400 390 340 391 300 C362 270 314 226 296 160 Z"
    long = path(right, HA) + path(left, HA)
    long += clipped(left, flat("M290 134 C236 140 204 190 208 262 C212 300 206 330 202 360 C192 300 180 200 230 150 Z", HL) + flat("M214 380 L210 520 L176 640 L210 620 L230 480 Z", HD, .6))
    long += clipped(right, flat("M330 140 C376 156 396 206 394 256 C380 210 356 184 322 168 Z", HL, .9) + flat("M392 300 L440 420 L450 660 L418 640 C402 540 400 400 392 300 Z", HD, .7))
    for d in ("M290 156 C256 200 226 230 212 280", "M206 330 C204 400 200 460 200 520", "M314 160 C346 206 374 232 390 282", "M396 340 C398 400 402 460 402 520"):
        long += line(d, 2.8, HD)

    cap = "M196 296 C176 206 214 130 300 126 C386 130 424 206 404 296 C396 268 390 246 378 228 C356 196 330 184 300 184 C270 184 244 196 222 228 C210 246 204 268 196 296 Z"
    slick = clipped(cap, flat("M206 240 C220 170 262 144 310 144 C268 162 236 196 218 240 Z", HL))
    for d in ("M232 214 C244 180 268 156 292 144", "M262 192 C272 170 288 152 300 142", "M338 192 C328 170 314 152 304 142", "M368 214 C356 180 332 156 308 144"):
        slick += line(d, 2.6, HD)
    knot = path("M272 118 C246 84 262 40 306 34 C356 30 384 66 368 104 C404 96 440 118 450 160 C424 150 400 152 380 164 C366 140 344 126 326 126 Z", HA)
    for d in ("M284 104 C278 78 288 58 312 48", "M318 108 C334 92 340 74 334 58", "M352 116 C380 112 410 124 432 146"):
        knot += line(d, 3, HL)
    bun = path(cap, HA) + slick + knot + path("M270 114 C288 104 314 104 332 116 L328 138 C312 128 290 128 274 136 Z", BRASS)

    crest = "M194 280 C184 236 190 208 176 176 C196 186 206 184 214 178 C210 150 214 128 206 100 C230 116 244 124 254 132 C258 104 272 82 276 60 C292 84 302 102 308 122 C324 102 344 88 362 76 C358 100 358 118 354 136 C374 128 394 126 416 124 C404 144 398 160 396 180 C408 186 418 190 432 192 C414 212 412 240 406 282 C398 262 392 250 384 240 C376 252 366 256 356 256 C356 242 350 230 340 222 C332 240 318 250 302 254 C300 238 294 228 284 220 C278 238 266 250 250 256 C248 246 244 238 238 232 C222 244 204 258 194 280 Z"
    spikes = path(crest, HA) + clipped(crest, flat("M200 220 C214 170 226 150 222 110 L262 140 L280 70 L300 130 C262 150 226 190 212 236Z", HL) + flat("M400 130 L440 190 L400 280 L372 240 C392 210 388 170 400 130Z", HD, .7))
    for d in ("M242 222 C246 190 252 168 262 150", "M296 210 C296 180 304 156 312 140", "M350 214 C356 188 366 166 380 150"):
        spikes += line(d, 2.8, HD)

    part = "M340 122 C250 96 176 160 186 262 C188 290 192 310 200 324 C206 296 214 276 226 262 C270 250 318 214 342 160 C352 200 372 234 392 256 C400 276 404 296 404 322 C424 250 424 136 340 122 Z"
    braid = path(part, HA) + clipped(part, flat("M330 134 C262 120 204 164 204 250 C224 200 268 160 330 150Z", HL))
    for d in ("M334 150 C300 196 258 226 216 246", "M348 156 C362 196 382 222 402 244"):
        braid += line(d, 2.8, HD)
    for i, y in enumerate(range(352, 610, 38)):
        s = 1 - i * .07
        x = 176 - i * 3
        braid += path(f"M{x} {y+44*s} C{x-34*s} {y+30*s} {x-32*s} {y-6*s} {x+2} {y-12*s} C{x+34*s} {y-4*s} {x+30*s} {y+30*s} {x} {y+44*s} Z", HA) + line(f"M{x-14*s} {y+22*s} C{x-8*s} {y+6*s} {x+6*s} {y+2*s} {x+14*s} {y+4*s}", 2.6, HL)
    braid += path("M144 614 h30 l-3 14 h-24 Z", BRASS) + path("M147 628 C142 650 146 668 156 684 C170 666 174 648 170 628 Z", HA)
    top = path("M200 330 C184 340 172 350 168 362 L196 366 C206 352 210 340 212 322 Z", HD)
    return [(nape, short), ("", bald), (long_back, long), (nape, bun), (nape, spikes), (nape, top + braid)]


def beards():
    goatee = path("M262 396 C274 388 288 392 300 396 C312 392 326 388 338 396 C346 420 330 452 312 470 L300 482 L288 470 C270 452 254 420 262 396 Z", HA)
    goatee += flat("M280 420 Q300 414 320 420 Q300 430 280 420 Z", SH) + line("M282 440 C286 454 292 464 298 470 M318 440 C314 454 310 460 304 468", 2.4, HL)
    full = "M200 316 C196 380 206 430 238 466 C262 490 284 500 300 502 C316 500 338 490 362 466 C394 430 404 380 400 316 C392 350 378 376 352 384 C334 378 316 380 300 386 C284 380 266 378 248 384 C222 376 208 350 200 316 Z"
    thick = path(full, HA) + clipped(full, flat("M206 340 C212 380 226 400 250 408 C232 430 226 446 236 470 L190 440 Z", HL, .8) + flat("M400 330 L410 440 L300 510 C356 470 372 420 384 360Z", HD, .6))
    mouth = flat("M274 412 Q300 404 326 412 Q300 424 274 412 Z", SH) + line("M272 411 Q300 404 328 411", 3)
    for d in ("M240 424 C246 444 256 460 268 472", "M272 436 C276 456 284 474 292 484", "M328 436 C324 456 316 474 308 484", "M360 424 C354 444 344 460 332 472"):
        thick += line(d, 2.6, HD)
    fall = "M200 316 C190 400 200 470 232 520 C250 548 262 590 270 640 L330 640 C338 590 350 548 368 520 C400 470 410 400 400 316 C392 350 378 376 352 384 C334 378 316 380 300 386 C284 380 266 378 248 384 C222 376 208 350 200 316 Z"
    big = path(fall, HA) + clipped(fall, flat("M204 340 C206 400 220 440 252 470 C240 490 246 520 258 560 L180 500 Z", HL, .7) + flat("M402 330 L420 480 L320 650 C340 560 372 470 384 360Z", HD, .6))
    for d in ("M236 420 C240 470 256 510 276 548", "M270 440 C272 490 284 530 290 600", "M330 440 C328 490 316 530 310 600", "M364 420 C360 470 344 510 324 548"):
        big += line(d, 2.8, HD)
    big += path("M262 604 h76 l-5 24 h-66 Z", BRASS) + path("M300 607 l8 9 l-8 9 l-8 -9 Z", "#8c3b40", INK, 2.4) + path("M268 628 C264 660 280 690 300 706 C320 690 336 660 332 628 Z", HA)
    return ["", goatee, thick + mouth, big + mouth]


HAIR = hair_styles()
BEARD = beards()


def assemble(body, ears, face, features, eyes, front="", hair=None, beard=None, own=None, shift=0, at=None, paint="#8e2f35", lips=None):
    """hair and beard: how the common ones are moved to fit this head;
    own: styles that this race wears in its own way. at: x, y, width, height
    and slant of the eyes. lips: x, y and width, of the second body."""
    styles = [(move(b, **(hair or {})), move(f, **(hair or {}))) for b, f in HAIR]
    for i, style in (own or {}).items():
        styles[i] = style
    left, right = at
    woman = lashes(*left, -1) + lashes(*right, 1)
    if lips:
        x, y, w = lips
        woman += flat(f"M{x-w} {y} Q{x-w*.4:.0f} {y-9} {x} {y-5} Q{x+w*.4:.0f} {y-9} {x+w} {y} Q{x} {y+13} {x-w} {y} Z", "#a3434d", .8) + line(f"M{x-w} {y} Q{x} {y+4} {x+w} {y}", 2.6)
    layers = [[b for b, _ in styles], [body, move(body, sx=.86)], ears + face, faces(left[:4], right[:4], paint), [move(b, **(beard or {})) for b in BEARD], features, eyes, ["", woman], [f for _, f in styles], front]
    names = ["hair_style", "body_type", "", "head", "beard", "", "eyes", "body_type", "hair_style", ""]
    out = []
    for name, layer in zip(names, layers):
        wrap = (lambda s: f'<g transform="translate(0 {shift})">{s}</g>' if s and shift else s)
        out.append({"slot": name, "options": [wrap(s) for s in layer]} if name else wrap(layer))
    return out
