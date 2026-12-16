"""Generate documentation figures using the shared Python runtime."""
import math
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "docs"
OUT.mkdir(exist_ok=True)
BG = "#101b24"
TEXT = "#e6edf0"
WATER, GLASS, AIR, NORMAL = "#5fe6d6", "#b29fff", "#f6c36f", "#7392a3"


def line(a, b, color, width=2, dash=""):
    return (f'<line x1="{a[0]:.2f}" y1="{a[1]:.2f}" x2="{b[0]:.2f}" y2="{b[1]:.2f}" '
            f'stroke="{color}" stroke-width="{width}" stroke-dasharray="{dash}"/>')


def text(x, y, label, color=TEXT, size=16):
    return f'<text x="{x}" y="{y}" fill="{color}" font-size="{size}">{label}</text>'


def save(name, title, lines, height=340):
    kit = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 790 {height}" font-family="Segoe UI, sans-serif">'
    kit += f'<title>{title}</title><rect width="790" height="{height}" fill="{BG}"/>'
    (OUT / name).write_text(kit + "".join(lines) + "</svg>\n", encoding="utf-8")


def flat_ray(x, deg, transmitted):
    angle = math.radians(deg)
    p = (x, 146)
    a = (x - 67 * math.tan(angle), 213)
    drawing = [line((x, 69), (x, 230), NORMAL, 1, "5 5"), line(a, p, WATER, 3)]
    if transmitted:
        air = math.asin(1.333 * math.sin(angle))
        drawing += [line(p, (x + 60 * math.tan(air), 86), AIR, 3),
                    line(p, (x + 67 * math.tan(angle), 213), WATER, 1, "5 5"),
                    text(x + 50, 104, "41.8° in air", AIR),
                    text(x - 92, 246, "30° in water", WATER)]
    else:
        drawing += [line(p, (x + 67 * math.tan(angle), 213), WATER, 3),
                    text(x - 114, 246, "60° in water", WATER),
                    text(x + 35, 246, "60° reflected", WATER)]
    drawing += [f'<circle cx="{a[0]}" cy="{a[1]}" r="4" fill="{TEXT}"/>']
    return drawing


save("flat-surface.svg", "Flat water surface, two reverse rays from underwater",
     [text(25, 36, "Flat surface  /  backward rays from the eye", size=23),
      text(25, 125, "AIR", AIR), text(25, 174, "WATER", WATER),
      line((24, 146), (766, 146), NORMAL),
      *flat_ray(230, 30, True), *flat_ray(565, 60, False),
      text(50, 303, "Below 48.6°: transmission + reflection"),
      text(474, 303, "Above 48.6°: total reflection")])


# A horizontal diametral slice well below the opening. Values are normalized radii.
def xy(p):
    return (340 + 137*p[0], 195 - 137*p[1])


def advance(p, direction, radius):
    q = sum(a*b for a, b in zip(p, direction))
    t = -q + math.sqrt(q*q + radius*radius - sum(a*a for a in p))
    return tuple(a+t*b for a, b in zip(p, direction))


def interface(d, p, radius, ratio):
    n = tuple(-a/radius for a in p)
    ci = -sum(a*b for a, b in zip(d, n))
    s2 = ratio*ratio*(1-ci*ci)
    if s2 >= 1:
        return tuple(a+2*ci*b for a, b in zip(d, n)), True
    return tuple(ratio*a+(ratio*ci-math.sqrt(1-s2))*b for a, b in zip(d, n)), False


bowl = [text(25, 34, "Curved bowl  /  horizontal cross-section", size=23)]
for radius in [1, 1.035]:
    bowl += [f'<circle cx="340" cy="195" r="{137*radius}" fill="none" stroke="{NORMAL}"/>']
for eye, d in [((0, 0), (-1, 0)), ((.83, 0), (0, 1))]:
    hit = advance(eye, d, 1)
    in_glass, _ = interface(d, hit, 1, 1.333/1.520)
    glass_hit = advance(hit, in_glass, 1.035)
    outbound, tir = interface(in_glass, glass_hit, 1.035, 1.520)
    if tir:
        # This reflection returns to the inner glass boundary.
        b = sum(a*c for a, c in zip(glass_hit, outbound))
        t = -b - math.sqrt(b*b - 1.035**2 + 1)
        end = tuple(a+t*c for a, c in zip(glass_hit, outbound))
    else:
        end = tuple(a+.53*c for a, c in zip(glass_hit, outbound))
    bowl += [line(xy(eye), xy(hit), WATER, 3), line(xy(hit), xy(glass_hit), GLASS, 4),
             line(xy(glass_hit), xy(end), GLASS if tir else AIR, 3),
             f'<circle cx="{xy(eye)[0]}" cy="{xy(eye)[1]}" r="4" fill="{TEXT}"/>']
    if tir:
        x, y = xy(glass_hit)
        bowl += [text(x+10, y-7, "Total reflection", "#ff7474"),
                 line(xy(tuple(v*.84 for v in glass_hit)),
                      xy(tuple(v*1.1 for v in glass_hit)), NORMAL, 1, "4 4")]
bowl += [text(515, 162, "Center: normal incidence"), text(515, 190, "Near wall: oblique incidence"),
         text(515, 236, "Water", WATER), text(578, 236, "Glass", GLASS), text(635, 236, "Air", AIR),
         text(25, 369, "The shell is drawn at its model thickness. White dots mark alternative eye positions.")]
save("curved-bowl.svg", "A center ray escapes and an off-center ray reflects at the glass-air surface", bowl, 400)

eye = [text(25, 35, "Teleost eye  /  focusing in water", size=23),
       '<path d="M241 162 Q275 68 422 76 Q527 86 547 162 Q527 238 422 248 Q275 256 241 162Z" fill="#223440" stroke="#7392a3" stroke-width="2"/>',
       '<path d="M507 103 Q582 162 507 221" fill="none" stroke="#f6c36f" stroke-width="8"/>',
       '<circle cx="329" cy="162" r="47" fill="#597b8c" stroke="#b29fff" stroke-width="2"/>',
       '<circle cx="329" cy="162" r="27" fill="#7f9f9f"/><circle cx="329" cy="162" r="14" fill="#abc0b5"/>']
for y, control in [(141, 140), (162, 162), (183, 184)]:
    eye += [f'<path d="M45 {y} L283 {y} Q324 {control} 373 {162+(y-162)*.68} L543 162" fill="none" stroke="{WATER}" stroke-width="2"/>']
eye += [text(47, 103, "Incoming light", WATER), text(70, 234, "Cornea"),
        line((131, 227), (251, 187), NORMAL), text(277, 291, "Spherical gradient-index lens", GLASS),
        line((325, 273), (325, 210), NORMAL), text(586, 160, "Retina", AIR),
        line((574, 162), (549, 162), NORMAL),
        text(25, 321, "Anatomy schematic. Concentric shading represents a continuous index gradient.")]
save("fish-eye.svg", "Fish eye anatomy, showing the weak cornea and focusing by the spherical lens", eye)
