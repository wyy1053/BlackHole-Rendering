# CIE observer data

CIE 2019, Colour-matching functions of CIE 1931 standard colorimetric observer, International Commission on Illumination (CIE), Vienna, AT. DOI: https://doi.org/10.25039/CIE.DS.xvudnb9b

- Dataset: https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer
- CSV: https://files.cie.co.at/Publications-datasets/CIE_xyz_1931_2deg.csv
- Metadata: `CIE_xyz_1931_2deg.csv_metadata.json`, downloaded unchanged with the CSV on 2026-11-30.
- License specified by the metadata: **CC BY-SA 4.0**, https://creativecommons.org/licenses/by-sa/4.0/
- SHA-256: `fa663e3535a7e0763a745993a1f0a192eb0275ac46ad2d1befd7626841e713c1`.

The unchanged CSV contains 360–830 nm XYZ matching functions at 1 nm spacing. `src/disk.h` integrates Planck spectra against it and generates a runtime temperature-to-linear-sRGB table. The derived colour table uses the same attribution/share-alike terms; no precomputed derived table is distributed. Renderer code is original project code. CIE data and a colour transform do not provide an astrophysical temperature/density simulation.
