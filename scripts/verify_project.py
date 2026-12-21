"""Cold build both independent renderers from explicitly selected inputs."""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INPUTS = {
    'black_hole': [
        'Studio.cmd', 'scripts/studio.py', 'src/studio/*', 'src/studio/demos/*.json', 'src/shaders/blackhole.comp',
        'third_party/imgui/*', 'assets/sky/milky_way.ppm', 'assets/sky/README.md',
        'assets/spectra/*', 'pyproject.toml', 'uv.lock', '.python-version',
        *[f'src/{h}.h' for h in 'core disk gpu motion pathtracer png sampling schwarzschild sky transfer'.split()],
    ],
    'still_life': ['main.cpp', 'core.h', 'materials.h', 'pathtracer.h', 'validate.cpp', 'render.py'],
}


def stage(folder, scene):
    source = ROOT if scene == 'black_hole' else ROOT / scene
    manifest = {}
    for pattern in INPUTS[scene]:
        files = [p for p in source.glob(pattern) if p.is_file()]
        if not files:
            raise FileNotFoundError(pattern)
        for p in files:
            rel = p.relative_to(source)
            target = folder / rel
            target.parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(p, target)
            manifest[rel.as_posix()] = hashlib.sha256(target.read_bytes()).hexdigest()
    return manifest


def run(folder, log, *args):
    with log.open('ab') as out:
        print('Running', *args, flush=True)
        out.write(('\n> ' + ' '.join(args) + '\n').encode())
        out.flush()
        subprocess.run([sys.executable, '-X', 'utf8', *args], cwd=folder,
                       stdout=out, stderr=subprocess.STDOUT, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spp', type=int, default=32)
    args = parser.parse_args()
    if args.spp < 2:
        parser.error('Use at least 2 spp for AA comparison')
    base = ROOT / 'build/verification' / datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    base.mkdir(parents=True)
    print(base, flush=True)
    manifest = {name: stage(base/name, name) for name in INPUTS}
    (base/'inputs.json').write_text(json.dumps(manifest, indent=2))
    log = base/'tests.log'
    run(base/'still_life', log, 'render.py', 'validate')
    run(base/'still_life', log, 'render.py', 'suite', '--spp', str(args.spp))
    run(base/'still_life', log, 'render.py', 'materials', '--spp', str(args.spp))
    run(base/'black_hole', log, 'scripts/studio.py', '--test')
    from audit_results import audit
    audit(base)


if __name__ == '__main__':
    main()
