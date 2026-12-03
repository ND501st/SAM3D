"""Draw the night sky's star map (roadmap R8, docs/LIGHT.md section 8): the named stars of data/scenery/night_sky.json,
seeded faint stars thicker towards the galactic plane, and the Milky Way's band with its bulge, the Cygnus cloud and the
Great Rift's dark lanes.

    python tools/sky_textures.py [--out art/sky] [--preview out/sky_preview.png]

Every pixel is made here (numpy only), so the project owns the file and a rerun gives the same one. The map is
equirectangular in J2000 right ascension and declination: u = RA / 360 deg (rising to the right), v = 0 at the north
celestial pole and 1 at the south. tools/ue_make_sky_assets.py imports it as /Game/SAM3D/Sky/T_SkyStars (sRGB on,
never streamed) and builds M_SkyNight, which turns it by the scenario's sidereal time.

RGB are the stars' relative luminance, sRGB-encoded: 1.0 is the peak texel of a star of `mag_of_white`; brighter ones are
drawn wider instead of whiter (the eye's and a camera's way of showing them). A is the Milky Way's luminance, linear,
1.0 at its brightest (the material scales it by its own gain): kept apart so its faint glow does not band in 8 bits.
"""
import argparse
import json
import math
import os

import numpy as np
from PIL import Image

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def parse_ra(s):
    h, m, sec = (float(x) for x in s.split())
    return 15.0 * (h + m / 60.0 + sec / 3600.0)


def parse_dec(s):
    sign = -1.0 if s.strip().startswith('-') else 1.0
    d, m, sec = (abs(float(x)) for x in s.replace('+', '').replace('-', '').split())
    return sign * (d + m / 60.0 + sec / 3600.0)


def unit(ra_deg, dec_deg):
    ra, dec = np.radians(ra_deg), np.radians(dec_deg)
    return np.stack([np.cos(dec) * np.cos(ra), np.cos(dec) * np.sin(ra), np.sin(dec)], axis=-1)


def galactic_frame(g):
    """Unit vectors of the galactic frame in equatorial coordinates: x to the centre, z to the north pole."""
    z = unit(g['pole_ra_deg'], g['pole_dec_deg'])
    c = unit(g['centre_ra_deg'], g['centre_dec_deg'])
    x = c - z * np.dot(c, z)
    x /= np.linalg.norm(x)
    y = np.cross(z, x)
    return x, y, z


def galactic_lb(vec, frame):
    x, y, z = frame
    b = np.degrees(np.arcsin(np.clip(vec @ z, -1.0, 1.0)))
    l = np.degrees(np.arctan2(vec @ y, vec @ x))
    return l, b


def bv_to_rgb(bv):
    """A star's colour from its B-V index, roughly (blue-white at -0.3, white at 0.3, orange at 1.5), kept pale: the
    night eye sees little colour."""
    t = np.clip((bv + 0.3) / 2.1, 0.0, 1.0)
    r = 0.80 + 0.20 * t
    g = 0.86 + 0.06 * np.sin(np.pi * t) - 0.10 * t
    b = 1.00 - 0.40 * t
    return np.stack([r, g, b], axis=-1)


def spectral_noise(shape, beta, seed):
    rng = np.random.default_rng(seed)
    fy = np.fft.fftfreq(shape[0])[:, None] * shape[0]
    fx = np.fft.fftfreq(shape[1])[None, :] * shape[1]
    k = np.sqrt(fx * fx + fy * fy)
    k[0, 0] = 1.0
    amp = 1.0 / k ** beta
    amp[0, 0] = 0.0
    field = np.real(np.fft.ifft2(amp * (rng.normal(size=shape) + 1j * rng.normal(size=shape))))
    field -= field.min()
    return field / max(field.max(), 1e-9)


def milky_way(width, height, g, frame, seed):
    """The band's luminance on the map: a gaussian in galactic latitude, wider and brighter towards the centre, the
    Cygnus cloud, mottled by noise and cut by the Great Rift's lanes."""
    v = (np.arange(height) + 0.5) / height
    u = (np.arange(width) + 0.5) / width
    dec = 90.0 - 180.0 * v[:, None] * np.ones((1, width))
    ra = 360.0 * u[None, :] * np.ones((height, 1))
    l, b = galactic_lb(unit(ra, dec), frame)
    l_rad = np.radians(l)
    centre = np.exp(-(l / 35.0) ** 2)
    width_deg = g['width_deg'] + (g['centre_width_deg'] - g['width_deg']) * centre
    band = np.exp(-(b / width_deg) ** 2)
    gain = 0.55 + 0.45 * np.cos(l_rad / 2.0) ** 2 + g['bulge_gain'] * np.exp(-((l / 18.0) ** 2 + (b / 10.0) ** 2))
    gain += g['cygnus_gain'] * np.exp(-(((l - 75.0) / 14.0) ** 2 + ((b - 1.0) / 6.0) ** 2))
    # Mottling in map space (the noise tiles in u, so RA 0/360 joins).
    mottle = spectral_noise((height, width), 1.6, seed)
    fine = spectral_noise((height, width), 1.1, seed + 1)
    lum = band * gain * (0.55 + 0.6 * mottle) * (0.8 + 0.4 * fine)
    # The Great Rift: dark lanes just north of the plane from Cygnus (l 80) to Sagittarius and Ophiuchus (l -10).
    rift_path = np.exp(-((b - 1.5 - 1.0 * np.sin(l_rad * 3.0)) / 2.6) ** 2)
    rift_span = 1.0 / (1.0 + np.exp(-(l + 15.0) / 4.0)) * (1.0 / (1.0 + np.exp((l - 85.0) / 5.0)))
    lanes = np.clip(spectral_noise((height, width), 1.8, seed + 2) * 1.6 - 0.3, 0.0, 1.0)
    lum *= 1.0 - g['rift_depth'] * rift_path * rift_span * lanes
    return lum / max(lum.max(), 1e-9)


