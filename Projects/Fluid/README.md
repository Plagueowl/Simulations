# Fluid

Double-click **Run.cmd** on Windows. The app opens with a slow-motion drop into the 3D tank. The opening drop repeats until you use a control. Press **Tab** to switch between 3D and the [2D lab](#2d-lab). The experiment you leave waits for you.

Want to see what the CPU and GPU do when the ball hits the water? Open **PathMap/index.html** in your browser. The [animated map](PathMap/README.md) lets you follow one bit of water from the code to the screen.

![A steel ball under the surface with a ring of water and spray above it](Impact3D.png)

## 3D tank

Click the water to drop an object there. Drag to turn the tank. Scroll to zoom. Press **Space** to pause or resume and **N** to advance by 2 milliseconds.

### Try these experiments

1. **Drop test** starts with a steel ball. Press R to repeat the drop. Slow the clock to 0.1× and pause just as the ball breaks the surface. Tap N to watch the thin ring rise and break into spray.
2. **Waves** makes a current move back and forth at one end. Click two spots with the Ripple tool. Watch the waves overlap, then bounce off the walls. Turn the wave maker off and try a higher viscosity.
3. **Boiling** starts with water at 100 °C and a 10 kW heater. Turn the heater off and watch the bubbles already in the tank finish rising. Switch to the Temperature view, set cooler water and turn the heater back on. The water close to the heater warms first.
4. **Still water** gives you a calm tank. Choose Wood and click on the left. Choose Steel and click on the right. With the same size and release height, which one comes back up? Select Readings to compare weight and buoyant force for the last object.

![Bubbles rising over the heating plate, with mist above the water](Boiling3D.png)

| Control | What it does |
| :--- | :--- |
| 1, 2, 3, 4 | Choose the setups above |
| Ball or Cube | Pick a shape. The material, density, size and release height apply to the next object. |
| Drop here or Ripple | Choose what a click on the water does |
| Drop now or D | Drop at the centre. The tank can hold up to 12 objects. |
| Clear | Remove the objects and leave the water moving |
| R | Refill the tank with the current settings. Drop test also releases the selected object. Changing fill depth resets the tank. |
| B | Set the water to 100 °C and turn on the heater. Use the Heat tab to warm it gradually instead. |
| Speed button | Cycle through 0.1×, 0.25×, 0.5× and 1× playback |
| Home, H, F11 | Reset the view, open the guide or toggle full screen |
| Export CSV or E | Save the 3D history in the project's `exports` folder |

**Wave height** measures the difference between the highest and lowest sampled parts of the main surface, including the cavity left after impact. The graph shows both heights above the bottom. **Spray parcels** counts isolated parcels more than 1.8 cm above the initial fill line. Several parcels can form a single visible drop. **Wet** estimates how much of the latest object is underwater.

The Water, Temperature, Speed and Height views look at the same instant. For the colour maps blue is low and yellow is high. The graph and CSV provide numerical readings. The CSV stores heights in metres, speed in m/s and evaporation in kg. It samples every 16 ms of simulated time. The latest object's centre height and submerged fraction are zero when the tank is empty of objects.

### How the water moves

The tank floor is 38.4 × 24 cm. At the default depth of 10.8 cm the app starts with 368,640 small parcels of water. Each carries a position, velocity, temperature and remaining liquid mass. They can move freely in all three directions.

The GPU combines [particles and a grid](https://www.cs.ubc.ca/~rbridson/fluidsimulation/2006/) in a hybrid PIC/FLIP solver. Each step takes 0.002 simulated seconds.

1. Transfer momentum from the parcels to the faces of a 64 × 56 × 40 grid. Mark cells containing water, air and objects.
2. Apply gravity, the wave maker, heating, temperature-dependent viscosity and buoyancy. The pressure calculation keeps neighbouring parcels from piling up or spreading too far apart. At the free surface the pressure of the air is the reference.
3. Transfer the change in velocity back to the parcels. Mix in some of the grid velocity to reduce noise. Move the parcels and resolve contacts with walls and objects.
4. Reconstruct the surface from parcel density on a 128 × 112 × 80 grid. Trace the camera rays through it to show reflections, refraction and underwater objects.

### Why wood floats and steel sinks

The code estimates the submerged volume at the local water level. [Archimedes' principle](https://openstax.org/books/university-physics-volume-1/pages/14-4-archimedes-principle-and-buoyancy) gives the upward force.

```text
Mass = object density × object volume
Weight = mass × gravity
Buoyant force = water density × submerged volume × gravity
Floating fraction at rest = object density / water density
```

Water density is 998.2 kg/m³. The wood preset uses 550 kg/m³, so about 55% of a floating wooden ball should sit below the surface. The steel preset uses 7,850 kg/m³. Even fully submerged, it weighs more than the water it displaces.

The solver also includes drag from relative speed, an estimate of the water accelerated during entry, collisions between objects and moving boundaries that push liquid out of the way. A small correction redirects some water near a fast impact upward and outward to approximate a splash sheet thinner than a grid cell.

### What happens at boiling point?

The plate heats parcels near the bottom. Water carries heat as it moves and exchanges heat with neighbouring cells. At normal pressure this model uses [100 °C and 2,257 kJ/kg for vaporisation](https://www.nea.gov.sg/docs/default-source/cmd-documents/energy-efficiency/industrial-sector/scem/chps.pdf#page=65).

```text
Heat supplied = heater power × time
Temperature rise below boiling = heat / (water mass × 4,182 J/(kg·K))
Mass evaporated = heat left over at 100 °C / 2,257,000 J/kg
```

For example, 10 kW applied for 2 seconds at boiling gives an ideal loss of about 8.86 g. The test run gave 8.83 g. Evaporated mass comes out of the liquid parcels. The vapour production rate controls bubble formation and a rising current near the plate. The visible mist represents small condensed droplets.

### 3D limits

This is an interactive model. The bubble plumes and mist are simplified. The app does not solve a separate gas flow or calculate individual bubble sizes, surface tension or changes in boiling point with pressure. The temperature shortcut supplies heat instantly. The energy calculation applies to the heater.

The objects move and collide without spinning. Cubes stay upright. Submerged volume, drag, splash shape and wave readings are estimates. The surface can break apart, but invisible extensions of the walls keep spray in the simulation. There is no spill onto the desk. Changes to viscosity in this lab keep the other properties of water. Use the 2D lab for shear thinning, dye and detailed material comparisons.

The main files are [Tank.comp](Tank.comp) for the water, [Tank.h](Tank.h) for object motion and evaporation, [Tank.frag](Tank.frag) for the surface and [TankTests.h](TankTests.h) for checks.

## 2D lab

Choose **2D lab** at the top or press Tab. You get a 32 cm wide, 18 cm tall tank full of liquid. Drag to stir it. Add dye, heat a patch or draw a wall. Everything happens in the same tank, so you can watch how one change affects the rest.

![Blue and orange dye curling around two jets](Fluid.png)

The 2D lab opens 5.15 seconds into Twin jets so there is already something to see. Press **R** to start from rest. The clock measures simulated seconds.

### Try this first in 2D

1. Press **2** for Convection. Warm liquid starts at the bottom and cooler liquid starts at the top.
2. Watch for about four seconds. Press **Space** when the warm fingers start to curl.
3. Click **Compare**. The left side shows temperature and the right side shows viscosity. Drag the white line across a curl. The same warm finger should show up as a patch of lower viscosity.
4. Right-click **Fluidity** above the tank to change the right side. Now the warm finger has higher fluidity. Read the scales at the bottom of the picture. Each map uses its own colours.
5. Right-click in the liquid to place **P**. Open **Guide** and then **Equations** to see the values used there. Close the guide and press Space. Click one of the four readings below the tank to plot it over time.

![Temperature on the left and local viscosity on the right, 4.38 seconds into convection](Compare.png)

## What can I change?

| Key | Setup | What to look for |
| :--- | :--- | :--- |
| 1 | Twin jets | A cold blue jet and a warm orange jet push in opposite directions. Turn off Jets to watch their motion die away. |
| 2 | Convection | A hot floor and a cold roof keep the liquid moving. Turn gravity down to zero and reset to isolate conduction. |
| 3 | Cylinder | A pump moves liquid past a round obstacle. Two outer lanes bring it back. Look for small rotating pockets behind the cylinder. |
| 4 | Moving lid | A moving top wall drags the liquid underneath. Watch the vertical dye stripes bend. |
| 5 | Still tank | The tank starts at 20 °C with no pump. Add a spot of dye, heat it from below or build your own channels. |

![Dye following a recirculating current around the cylinder](Tunnel.png)

Selecting a scene loads its starting settings. **Reset** keeps your controls and liquid, clears hand-drawn walls and restores the scene. A liquid button changes material properties throughout the tank while keeping the current motion and temperatures.

### Three experiments

**Does thick liquid stop sooner?** Select Moving lid and Water. Press R. After three seconds, turn off Lid. Record the RMS speed on the Readings tab as it slows. Repeat with Syrup. To isolate viscosity, repeat with Water and change only the viscosity slider. The liquid presets also change density and heat properties.

**Does heat travel without flow?** Select Still tank, Temperature and Heat. Set gravity to zero on the Flow tab. Heat one small patch. Raise conductivity on the Heat tab to see the patch spread faster. Restore gravity to see the warm patch rise. Changing the reference temperature alone moves the buoyancy reference. Use **Set whole tank to reference** to set the current temperature everywhere.

**Can stirring change thickness?** In Still tank, choose Shear thinning. Turn off **Heat changes viscosity**. Compare Shear rate and Viscosity while dragging the Stir brush. Look at the edge of the moving patch. Try a flow index of 1, then raise it above 1 to get the opposite effect.

## Controls

| Action | Control |
| :--- | :--- |
| Pause, resume, take one small step | Space, then N to step |
| Restart the current setup | R |
| Choose playback speed | Click the speed button to cycle through 1×, 2×, 4× and 0.25× |
| Stir, add dye, heat, cool, draw a wall or erase | Select a brush and drag. Scroll to change its radius. Erase fills a spot with still, clean liquid at the reference temperature. |
| Choose dye | Click one of the four colour dots. Dye follows the liquid and does not change its density. |
| Move the probe | Right-click the tank or drag with Probe. Moving it starts a new history. |
| Compare maps | C or Compare. Left-click a map name for the left side and right-click for the right. Drag the divider. |
| Toggle pump, heaters or lid | F |
| Toggle direction arrows, 2 cm grid and streamlines | A, G and S |
| Save readings | E for the probe history. Shift + E for a snapshot of every cell. Both write CSV files into `exports` beside this README. |
| Open the guide, enter full screen or exit | H, F11 and Esc |

The guide pauses the clock. The graph under the tank shows the last six simulated seconds. Older readings stay in the probe history until you move the probe, restart or change scenes. For long runs the app keeps roughly the latest 12,000 to 24,000 samples.

## How to read the maps

- **Dye** shows the coloured tracer. **Temperature** shows degrees Celsius. The dye colour can stay the same even as its temperature changes.
- **Speed** shows how fast a patch moves. Arrows show its direction. Streamlines follow the velocity at the current instant. A speck of dye can take a different path as the current changes.
- **Pressure** is relative to the average pressure in the liquid. The background pressure from the weight of the liquid has been removed. The display can therefore go below zero.
- **Vorticity** measures local rotation. Positive values mean anticlockwise. **Shear rate** measures deformation. A region can spin almost as a single piece and have little shear.
- **Viscosity** shows resistance to deformation. **Fluidity** shows its reciprocal. Both maps use a logarithmic scale to show large ranges. The chart in Flow holds the current shear rate at P fixed and varies temperature. The dot marks P.
- **Density** shows the estimate used for thermal buoyancy. Only the buoyancy force uses the density change. The mass density used for momentum stays fixed.

## The equations

The app updates 512 × 288 cells with a width of 0.625 mm each. Each step advances time by 1/320 of a second. The equations below use metres, seconds, kilograms and pascals. Temperature differences are the same in degrees Celsius and kelvin.

### Viscosity and fluidity

The viscosity slider sets the zero-shear value at 20 °C. Water uses a [temperature fit for liquid water](https://www.doria.fi/bitstream/handle/10024/182789/hognabba_kim.pdf?isAllowed=y&sequence=2#page=19) scaled to pass through that value. With T in °C and heat sensitivity s, the code calculates

```text
F(T) = 10 ^ {247.8 s [1/(T + 133.15) − 1/153.15]}
μ₀(T) = μ₂₀ F(T)
```

Turning off the temperature effect sets F to 1. The next step uses a simplified [Carreau law](https://ansyshelp.ansys.com/public/views/secured/corp/v252/en/pdf/Ansys_CFX-Solver_Modeling_Guide.pdf#page=76). The shear rate γ̇ is in inverse seconds. The time constant is 0.4 s.

```text
μ = μ₀(T) [1 + (0.4 γ̇)²] ^ ((n − 1)/2)
φ = 1 / μ
ν = μ / ρ
```

The flow index n sets how viscosity responds to shear. Below 1 the liquid thins as shear increases. At 1 the shear factor is 1. Above 1 it thickens. The solver limits the final viscosity to 0.15 through 1,500 mPa·s.

[IUPAC defines fluidity](https://goldbook.iupac.org/terms/view/F02450) as the reciprocal of dynamic viscosity. Divide the displayed mPa·s by 1,000 first to get Pa·s. Kinematic viscosity ν measures how quickly momentum spreads.

| Water temperature | Model viscosity | Reference viscosity | Model fluidity |
| :--- | :--- | :--- | :--- |
| 20 °C | 1.002 mPa·s | 1.002 mPa·s | 998 (Pa·s)⁻¹ |
| 40 °C | 0.652 mPa·s | 0.653 mPa·s | 1,535 (Pa·s)⁻¹ |
| 60 °C | 0.463 mPa·s | 0.466 mPa·s | 2,159 (Pa·s)⁻¹ |

The reference column comes from the [water properties table, section 7](https://prod-sitefinity-library.kappro.com/docs/ppi2pass-library/default-document-library/ppi-errata/fe/femerm_2018.pdf#page=12). Oil, Syrup and Shear thinning use example values. Their temperature curves scale the water fit to make comparisons easy. They do not describe a measured brand or mixture.

![Values of the equations at a point in the cool liquid](Readings.png)

### Flow, pressure and gravity

The solver uses the [incompressible momentum equation](https://www.comsol.com/multiphysics/fluid-flow-conservation-of-momentum-mass-and-energy) with viscosity that varies from cell to cell. Let u be velocity, p be pressure and D be the rate of deformation. The sum below runs over both directions in the tank.

```text
∇·u = 0
D = (∇u + transpose(∇u)) / 2
γ̇² = 2 Σᵢⱼ Dᵢⱼ²
ρ [∂u/∂t + (u·∇)u] = −∇p + ∇·(2μD) + ρ (a_buoyancy + a_drive)
ρ_est = ρ [1 − β (T − T_ref)]
a_buoyancy = g β (T − T_ref) upward
```

The [Boussinesq approximation](https://www.comsol.com/blogs/using-the-boussinesq-approximation-for-natural-convection/) makes warmer patches rise when β is positive. Gravity g and the expansion coefficient β are adjustable. The drive term represents pumps and stirring. The moving lid sets a speed at the top boundary.

### Heat and dye

The flow carries both heat and dye. Heat also spreads by conduction. [Friction converts motion into heat](https://www.research.kobe-u.ac.jp/csi-viz/members/kageyama/docs/dissipation_function.pdf#page=1). That effect is usually tiny at these speeds.

```text
α = k / (ρ cₚ)
∂T/∂t + u·∇T = α ∇²T + μ γ̇² / (ρ cₚ) + S_T
∂C/∂t + u·∇C = D_dye ∇²C + S_dye
```

Here k is conductivity, cₚ is heat capacity per kilogram, C is the dye concentration in each colour channel and D_dye sets the rate at which dye spreads. S includes brushes and fixed sources. Pumped scenes slowly fade dye to keep new streaks visible. The cylinder pump also clears dye in the return lanes. Temperature stays between 5 and 95 °C.

### What happens in one step?

1. Trace each sample back through the flow. Use a forward and reverse pass with a bounded MacCormack correction to keep narrow colour bands sharp.
2. Spread heat and dye between neighbouring cells. Add heating, cooling and pump effects. Calculate local shear, viscosity and buoyancy.
3. Solve the viscous forces with an implicit iteration. Normal stresses act at cell centres. The two velocity components share shear stresses at cell corners. Solid walls stop the flow and insulate the liquid.
4. Solve a pressure equation on five grid sizes. Subtract the pressure gradient to reduce the flow imbalance in each cell. The **RMS divergence** reading shows the imbalance left after this step.

The [fluid simulation notes from UBC](https://www.cs.ubc.ca/~rbridson/fluidsimulation/) explain the staggered grid and pressure step. In this project, velocities sit on cell faces and pressure sits at the centre.

The Readings tab also gives the Reynolds number `Re = ρ |u| L / μ` at P using the tank height L = 0.18 m and the Prandtl number `Pr = μ cₚ / k`. RMS speed is the square root of the mean squared speed. Kinetic energy per kilogram is half the squared RMS speed.

## 2D limits

This is a two-dimensional, fully filled tank with one liquid. It leaves out the free surface, bubbles, surface tension, evaporation, freezing, compressibility and motion out of the screen. The temperature model assumes small density changes. The most extreme slider combinations can exceed that assumption.

The grid smooths small eddies. Transport can lose or gain some dye and heat. The pressure and viscosity solves use a fixed amount of work each step, so very thick liquids, narrow passages and strong stirring are approximate. The speed button sets a target. Slower hardware can run behind it. Use the simulated clock when measuring time.

## Running, moving and testing

Keep the whole folder together. **Run.cmd** uses paths relative to this folder. The included 64-bit Windows build needs a driver with OpenGL 4.3 compatibility support. Keep `Fluid.exe`, `Flow.comp`, `View.frag`, `Tank.comp` and `Tank.frag` together inside `build`.

**Build.cmd** builds the C++17 source with the Visual Studio x64 C++ tools and Windows SDK. Run.cmd rebuilds when a source file changes. It checks for a nearby `Tools/Set-SimulationEnv.ps1` or `Simulations/Tools/Set-SimulationEnv.ps1`. You can also use a Visual Studio x64 Native Tools prompt or set `SIMULATION_TOOLS` to the folder containing the setup script.

Run these examples in PowerShell inside the project. Use fresh names for images and CSV files.

### 3D commands

```powershell
.\Run.cmd test3 "water-checks.log" 140
.\Run.cmd tank "impact.bmp" 1 0.238 0 1680 1050
.\Run.cmd tank "wood.bmp" 1 1.60 0 1600 1000 1 5 1 1
.\Run.cmd tank "boiling.bmp" 3 1.6 0 1680 1050
.\Run.cmd csv3 "impact.csv" 1 2
```

For **tank**, give a file name, preset number, simulated seconds, map number, width and height. Optional arguments are frame count, steps between frames, material number, shape, camera angle and tilt in radians. Map numbers 0 to 3 select Water, Temperature, Speed and Height. Materials 1 to 4 select Wood, Rubber, Stone and Steel. Shape 0 is a ball and 1 is a cube.

The 3D tests check still water, surface waves, impact speed, spray, floating, sinking, level drift, heating, evaporation, a crowded tank and switching between labs. The last argument sets the number of groups of 40 steps per long test, from 16 to 160.

### 2D commands

```powershell
.\Run.cmd test "checks.log" 50
.\Run.cmd csv "probe.csv" 2 10
.\Run.cmd grid "tank.csv" 3 3.8
.\Run.cmd capture "jets.bmp" 1 5.15 0 1600 1000
.\Run.cmd capture "compare.bmp" 2 4.38 1 1600 1000 1 16 1 0 5
```

The tests check a still tank, water viscosity, fluidity, heat balance, rising warm liquid, pressure correction, damping, sealed walls, shear response, extreme controls and the interface. The optional number after the log sets how many groups of 80 steps to run per driven scene.

After the capture file name, the arguments are scene number, time in seconds, map, width, height, frame count, steps between frames, side tab, liquid and optional right map. Maps count from 0 for Dye to 8 for Density in the order shown. Tabs count from 0 for Flow. Liquid 0 uses the scene default and 1 through 4 follow the button order. Multiple frames create numbered BMP files.

CSV coordinates start at the bottom left. Velocities use m/s. Viscosity uses Pa·s. Pressure uses Pa. A wall row has blank liquid values. The command-line probe samples every 0.05 simulated seconds and includes the end time.

The liquid equations are in [Flow.comp](Flow.comp). [Solver.h](Solver.h) schedules the steps and measures the results. [View.frag](View.frag) draws the maps. [Tests.h](Tests.h) contains the physics checks.
