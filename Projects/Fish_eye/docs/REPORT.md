# Can a goldfish see out of a bowl?

## Result

Yes, in this idealized bowl. Room light can reach the fish through both the curved wall and the open water surface. Where a line of sight crosses the curved glass obliquely, outside objects can be warped or reflected out of that line of sight. Large dark patches are possible in the model where rays are trapped or return from unlit directions. Their appearance in a real bowl depends on the room, surface motion, scattering and objects in the water.

A useful distinction is between distortion introduced by the bowl and the fish's own ability to resolve detail. The room render estimates the directional pattern of light arriving at a single point in water. The retinal image depends on the real eye's optics, focus and sampling, and visual behavior also depends on processing and adaptation.

## How the eye works

Underwater, light crosses a weakly refracting cornea and enters through the pupil. The nearly spherical crystalline lens supplies most of the focusing power. A radial refractive-index gradient helps control the spherical aberration that a uniform sphere would produce. Light then forms an image at the retina, where rods and cones sample it. Many teleosts accommodate by moving the lens. Goldfish behavioral experiments measure spatial resolution and contrast sensitivity under controlled conditions. The ability to detect a pattern varies with stimulus conditions. [3–6]

![Fish eye focusing schematic](fish-eye.svg)

The viewer pairs the original point model with an optical retinal model. Both use the same spherical angular coordinates on screen. The retina lies behind the lens and therefore records an inverted image. The default display rotates its image for comparison. Press **R** to inspect the anatomical orientation.

## Goldfish lens and retinal image

Laser measurements of goldfish lenses support a continuous radial profile of the form **n²(r) = a − b r²**, with reported indices of 1.55–1.57 at the center and 1.35–1.38 at the surface. The tracer uses 1.560 and 1.365, and 1.336 for the surrounding ocular medium. The near index match between this medium and water is represented by a transparent outer eye. [3, 8, 9]

| Model parameter | Value |
|---|---:|
| Spherical lens radius | 1.5 mm in the 120 mm example bowl |
| Sampled aperture | Radius 0.62 lens radii |
| Default spherical retinal radius | 2.057 lens radii from lens center |
| Ray samples per retinal pixel | 49 |

In normalized lens coordinates, write the optical momentum as **p = n dr/ds**, where s is arc length. With **dτ = ds/n**, the ray equations give **dr/dτ = p** and **dp/dτ = −b r**. For this profile the ray is a harmonic trajectory. The code evaluates the trajectory and its next sphere intersection analytically. It uses Snell and Fresnel at the two lens surfaces. Each retinal pixel is a point opposite its corresponding bowl viewing direction. By optical reversibility, the program traces rays from that retinal point through the lens to the outside scene. The resulting light samples are weighted by their projected solid angle and lens transmission. Pixel normalization makes the rendering a relative optical image for comparison. Absolute retinal irradiance would require a calibrated scene and pupil model.

The default retinal distance minimizes the on-axis RMS spot size for a collimated beam across the chosen aperture. In the forward check, the RMS spot radius was **0.00565 lens radii** at the default distance and **0.10804** at 2.55 radii. The 2.55 setting is included as an explicit defocus comparison. It is a commonly cited cross-species ratio for fish lenses and does not determine the focal surface of this particular fitted profile. [3, 8]

The aperture is sampled around each retinal point's radial axis to preserve a wide field in the simplified spherical eye. The model uses a single wavelength, fixed lens center, spherical retina, and one eye. It approximates corneal and pupil geometry and omits spectral response, retinal sampling, neural processing and diffraction. The focus controls change the lens–retina distance for an experiment. Real goldfish accommodation involves lens movement. [9]

## Eye position and binocular field

Binocular mode uses two lens centers placed 7.2 mm apart in the 120 mm example bowl. Each axis points 72.5° away from the forward direction. Each eye has an effective horizontal sector of 175°, giving 320° of combined coverage and 30° of front overlap, with 40° unobserved behind. These parameters approximate published whole-animal horizontal coverage. Separate optical measurements report an average field of 183.6° for individual goldfish eyes. The 175° effective sector is a modeling choice that fits the combined field and overlap. The model applies this as a cone and does not derive occlusion from a scanned head or a measured pupil. [11–12]

