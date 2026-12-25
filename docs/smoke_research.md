# Sources behind version 3.6

Existing papers, talks and reports by other people. Nothing here was written by us except the notes on what each group changed in the mod.

**How they were read:** most as abstracts, summaries or search results, not cover to cover. GPU Gems 3 chapter 30 was read as a full page. No formula in the mod is claimed to be copied from a paper; the numbers were set with our own test renders and one light calculation (see "Checked by calculation").

**The gap:** few papers measure burnt-rubber smoke itself. The closest are tire wear, brake and road dust studies. Rubber smoke here is therefore general smoke physics, tuned against photos and video of real burnouts.

---

## LIGHT: how the smoke has to behave (read this first)

1. **Smoke makes no light.** In a black room it is black. *Checked: every pixel is exactly 0.*
2. **One law for all light.** Sun, sky, flashlights and headlights are all dimmed by the smoke they cross, by day and by night. Only the surroundings change.
3. **A shadow inside the smoke and a shadow on the world are the same thing.** The same smoke stops the same light, so one setting (Shadows) drives both.
4. **Near side bright, far side dark, and some light always gets through.** A beam lights the surface it hits, fades inside, and leaves a faint shadow behind.
5. **Most light goes on nearly straight.** Thin smoke in front of a light glows; the same smoke lit from behind the camera looks weaker.
6. **Light bounces many times in thick smoke.** That is why thick smoke turns white and soft inside, and thin smoke stays see-through: smoky, not milky.
7. **Milky only when there is a reason:** a lot of smoke, or cold damp air.
8. **Whatever shades the road shades the air above it.** A lamp post cuts a dark shaft through the smoke, down to its shadow on the road.
9. **Nothing painted.** No light where the game has none, and no rays without something that blocks the light.

### Light through smoke and clouds
1. Billeter, Sintorn, Assarsson: Real-time multiple scattering using light propagation volumes - https://www.cse.chalmers.se/~uffe/multi_scatter.pdf
2. Premože et al. 2004: Practical rendering of multiple scattering effects - https://cseweb.ucsd.edu/~ravir/HRPIEG.pdf
3. Neural six-way lightmaps - https://arxiv.org/abs/2604.03748
4. Wrenninge, Kulla, Lundqvist 2013: Oz: the great and volumetric - https://fpsunflower.github.io/ckulla/data/oz_volumes.pdf
5. Wrenninge: Art-directable multiple volumetric scattering - https://history.siggraph.org/?p=89868
6. DreamWorks 2012: The clouds of Puss in Boots (talk)
7. Hillaire 2020: Physically based sky, atmosphere and cloud rendering - https://blog.selfshadow.com/publications/s2020-shading-course/hillaire/
8. Hillaire 2015: Physically based and unified volumetric rendering in Frostbite (talk)
9. Hillaire 2016: Physically based sky, atmosphere and cloud rendering in Frostbite (course)
10. Wronski 2014: Volumetric fog (talk)
11. Kovalovs: Volumetric effects of The Last of Us Part II (talk)
12. Novák et al. 2018: Monte Carlo methods for volumetric light transport - https://cs.dartmouth.edu/wjarosz/publications/novak18monte.html
13. Bouthors et al. 2006: Real-time realistic illumination and shading of stratiform clouds
14. Bouthors et al. 2008: Interactive multiple anisotropic scattering in clouds - https://hal.inria.fr/inria-00333007
15. Schneider 2015, 2017, 2023: Nubis cloud rendering (three talks) - https://advances.realtimerendering.com
16. University of Washington: thesis on atmospheric cloud rendering
17. Kallweit et al. 2017: Deep scattering - https://arxiv.org/abs/1709.05418
18. Zhou et al. 2008: Real-time smoke rendering using compensated ray marching - https://www.microsoft.com/en-us/research/publication/real-time-smoke-rendering-using-compensated-ray-marching/
19. Jensen, Christensen 1998: Light transport in scenes with participating media using photon maps
20. Stam 1995: Multiple scattering as a diffusion process
21. Kajiya, Von Herzen 1984: Ray tracing volume densities

*Used for:* rules 2, 4, 5 and 6; five scattering steps, each softer than the last; long steps through empty air.

### Which way a particle sends light
22. Jendersie, d'Eon 2023: An approximate Mie scattering function for fog and cloud rendering - https://research.nvidia.com/labs/rtr/approximate-mie
23. Draine 2003: Scattering by interstellar dust grains - https://arxiv.org/abs/astro-ph/0304060
24. arXiv 2202.01607 - https://arxiv.org/abs/2202.01607

*Used for:* rule 5, a strong forward part plus a weak backward part.

