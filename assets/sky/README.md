# Background asset and credit

**ESO/S. Brunier** — The Milky Way panorama, eso0932a.

- Source page: https://www.eso.org/public/images/eso0932a/
- Download: https://cdn.eso.org/images/large/eso0932a.jpg
- Usage: https://www.eso.org/public/outreach/copyright/
- License: Creative Commons Attribution 4.0 International, https://creativecommons.org/licenses/by/4.0/
- Retrieved: 2026-11-30. Source SHA-256: `60400C92C54B7C1BD12299C69E83B16E5B6256E7DABACC478C021758ECD28179`.
- Derived PPM SHA-256: `08548984A55BDA00FB11BEA4988C8654B3C4FE08DEA0B5DC7850A71C5F15820F`.

`eso0932a.jpg` is the published 6000×3000 photographic, processed full-sphere panorama. It is not raw, radiometrically calibrated HDR, and represents the sky seen from Earth rather than the actual environment of a particular black hole. The panorama's horizontal Galactic plane is used as the runtime equator; longitude zero and orientation are scene conventions, not an astrometric coordinate calibration.

`milky_way.ppm` now preserves the source's **6000×3000** pixels. Regenerate it using `./scripts/prepare_sky.ps1` from the repository root; no image resizing or sharpening occurs in the default path. The script uses Windows PowerShell/.NET only. For a smaller comparison asset use `-Width 2048 -OutputFile milky_way_2048.ppm`; resizing decodes sRGB, area averages in linear light and re-encodes sRGB for storage.

The renderer decodes sRGB and applies an artistic radiance scale of 0.18. **Only the photograph's own stars are enabled by default.** The former extra 1200 fictional baked Gaussian stars are disabled: at the previous low texture resolution they introduced wide bright blobs and duplicated an already star-rich image. `--sky-stars 1` restores them for diagnostics; this legacy model's width is in source texels, not an astrophysical stellar angular size. `--sky-texture PATH` selects a comparison PPM in both offline rendering and the viewer. The earlier 2048×1024 asset had SHA-256 `6FF9160557C579943E96A0FA3846407E0AC7A862C5DE4C4B84DA3E844B1C1CCC`.

At runtime the image is mipmapped in linear light with spherical solid-angle weights, sampled after geodesic escape, brightness-adjusted and gravitationally lensed. Arbitrary even source sizes are supported, including odd intermediate mip dimensions without dropping rows/columns. No generative AI was used to modify this asset. Preserve the credit **ESO/S. Brunier** beside published renders or in the visible credits of a video. The viewer displays it, and exports include a credits sidecar. Do not describe the photographic radiance values or optional added stars as calibrated observations.