Both eyes use a spherical gradient-index lens. In binocular mode the retina is a slightly ellipsoidal shell with transverse radius 0.96 times the axial radius. The ray tracer intersects the retinal surface along each viewing direction and uses the local surface normal for sample weighting. The aspect ratio and eye spacing are illustrative geometric parameters. They are not calibrated to a particular fish.

The panorama maps 360° of azimuth and ±65° of elevation, with forward at the center. Plum pixels lie outside the selected eye field. In the overlap, the map displays the eye whose axis is closer to the viewing direction. This can leave a seam from parallax. Left and right modes show the two distinct views. Direct-ray and reflection percentages exclude pixels outside the selected field. The map describes optical coverage, with no neural fusion or depth estimate.

## GPU implementation

The shared NVRTC helper compiles the CUDA kernel to PTX. The CUDA driver loads it and runs one GPU thread per pixel, tracing the point ray plus up to 49 retinal paths through the same room and bowl. The continuous lens, bowl spheres and room planes use analytic CUDA math. The GPU implementation uses CUDA cores. The CPU displays the resulting pixels and draws the diagnostic ray diagrams. The build was verified on an NVIDIA GeForce RTX 5090. [10]


## Materials and equations

| Region | Index used | Model |
|---|---:|---|
| Air | 1.000 | Rounded visible-light value |
| Fresh water | 1.333 | Clear, stationary, homogeneous |
| Glass | 1.520 | Representative crown glass, substitute a measured index for a specific bowl |

Values are representative visible-light indices [1]. A single index per material is used across all display colors. The real indices vary with wavelength [2].

Angles are measured from the local surface normal. Snell's law gives **n₁ sin θ₁ = n₂ sin θ₂**. When n₁ exceeds n₂, the critical angle is **θc = arcsin(n₂/n₁)**. Above it, there is no propagating transmitted ray. For water to air the critical angle is 48.61°, for glass to air 41.14°, and for glass to water 61.28°. Below the critical angle the renderer splits the ray using the mean of the s- and p-polarized Fresnel power reflectances, giving reflected weight R and transmitted weight 1 − R. At normal incidence, R is about 2.04% at water–air and 4.26% at glass–air. [1, 7]

### Flat water surface

Looking upward under flat water gives a circular view of the above-water hemisphere. Its half-angle is 48.61° from vertical and its full angular diameter is about 97.21°. Outside that circle the surface reflects underwater directions. Light that reaches the fish from outside is physically traveling air-to-water. Backward rays trace those same paths in reverse. The 30° ray shown below also produces a weaker reflection, drawn dashed.

![Transmission and total internal reflection at flat water](flat-surface.svg)

### Curved glass wall

The bowl is two concentric spheres of radii 1.000 and 1.035, cut at height 0.67 to create an opening with a flat glass lip. The water surface is at height 0.36 and the gravel surface is at −0.87. With an inner radius of 12 cm, the shell is about 4.2 mm thick. The geometry is an example. All coordinates are normalized by the inner radius.

A ray fired horizontally from the exact center strikes both spherical surfaces along their normals. It can reach the room with no angular deflection. Moving the eye sideways increases the incidence angle for some viewing directions. For a ray hitting both spherical wall surfaces below the opening, the quantity n r sin θ is conserved. Thus a ray with initial impact parameter b in water can escape through the wall on its first attempt only if **n_water b < n_air R_outer**. Here the threshold is about **0.776 inner radii**. An eye offset by 0.83 inner radii looking perpendicular to the offset exceeds that threshold and produces total reflection at the outer glass surface. The flat water surface and the lip can interrupt that spherical path. The viewer checks every intersection. [1, 7]

![Side-wall ray paths for centered and off-center eyes](curved-bowl.svg)

## Rendering method and limitations

