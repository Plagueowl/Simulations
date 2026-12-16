# Trefoil vortex

Open viewer.html for the completed GPU run, or Run.cmd to regenerate it. The slider steps through time. The image shows the first detected filament along each viewing ray with depth coded by color. topology.csv contains the numerical measurements. See the [main readme](../../README.md) for the tools you need.

## Model

The complex field obeys i dψ/dt = −½ ∇²ψ + (|ψ|² − 1)ψ on a periodic cube of side 32. The initial vortex is the zero set of u² − v³ on the unit three-sphere mapped into the box. A smoothed amplitude suppresses density at the core. This is an excited initial state and can emit sound. Strang splitting alternates nonlinear phase rotations with spectral kinetic evolution using separable GPU radix-2 FFTs. Time and length are dimensionless.

For every lattice face, the code sums the wrapped phase differences around its four edges. A winding links the two neighboring cell centers. Connected components of these links count filaments. A cube with degree other than two has ambiguous connectivity. A change in component count is evidence of reconnection. This does not classify the knot type of each resulting loop.

## Resolution check

Run.cmd --grid 64 and Run.cmd --grid 128 reproduce the saved topology-64.csv and topology-128.csv comparisons. Run.cmd --grid 256 increases resolution further. The timestep scales with squared grid spacing. --steps overrides the default end time of 15. The CSV gives exact sample times, approximately 0.25 apart.

The first sampled change from one component to three appeared at 8.88 and 9.00 on the two grids. Both ended with four components. Finite sampling brackets the event time. The colored projection alone cannot establish which strands touch.

[How superfluid vortex knots untie](https://www.nature.com/articles/nphys3679)
