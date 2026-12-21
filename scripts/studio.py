"""Build the standalone Windows Studio and assemble shared shader functions."""
from pathlib import Path
import os, subprocess, sys, concurrent.futures

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
build = Path("build/studio")
build.mkdir(parents=True, exist_ok=True)
vendor = Path("third_party/imgui")
src = Path("src/studio")
base = Path("src/shaders/blackhole.comp").read_text(encoding="utf8")

def part(a, b):
    start = base.index(a)
    return base[start:base.index(b, start)] + "\n"

# Reuse the tested RK4, camera, noise, Planck LUT and legacy material functions.
shared = (part("#version", "vec3 sky(") + part("float thermalProfile", "float materialDensity")
          + part("float umbraPatch", "#endif") + part("vec3 cameraDirection", "void main()"))
shader = shared + (src/"material.glsl").read_text(encoding="utf8") + "\n" + (src/"trace.glsl").read_text(encoding="utf8")
(build/"trace.comp").write_text(shader, encoding="utf8")
cxx = os.getenv("CXX","g++")
flags = [cxx, "-O2", "-std=c++17", "-I"+str(vendor), "-fopenmp"]
def compile_unit(path):
    obj = build/(path.stem+".o")
    headers = list(vendor.glob("*.h"))
    if path.parent==src:
        headers += list(src.glob("*.h"))+list(Path("src").glob("*.h"))
    if not obj.exists() or any(p.stat().st_mtime_ns > obj.stat().st_mtime_ns for p in headers+[path]):
        subprocess.run(flags+["-c",path,"-o",obj],check=True)
    return obj
with concurrent.futures.ThreadPoolExecutor(3) as pool:
    objs = list(pool.map(compile_unit, sorted(vendor.glob("*.cpp"))+[src/"main.cpp"]))
exe = build/"Studio.exe"
if not exe.exists() or any(o.stat().st_mtime_ns>exe.stat().st_mtime_ns for o in objs):
    pending = build/("Studio.next."+str(os.getpid())+".exe")
    subprocess.run(flags+objs+["-o",pending,"-lopengl32","-lgdi32","-luser32","-ldwmapi","-limm32","-lole32","-luuid","-lwindowscodecs","-lcomctl32"],check=True)
    try:
        pending.replace(exe)
    except PermissionError:
        print("Studio.exe locked. Running the new build:",pending)
        exe=pending
if "--build" not in sys.argv:
    subprocess.run([exe,*sys.argv[1:]],check=True)
    if "--test" in sys.argv:
        checks = Path("output/studio/checks")
        for group in [["baseline","isotropic","no_bundle","no_boost","no_doppler","no_gravity",
                       "nebula","diffraction","bloom"],["tone"+str(i) for i in range(4)],
                      ["preset"+str(i) for i in range(8)],["ui","ab"]]:
            if len({(checks/(name+".png")).read_bytes() for name in group}) != len(group):
                raise RuntimeError("Duplicate comparison images: "+str(group))
        if (checks/"wide4k.png").read_bytes()[16:24]!=bytes.fromhex("00000f0000000870"):
            raise RuntimeError("4K output dimensions")
        print("PASS 4K, presets, optics, A/B and shader switch comparisons")