1. Convert the pixel position to a 3D viewing direction and start the ray in water.
2. Find the nearest valid hit among the inner and outer shell, surface disk, rim annulus and gravel. Track the current medium so the two sides of each interface use the correct indices.
3. Trace both Fresnel branches until a room panel or the gravel supplies a color. At a total-reflection hit follow the reflected direction with full weight. The calculation transports radiance normalized by the index squared, with independent procedural source levels for the room and gravel.
4. Stop after 14 interface steps or below 0.001 branch weight. Unresolved paths contribute zero. This approximation can darken trapped paths. The scene uses procedural room and gravel colors with ideal smooth interfaces. The playroom uses analytic boxes and ellipsoids with stylized surface lighting. It omits surface waves, roughness, absorption, turbidity, diffraction, and forward caustic illumination.

The window, rug border, and furniture and toys are known geometric targets. Their warping comes from the traced ray paths. The equidistant display projection also changes apparent shape near the screen edge. Inspect the center and near-wall presets at identical orientation to compare how the bowl affects the view.

## Sources

1. OpenStax, *Physics*, “Refraction” and reference tables. Snell's law, example indices and critical-angle rule. [Refraction](https://openstax.org/books/physics/pages/16-2-refraction) · [Index table](https://openstax.org/books/physics/pages/a-reference-tables)
2. OpenStax, *University Physics Volume 3*, “Dispersion.” Measured change in water and crown-glass index with wavelength. [Dispersion](https://openstax.org/books/university-physics-volume-3/pages/1-5-dispersion)
3. “The optics of the spherical fish lens,” *Vision Research* (1992). Optical role of the submerged cornea and near-spherical lens. [Journal article](https://www.sciencedirect.com/science/article/pii/0042698992902225)
4. “The visual challenges of short-range navigation in teleost fish.” Review covering spherical lenses, resolution and accommodation. [Full text](https://pmc.ncbi.nlm.nih.gov/articles/PMC12952705/)
5. D. P. Northmore and C. A. Dvorak, “Contrast sensitivity and acuity of the goldfish,” *Vision Research* (1979). Behavioral spatial vision measurements. [PubMed](https://pubmed.ncbi.nlm.nih.gov/442550/)
6. “Wavelength dependence of visual acuity in goldfish” (2003). Goldfish acuity experiments across wavelengths and illumination conditions. [PubMed](https://pubmed.ncbi.nlm.nih.gov/14504891/)
7. OpenStax, *College Physics*, “Total Internal Reflection.” Critical angle and the water–air case. Fresnel implementation adapted from the existing [OptiX path tracer](../../OptixPathTracer/src/device.cu) dielectric branch. [Total internal reflection](https://openstax.org/books/college-physics/pages/25-4-total-internal-reflection)


8. D. Axelrod and colleagues, “Refractive index within the lens of a goldfish eye determined from the paths of thin laser beams,” *Vision Research* (1988). The laser-ray experiment and the fitted goldfish lens profile used here. [Full paper](https://deepblue.lib.umich.edu/bitstream/handle/2027.42/27459/0000499.pdf?sequence=1)
9. “Comprehensive optical design model of the goldfish eye and quantitative simulation of the consequences on the accommodation mechanism,” *Vision Research*. A measured schematic eye, gradient-index optics, and accommodation. [Journal article](https://www.sciencedirect.com/science/article/pii/S0042698918302402)
10. NVIDIA, *CUDA Driver API 12.8*. GPU kernel execution API used by the renderer. [Execution control](https://docs.nvidia.com/cuda/archive/12.8.0/cuda-driver-api/group__CUDA__EXEC.html)


11. S. S. Easter Jr. and colleagues, “Growth of the adult goldfish eye—I: Optics” (1977). Measured single-eye optical and retinal fields. [Journal article](https://www.sciencedirect.com/science/article/pii/0042698977900414)
12. “Normal and Adapted Visuooculomotor Reflexes in Goldfish” (1997). Reports earlier measurements of 320° combined field with 30° binocular overlap. [Journal article](https://journals.physiology.org/doi/10.1152/jn.1997.77.3.1099)