### Beams, shafts and shadows
25. Jarosz et al. 2008: The beam radiance estimate for volumetric photon mapping - https://cs.dartmouth.edu/wjarosz/publications/jarosz08beam.pdf
26. Engelhardt, Dachsbacher 2010: Epipolar sampling for shadows and crepuscular rays
27. Chen et al. 2011: Real-time volumetric shadows using 1D min-max mipmaps
28. Baran et al. 2010: A hierarchical volumetric shadow algorithm - https://groups.csail.mit.edu/graphics/volumeshadows/
29. Wyman: Voxelized shadow volumes
30. Lokovic, Veach 2000: Deep shadow maps - https://graphics.stanford.edu/papers/deepshadows/
31. Jansen, Bavoil 2010: Fourier opacity mapping
32. Salvi et al. 2010: Adaptive volumetric shadow maps
33. McGuire, Enderton 2011: Colored stochastic shadow maps
34. VFOM-GS - https://arxiv.org/abs/2612.03104

*Used for:* rules 3, 4 and 8; the maps of how much smoke lies towards the sun, the sky and each lamp.

---

## MOTION

### Simulating smoke
35. Fedkiw, Stam, Jensen 2001: Visual simulation of smoke - https://graphics.stanford.edu/papers/smoke/
36. Kim et al. 2008: Wavelet turbulence for fluid simulation - https://www.cs.cornell.edu/~tedkim/WTURB
37. Narain et al. 2008: turbulence paper, UNC GAMMA - https://gamma.cs.unc.edu/turbulence/preprint.pdf
38. Selle et al. 2008: An unconditionally stable MacCormack method - https://yingjie.math.gatech.edu/publications/SFKLR.pdf
39. Bridson et al. 2007: Curl-noise for procedural fluid flow
40. Schechter, Bridson 2008: Evolving sub-grid turbulence for smoke animation
41. Differentiable curl-noise (2023)
42. Crane, Llamas, Tariq 2007: GPU Gems 3, chapter 30, Real-time simulation and rendering of 3D fluids
43. arXiv 1807.02284 - https://arxiv.org/abs/1807.02284

*Used for:* sharp transport without ripples, curls that stay alive, no smoke inside cars.

### Rising, widening and drifting off
44. Morton, Taylor, Turner 1956: Turbulent gravitational convection from maintained and instantaneous sources
45. The same model revisited, Journal of Fluid Mechanics 2015
46. Scorer 1957: Experiments on convection of isolated masses of buoyant fluid
47. Romps 2020: work on rising thermals
48. Breidenthal: work on entrainment in thermals and plumes
49. arXiv 1804.09326 - https://arxiv.org/abs/1804.09326
50. arXiv 1906.07224 - https://arxiv.org/abs/1906.07224
51. Briggs: Plume rise predictions (NOAA repository, item 33598)
52. University of Delaware 1996 and 1997: plumes in a crossflow
53. Daysmoke 2005: smoke plume model
54. arXiv 2501.08343 - https://arxiv.org/abs/2501.08343
55. arXiv 2012.07246 - https://arxiv.org/abs/2012.07246

*Used for:* the Uncapped height. A warm cloud pulls in air, widens, slows down, and is then carried by the wind.

### Behind vehicles: tires, dirt and sand
56. Etyemezian et al.: vehicle-raised road dust (EPA)
57. DTIC ADA495634, ADA478550 and ADA591485: dust from military vehicles (three reports)
58. Kacer et al. 2024: tire particles - https://pubs.rsc.org (article d4ea00055b)
59. OSTI 1243293
60. Skea et al. 2000: SAE paper 2000-01-0487
61. Chalmers theses 504780 and 536667: flow around wheels
62. Dassanayake: thesis on wheel flow
63. University of Southampton 42972; Durham University 3124: wheel and wake flow
64. MDPI 12/17/3340: vehicle wake study
65. Krajnović: simulations of flow around vehicles
66. Midya, Symon 2025
67. SAE 2014-01-0597
68. MDPI Atmosphere 11/1/39
69. Kumar, IIT Delhi: road dust
70. Chen, Fu, Wegman 1999: Real-time simulation of dust behavior generated by a fast traveling vehicle - https://doi.org/10.1145/333296.333366
71. Chen, Fu 1999: companion paper on vehicle dust
72. University of Nevada, Reno: DiRT, dust in real time
73. Mavros 2019: tire temperature and wear (Loughborough 9224234)
74. Persson: rubber friction and heating - https://arxiv.org/abs/1007.2713 and https://arxiv.org/abs/1512.01359

*Used for:* smoke that starts at the tire, sideways roll-out, drag behind passing cars, dust that grows with speed.

### Color and how far you can see
75. Mulholland, Croarkin 2000: Specific extinction coefficient of flame generated smoke
76. Mulholland, Choi: smoke extinction measurements
77. Jin 1978: Visibility through fire smoke
78. Atmospheric Chemistry and Physics 15, 12159 (2015)
79. Atmospheric Chemistry and Physics 25, 9737 (2025)
80. EGUsphere 2024-3159
81. AGU 2012: dust optics study

*Used for:* thin fresh smoke slightly blue, thick smoke white, dust in the color of the ground, and the light haze after a session.

---

## Checked by calculation

`build/mc.py` follows 40,000 rays of light through a thick layer of smoke. It returns 0.50 to 0.54 of what a white wall would. The shader gave 0.49, and was then raised by 15 % to about 0.56, because fresh rubber smoke is assumed to absorb a little less light than the calculation did. That last step is a judgement, not a measurement.