def splat(img, ra_deg, dec_deg, value_rgb, sigma_px):
    """Add a small gaussian star at (ra, dec), widened in u by 1/cos(dec) so it is round on the sky."""
    height, width = img.shape[:2]
    cu = ra_deg / 360.0 * width - 0.5
    cv = (90.0 - dec_deg) / 180.0 * height - 0.5
    stretch = 1.0 / max(math.cos(math.radians(dec_deg)), 0.02)
    su = sigma_px * min(stretch, width / 8.0)
    reach_u = int(math.ceil(3.0 * su)) + 1
    reach_v = int(math.ceil(3.0 * sigma_px)) + 1
    iv0, iv1 = max(0, int(cv) - reach_v), min(height, int(cv) + reach_v + 2)
    vs = np.arange(iv0, iv1)
    us = np.arange(int(cu) - reach_u, int(cu) + reach_u + 2)
    w = np.exp(-0.5 * (((us[None, :] - cu) / su) ** 2 + ((vs[:, None] - cv) / sigma_px) ** 2))
    img[iv0:iv1, us % width] += w[..., None] * value_rgb[None, None, :]


def draw(cfg, seed_offset=0):
    t = cfg['texture']
    width, height = int(t['width']), int(t['height'])
    g = cfg['galaxy']
    frame = galactic_frame(g)
    band = milky_way(width, height, g, frame, cfg['faint_stars']['seed'] + seed_offset)
    img = np.zeros((height, width, 3))
    sigma = float(t['star_sigma_px'])
    m0 = float(t['mag_of_white'])

    def star(ra, dec, mag, bv):
        flux = 10.0 ** (-0.4 * (mag - m0))
        # Brighter than white: wider, not whiter (the peak held at 1).
        s = sigma * math.sqrt(max(1.0, flux))
        peak = min(1.0, flux)
        splat(img, ra, dec, bv_to_rgb(np.array(bv)) * peak, s)

    for name, ra, dec, mag, bv in cfg['stars']:
        star(parse_ra(ra), parse_dec(dec), float(mag), float(bv))
    f = cfg['faint_stars']
    rng = np.random.default_rng(f['seed'] + seed_offset)
    # Positions: uniform on the sphere, kept with a chance rising towards the galactic plane.
    out = []
    while len(out) < f['count']:
        n = f['count'] * 3
        z = rng.uniform(-1.0, 1.0, n)
        a = rng.uniform(0.0, 2.0 * np.pi, n)
        vec = np.stack([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z], axis=-1)
        _, b = galactic_lb(vec, frame)
        keep = rng.uniform(0.0, 1.0 + f['plane_gain'], n) < 1.0 + f['plane_gain'] * np.exp(-(b / f['plane_width_deg']) ** 2)
        out.extend(vec[keep].tolist())
    vec = np.array(out[:f['count']])
    # Magnitudes: log10 N(<m) rising 0.5 a magnitude between the brightest and the faintest.
    lo, hi = 10 ** (0.5 * f['brightest_mag']), 10 ** (0.5 * f['faintest_mag'])
    mags = 2.0 * np.log10(rng.uniform(lo, hi, len(vec)))
    bvs = np.clip(rng.normal(0.6, 0.45, len(vec)), -0.3, 1.8)
    ras = np.degrees(np.arctan2(vec[:, 1], vec[:, 0])) % 360.0
    decs = np.degrees(np.arcsin(vec[:, 2]))
    for ra, dec, mag, bv in zip(ras, decs, mags, bvs):
        star(ra, dec, mag, bv)
    return np.clip(img, 0.0, 1.0), band


def to_srgb8(lin):
    lin = np.clip(lin, 0.0, 1.0)
    s = np.where(lin <= 0.0031308, 12.92 * lin, 1.055 * np.power(lin, 1.0 / 2.4) - 0.055)
    return (np.round(s * 255.0)).astype(np.uint8)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--data', default=os.path.join(REPO, 'data', 'scenery', 'night_sky.json'))
    ap.add_argument('--out', default=os.path.join(REPO, 'art', 'sky'))
    ap.add_argument('--preview', default='')
    args = ap.parse_args()
    cfg = json.load(open(args.data, encoding='utf-8'))
    img, band = draw(cfg)
    os.makedirs(args.out, exist_ok=True)
    path = os.path.join(args.out, 'T_SkyStars.png')
    alpha = np.round(np.clip(band, 0.0, 1.0) * 255.0).astype(np.uint8)
    Image.fromarray(np.dstack([to_srgb8(img), alpha]), 'RGBA').save(path, optimize=True)
    print(f'wrote {path} ({img.shape[1]} x {img.shape[0]}, {os.path.getsize(path) / 1e6:.1f} MB)')
    if args.preview:
        os.makedirs(os.path.dirname(os.path.abspath(args.preview)), exist_ok=True)
        # Brightened four stops and halved, to see the faint stars and the band.
        prev = to_srgb8(np.clip(img * 16.0 + band[..., None] * np.array([0.35, 0.34, 0.32]), 0.0, 1.0))
        Image.fromarray(prev, 'RGB').resize((img.shape[1] // 2, img.shape[0] // 2), Image.LANCZOS).save(args.preview)
        print(f'wrote {args.preview}')


if __name__ == '__main__':
    main()
