# Kerr flash echoes

Open **viewer.html** to play the saved run. Use **Run.cmd** if you want to run it again. See the [main readme](../../README.md) for the tools you need. The CSV contains linear photon-path weights. Logarithmic display exposure makes the faint higher-order images visible.

## Experiment

Run.cmd --spin 0.7 --inclination 65 --grid 256 is the default. Spin is a/M and inclination is in degrees from the rotation axis. Try --spin 0 for Schwarzschild. Use --grid 512 for finer rays or --span 6 to zoom around the critical curve. Add --detector 110 130 to record the linear signal from that image pixel in lightcurve.csv.

The flash is instantaneous at one orbital phase on a thin transparent equatorial source, centered at radius 7 M and azimuth 0.65 rad. The screen uses distant-observer impact parameters with rays initialized at radius 100 M. CUDA integrates the separated Kerr null geodesic equations in Mino time using RK4, tracking the coordinate travel time and equatorial crossings. Each crossing samples a Gaussian emissivity patch and contributes to a one-M arrival bin. Time units are GM/c³. This is a geometric arrival-time experiment with a prescribed source. Doppler weighting, gravitational redshift in flux, polarization and plasma absorption are omitted.

## Reading the detector

first_crossing, second, third and later separate the contributions by equatorial crossing order along the backward ray. For the default run the first-crossing peak fell in [101,102) M. Higher orders are sensitive to angular sampling. The 256 and 512 reference light curves show this sensitivity, especially after 120 M. Change screen resolution and span before interpreting individual narrow peaks. These curves are relative screen-integrated weights.

[Lensing by Kerr Black Holes](https://doi.org/10.1103/PhysRevD.101.044031)


## Follow one arrival

Open viewer.html and choose First, Second or Third crossing. Each choice jumps both cameras to the peak of that crossing order and selects its brightest contributing ray. The outline on the full image identifies the independently traced detail field. Scrub the arrival slider to compare how brightness evolves at the two scales.

The photon diagram opens near the hole in the closest-approach plane of the second-crossing ray when available. Each color follows a different crossing order. Up to four distinct bright rays per order leave their respective points in the flash patch at the same time. Play photons or scrub the lower clock. Tails show the previous four coordinate-time units. The near view follows rays out to radius 12 M. Entire path to camera includes the long outgoing leg. The camera-arrival slider and photon-travel slider are independent.

The diagram uses spherical-coordinate Cartesian projections of Boyer–Lindquist positions. Euclidean line length in this drawing is not a travel-time measurement. Exact arrival times come from the integrated coordinate-time equation. Rays represent selected pixels of a finite sampled screen, and different crossing orders may select different points in the emitting patch.
