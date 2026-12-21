"""Validate images and collect only the evidence used by the two-scene review."""
from array import array
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import sys


def check_4k(folder, name):
    png = (folder/f'{name}.png').read_bytes()
    if png[:8] != b'\x89PNG\r\n\x1a\n' or struct.unpack('>II', png[16:24]) != (3840, 2160):
        raise ValueError(name + ' PNG dimensions')
    with (folder/f'{name}.pfm').open('rb') as f:
        if f.read(18) != b'PF\n3840 2160\n-1.0\n':
            raise ValueError(name + ' PFM header')
        samples = array('f')
        samples.fromfile(f, 3840*2160*3)
        if f.read(1):
            raise ValueError(name + ' PFM size')
    if sys.byteorder != 'little':
        samples.byteswap()
    if not all(map(math.isfinite, samples)) or min(samples) < 0 or max(samples) <= 0:
        raise ValueError(name + ' invalid linear RGB')
    return dict(sha256_png=hashlib.sha256(png).hexdigest(), linear_max=max(samples))


def pixels(folder, name):
    magic, size, scale, data = (folder/f'{name}.ppm').read_bytes().split(b'\n', 3)
    if (magic, size, scale, len(data)) != (b'P6', b'640 360', b'255', 640*360*3):
        raise ValueError(name + ' invalid ppm')
    return data


def mae(first, second):
    return sum(abs(a-b) for a, b in zip(first, second))/len(first)


def audit(base):
    still = base/'still_life/output'
    bh = base/'black_hole/output/studio/checks'
    out = Path(__file__).resolve().parents[1]/'output/verification'/base.name
    info = {'hero': check_4k(bh, 'hero')}
    final = Path(__file__).resolve().parents[1]/'still_life/output'
    if (final/'final_4k.pfm').exists() and (final/'final_4k.png').exists():
        info['existing_still'] = check_4k(final, 'final_4k')
    variants = {}
    for mode in ('legacy','principled','layered','both'):
        stem = 'material_'+mode
        meta = json.loads((still/(stem+'.json')).read_text())
        if meta['materials']!=mode or meta['width']!=800 or meta['height']!=450:
            raise ValueError('Material metadata '+mode)
        data = (still/(stem+'.ppm')).read_bytes().split(b'\n',3)[3]
        if len(data)!=800*450*3:
            raise ValueError('Truncated material comparison')
        variants[mode] = data
    for a,b in [('legacy','principled'),('legacy','layered'),('principled','both'),('layered','both')]:
        difference = mae(variants[a],variants[b])
        if not difference:
            raise ValueError('Inactive material: '+a+' vs '+b)
        info[a+'_vs_'+b] = difference
    ref = pixels(still, 'alpha_on')
    if ref != pixels(still, 'motion_off'):
        raise ValueError('Identical controls diverged')
    delta = {}
    for name in ('alpha_off', 'motion_on', 'dof_on', 'maps_off', 'normal_off',
                 'roughness_off', 'point_off', 'area_off', 'opaque', 'color_off', 'aa_1spp'):
        delta[name] = mae(ref, pixels(still, name))
        if not delta[name]:
            raise ValueError('Inactive variant: ' + name)
    info['mean_absolute_display_code_change_0_255'] = delta
    high = pixels(still, 'reference')
    errors = {name: mae(high, pixels(still, name)) for name in ('aa_1spp', 'alpha_on')}
    if not errors['alpha_on'] < errors['aa_1spp']:
        raise ValueError('Subpixel convergence regression')
    info['display_mae_vs_reference'] = errors
    for name, folder, patterns in [
        ('black_hole', bh, ['hero.png', 'hero.json', 'beam*.png', 'preset*.png', 'ab.png']),
        ('still_life', still, ['*.png', '*.json', 'validation.txt', 'studio.hdr']),
        ('', base, ['inputs.json', 'tests.log']),
    ]:
        target = out/name
        target.mkdir(parents=True, exist_ok=True)
        for pattern in patterns:
            for p in folder.glob(pattern):
                shutil.copyfile(p, target/p.name)
    (out/'black_hole/CREDITS.txt').write_text(
        'Milky Way panorama: ESO/S. Brunier, CC BY 4.0, cropped/lensed and colour adjusted.\n'
        'https://www.eso.org/public/images/eso0932a/ https://creativecommons.org/licenses/by/4.0/\n'
        'Spectral presets: CIE 2019, DOI 10.25039/CIE.DS.xvudnb9b, CC BY-SA 4.0.\n')
    (out/'metrics.json').write_text(json.dumps(info, indent=2))
    print('PASS', out)
