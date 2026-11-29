"""Bake a seamless patch of desiccated clay without a regular plate grid."""
import math
import random
from PIL import Image


def write_cracked_silt(destination):
    size, bins = 1024, 8
    unit = size // bins
    rng = random.Random(2253)
    sites = []
    while len(sites) < 108:
        x, y = rng.randrange(size), rng.randrange(size)
        if all(((x - a + size//2) % size - size//2)**2 +
               ((y - b + size//2) % size - size//2)**2 > 34**2 for a, b, _ in sites):
            sites.append((x, y, rng.uniform(-3, 3)))
    # Include translated neighbours on each side so the fissures join across tile edges.
    neighbours = {}
    for j in range(bins):
        for i in range(bins):
            cx, cy = (i + .5)*unit, (j + .5)*unit
            local = []
            for a, b, tint in sites:
                ax = cx + (a-cx+size/2) % size-size/2
                by = cy + (b-cy+size/2) % size-size/2
                if abs(ax-cx) < unit*2 and abs(by-cy) < unit*2:
                    local.append((ax, by, tint))
            neighbours[i, j] = local
    pixels = bytearray(size*size*3)
    tau = math.tau/size
    for y in range(size):
        v = y*tau
        for x in range(size):
            u = x*tau
            warp_x = (x + 13*math.sin(2*v+math.sin(u)) + 3*math.sin(9*v+2*u)) % size
            warp_y = (y + 12*math.cos(3*u-math.cos(v)) + 3*math.cos(8*u+3*v)) % size
            d1 = d2 = size**2
            tint = 0
            for ax, by, value in neighbours[int(warp_x)//unit, int(warp_y)//unit]:
                d = (warp_x-ax)**2 + (warp_y-by)**2
                if d < d1:
                    d2, d1, tint = d1, d, value
                elif d < d2:
                    d2 = d
            margin = math.sqrt(d2)-math.sqrt(d1)
            sediment = .5 + .27*math.sin(u+2*v+.8*math.sin(2*u-v)) + .21*math.cos(3*u-v)
            width = 1.1 + 2.5*sediment + .38*math.sin(10*u+9*v)
            fissure = max(0, 1-margin/width)
            lip = max(0, 1-abs(margin-width*1.8)/(width*1.3))
            grain = rng.triangular(-7, 7, 0)
            tone = tint + 11*sediment + grain - (21+31*sediment)*fissure + 5*lip
            pos = (y*size+x)*3
            pixels[pos:pos+3] = bytes((int(143+tone), int(113+tone*.87), int(83+tone*.75)))
    Image.frombytes('RGB', (size, size), bytes(pixels)).save(destination)


if __name__ == '__main__':
    from meshkit import OUT
    write_cracked_silt(OUT/'T_CrackedSilt.png')
