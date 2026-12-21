# Black hole rendering and studio path tracing

Advanced Computer Graphics 2026, Topic 1. Two independent renderers share an evaluation package.

[English code and evidence guide](evidence/CodeGuide.pdf) · [OFF / ON plates](evidence/) · [Tests](results/tests.log) · [CPU validation](results/validation.txt) · [GPU timings](results/timings.csv)

![Interactive camera](results/BlackHole.png)

Milky Way panorama by [ESO/S. Brunier](https://www.eso.org/public/images/eso0932a/), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), projected, filtered and color adjusted.

![Tea still life](results/StillLife.png)

## Run on Windows x64

Extract the entire tree to a writable folder. Run commands from the root in PowerShell. Use Python 3.12 and MinGW-w64 g++ with C++17 and OpenMP on PATH. Studio needs desktop OpenGL 4.3 and a compatible driver. The two core renderers require no Python packages. The first launch compiles the programs locally. Keep the compiler runtime DLLs on PATH.

- Double-click **Studio.cmd** or run `python scripts/studio.py`. Keys 1 to 6 select cameras, Space toggles animation, Tab toggles controls and R restores the selected preset. Left drag orbits and right drag changes direction. The initial camera is stored in `src/studio/demos/startup.json`. The last session is stored separately under output.
- Run `python still_life/render.py preview --spp 16` for a quick CPU check. The diagnostic layout contains the moving metal piece. Run `python still_life/render.py plate --style 3 --spp 256` for the 4K tea scene. Then run `python still_life/denoise.py jade_4k_3` to reproduce the presentation filter with NumPy and Pillow installed. This offline render is substantially slower than the preview.
- For a single automated image, copy a preset JSON to a writable scratch path and run `python scripts/studio.py --stills 1280 720 4 scratch.json`. The PNG is written next to the input.

## Reproduce the checks

Run the following in order. The first command stages both source trees into fresh directories, compiles them, runs the control matrix and checks pixel data and automated UI states. It requires a graphics session. The last command requires NumPy, Pillow and Windows Arial. Use a working copy because it regenerates the evidence and measured results.

```powershell
python scripts/verify_project.py --spp 32
python scripts/measure.py
python scripts/evidence.py
```

The first stage writes build/verification and output/verification. The second writes build/measure and output/studio/demo-bench. The third collects the latest run in results and evidence. The measured CPU controls use fixed per-pixel seeds. The exposure-cache check requires identical PNG bytes within one run. GPU timings depend on power state, driver and load. The measurement file lists full-frame and crop errors in that order for each filter. All error values in that file use 8-bit display values. The separate equal-sample check in tests.log uses linear luminance.

The optional features in the guide are candidates for evaluation. The inhomogeneous atmosphere and motion blur use dedicated comparisons. SAH changes traversal cost and should leave the picture unchanged. No independent credit is requested for plasma dynamics or separate volumetric emission.

## Source map and attribution

- `src/studio/` contains the interactive renderer and its presets. `scripts/studio.py` assembles shared functions from `src/shaders/blackhole.comp` with the Studio material and tracing shaders. The larger shared file also contains historical branches outside the Studio program.
- `still_life/` contains the CPU renderer, geometry, materials, validation and optional guided postprocessing.
- [ImGui](third_party/imgui/LICENSE.txt) supplies the user interface under MIT. See the [panorama credit](assets/sky/README.md) and [CIE spectral data license](assets/spectra/README.md). CIE 1931 observer data, DOI 10.25039/CIE.DS.xvudnb9b, CC BY-SA 4.0.
- This individual course project used AI assistance in development, testing and documentation. Third-party materials retain their own licenses. No blanket license is granted for the coursework.
- Rebuild the English guide with `pdflatex CodeGuide.tex` twice from evidence. The individual written report is distributed separately from the code.
