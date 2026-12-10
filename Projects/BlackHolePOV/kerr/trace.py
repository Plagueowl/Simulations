from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gpu import *
import array, math

radius, inc, az = map(float, sys.argv[1:4])
target = Path(sys.argv[4])
a = float(sys.argv[5]) if len(sys.argv) > 5 else 0.7
if not radius > 1 + math.sqrt(1 - a * a):
    raise ValueError("Camera must be outside the horizon")
module = gpu()
ptr = C.c_uint64()
size = C.c_size_t()
call("cuModuleGetGlobal_v2", C.byref(ptr), C.byref(size), module, b"observer")
pose = (C.c_double * 2)(radius, az)
call("cuMemcpyHtoD_v2", ptr, C.byref(pose), C.c_size_t(16))


def zero(n):
    p = alloc(n)
    call("cuMemsetD8_v2", p, 0, C.c_size_t(n))
    return p


n = 192
bins = min(240, int(radius) + 150)
spin = C.c_double(a)
inc = C.c_double(min(math.pi - 0.001, max(0.001, inc)))
span = max(0.44, 9 / radius)
hist = zero(4 * n * n * bins)
orders = zero(16 * bins)
best = zero(32 * bins)
launch(
    module,
    "trace",
    n * n,
    hist,
    orders,
    best,
    C.c_int(n),
    C.c_int(bins),
    spin,
    inc,
    C.c_double(span),
    C.c_double(0),
    C.c_double(0),
)
weights = array.array("f", read(orders, 16 * bins))
winners = array.array("Q", read(best, 32 * bins))
buf = alloc(4502 * 32)
rays = []
for order in range(3):
    ranking = sorted(range(bins), key=lambda k: -weights[order * bins + k])
    used = set()
    for k in ranking:
        key = order * bins + k
        if (
            not winners[key]
            or weights[key] < weights[order * bins + ranking[0]] * 0.005
        ):
            break
        pixel = winners[key] & 0xFFFFFFFF
        if pixel in used:
            continue
        used.add(pixel)
        x = span * (2 * (pixel % n + 0.5) / n - 1)
        y = span * (1 - 2 * (pixel // n + 0.5) / n)
        count = zero(4)
        launch(
            module,
            "record",
            1,
            C.c_double(x),
            C.c_double(y),
            spin,
            inc,
            C.c_int(order),
            buf,
            count,
        )
        num = struct.unpack("<I", read(count, 4))[0]
        if not 2 <= num <= 4502:
            raise RuntimeError("Missing geodesic")
        pts = list(struct.iter_unpack("<dddd", read(buf, num * 32)))
        if not k <= pts[-1][3] < k + 1:
            raise RuntimeError("Arrival bin mismatch")
        rays.append((order, pts))
        if len(used) == 4:
            break
with target.open("wb") as f:
    f.write(struct.pack("<III", n, bins, len(rays)))
    for order, pts in rays:
        f.write(struct.pack("<II", order, len(pts)))
        for p in pts:
            f.write(struct.pack("<ffff", *p))
    for k in range(bins):
        vals = array.array("f", read(C.c_uint64(hist.value + 4 * k * n * n), 4 * n * n))
        f.write(
            bytes(
                min(255, int(255 * math.log1p(1000 * v) / math.log(1001)))
                if v > 0
                else 0
                for v in vals
            )
        )
print(len(rays), "Kerr rays verified at observer radius", radius)
