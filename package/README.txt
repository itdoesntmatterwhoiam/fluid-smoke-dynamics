FLUID SMOKE DYNAMICS @VERSION@
==========================
A fork of Volumetric Drift Smoke 2.3 by robin00795.

Real smoke, simulated in 3D, when you drift or do a burnout:
- curls leave the tires that skid, slowly thicken and rise. The mod measures how
  fast each wheel turns, so front, rear and all-wheel drive smoke where they
  should, and locked brakes smoke too. A tire has to get hot before it smokes;
- other vehicles make tire smoke and dust as well;
- a spinning tire catches the smoke and whirls it around the wheel and through
  the arch;
- your car, other cars, people and loose objects push the smoke and leave wakes;
- a trail stays on the road and fades away;
- light goes through it: bright where a lamp hits it, darker behind, with a
  shadow on the road, walls and cars;
- smoke in the shade of a house or a car stays dark;
- the mod adds no lights of its own: in the dark the smoke is dark;
- a light haze stays in the air after a burnout session;
- it rolls over the road and follows wheel spin, wind and rain;
- how much there is depends on the ground. Dry dirt, sand and gravel give dust in
  the real color of the ground, also from just driving, from every tire. On grass
  it is the brown soil under it. Dirt floats, sand settles, gravel is heavy and
  drops fast;
- wet ground and wet tires never smoke. Under a bridge the tires have to spin
  themselves dry first;
- cars that drive through it drag it along behind them.
The game's own tire smoke is hidden (for every car).

YOU NEED
--------
1. The game on PC with Vodka or LMB (LarpMoreBetter), 0.8.1 or later.
   Other launchers (VIctory...): not tested.
2. VISE (mod loader): comes with LMB, installed separately on Vodka.
   The menu pages need a vise-menu with menu extension 1.2 or later.
   With an older one the mod still works from its settings file.
3. An NVIDIA RTX card (the mod connects to the launcher's DLSS).
4. In the game's options: DLSS on AND Ray Reconstruction on.
   Without Ray Reconstruction, the launcher does not give DLSS the camera, so there is
   no smoke (the game's own smoke stays, nothing breaks).
Nothing else to install: no ReShade, no Visual C++.

INSTALL
-------
1. Close the game.
2. Run INSTALL.bat. It looks for the game by itself. If it cannot find it, drag
   the game folder (LMB or Vodka) into the window and press Enter.
   (By hand: copy what is in "files" to VISE's plugins folder,
    LMB\bin\plugins for LMB.)
3. Start the game, get in a car, drift.
Before 3.7 this mod was called Volumetric Drift Smoke, with files named
fumee_drift.* and drift_smoke_menu.asi. The installer saves those, and the Light
edition if it is there, in "bin\Fluid Smoke Dynamics backup". Then it takes them
out of plugins, because two smoke mods must not run at once, and carries your
settings over. (By hand: take them out yourself. Your fumee_drift.ini is carried
over the first time you start the game.)
It asks whether to use the recommended settings (the Realistic preset)
or keep yours. If you switch, yours are saved as
"Fluid Smoke Dynamics.before_@VERSION@.ini".
To go back: run UNINSTALL.bat, then copy the saved files into plugins.

UNINSTALL: UNINSTALL.bat (or delete "Fluid Smoke Dynamics.*" and
"Fluid Smoke Dynamics Menu.asi" in bin\plugins). It deletes your settings too.

SETTINGS
--------
Presets, on the Simple page under Main, set the look. Tire Smoke, Dirt Dust (with
gravel and grass), Sand Dust and Snow each have their own, and changing one never
changes the others. "All Presets" sets all four at once and shows "Mixed" when
they differ.
- Realistic: the default, the same as "Restore Defaults".
- Strauss Zelnick: big, soft smoke that rises high and thins out slowly.
- OLD: the look of version 2.3. It turns no feature off.
The ground presets set the shape, amount and thickness of the dust. Its color always
comes from the ground; "Ground Color in Smoke" sets how strongly.
- Own Settings: your own sliders.
A preset fills in the sliders. Change one and that preset becomes Own Settings. Your own
values are kept and come back when you choose Own Settings, also after a restart.
"Bring Back Earlier Own Settings" returns the ones that a slider changed inside a
preset, or "Restore Defaults", replaced. Presets change only the look, not on/off,
hiding the game's smoke, wind set by hand or the performance settings.
"MAX Realism", while on, overrides parts of a preset.

Open the VISE menu and go to Extensions & Custom Menus:
- Fluid Smoke Dynamics - Simple: what most players change. Main, Presets, Smoke Look,
  Dust and Snow, Light, Other Vehicles.
- Fluid Smoke Dynamics - Advanced: everything else. Performance, Smoke Shape and Layers,
  Lifetime and Haze, Smoke by Surface, Dust Details, Tires, Wind and Motion, Light
  Details, Walls and Car, Troubleshooting.
  A description that starts with EXPERIMENTAL: the setting can cause trouble.
  LITTLE EFFECT: it hardly changes the smoke.
Some of the settings, on either page:
  "Smoke Height": Low stays under a foot. Medium (default) reaches about the
  roof of the car. High goes well above it. Uncapped lets it rise as far as its
  heat and the wind take it. "Height Fine-Tune" is on the Advanced page.
  "Shadows": all shadows the smoke makes, on itself and on the world. 1 is
  realistic, 0 is none.
  "Smoke Layering": how layers of smoke add up. Natural keeps thick smoke
  gray-white, Veil always lets something show through, Classic is as in 3.7.
  "Brightest Smoke": the brightest it can get, compared with white paper.
  "Low Smoke" and "High Smoke": density, brightness, edges, turbulence and
  lifetime of the smoke near the road and of risen smoke. In between, and so at
  Medium height, it is a mix of both.
  "Tire Heat": tires smoke by how hot they really get. Off: only by time.
  "Other Vehicles' Smoke Amount": their tire smoke compared with yours.
  "Sun Shaft Fade": seconds until a sun shaft or a shade in the smoke has faded in
  or out. Higher is calmer. 0 is instant.
  "Lamps From The Game" (off by default, it can flicker): at night headlights, street lamps and other lamps light
  the smoke, with the place, direction, color and strength they have in the game.
  Headlights and flashlights show no beam yet, only the light that comes back
  from the road and walls.
  "Fine Smoke Close to the Car": smoke around your car on cells half the size. Costs
  GPU time only while your tires smoke.
  "Other Vehicles' Dust Amount": dust of other cars on loose ground. 1 is as much as yours.
  "Smoke Color Temperature": -1 cool, 1 warm. 0 is neutral: only the light of the game colors it.
  "Find Walls and Ceilings": off, smoke acts as if you are in the open, goes
  through walls and does not collect in garages. Then "Smoke Hits Walls" does
  nothing, and in rain the road under a bridge or roof counts as wet.
  "Smoke Hits Walls": smoke piles up at walls, pillars and barriers, slides along
  them and spreads under ceilings. "Show Ceilings" (Advanced) draws what was found.
  "Measured Car Shape" (Advanced): learns the real shape of your car while it stands.
  "Underglow in Smoke": how strongly underglow lights the smoke. 0 is none, 1 is realistic.
  "Underglow Shadow": the dark shape of the car in that smoke. 0 is none, 2 is dark and sharp.
  "Session Haze" and "Session Haze Time": the light fog that smoke leaves in closed
  air, inside a building. Outside there is none: smoke thins out and is gone.
  "Maximum Lifetime": the most seconds smoke, dust or haze can stay. At 600, haze
  indoors follows Session Haze Time alone.
  "Smoke by Surface": smoke on each kind of ground, as a share of asphalt. Rain
  uses the Wet Roads share and turns loose ground to mud; snowy weather uses the
  Snow share everywhere.
  "Tire Whirlpool": how strongly a spinning tire whirls the smoke around it. Best
  seen at Medium height; at High the cloud soon hides the wheel.
  "No Smoke on Wet Ground": no smoke or dust on anything wet. On by default.
  Off: "Smoke on Wet Roads" sets how much is left.
  "Other Vehicles That Smoke": how many other vehicles can smoke at once, nearest
  first, up to about 65 m away. 0 is only your own.
  Dust sliders: amount, density and linger (how long it hangs in the air) for dirt,
  sand, gravel and grass, each on its own.
  "Dust Weight": how much the kind of ground decides how dust moves. Sand has its
  own: "Sand Dust Weight". "Sand Color in Dust": how strongly sand colors its dust.
  Snow sliders: the spray that tires throw up on snow and ice, and only there. Amount,
  thickness and linger. It is white, heavy and falls back quickly.
  Sliders for the whole cloud, such as Opacity, also act on dust and snow.
  "Dust From Paved Roads": faint dust from dry asphalt and the like. 0 is none.
  "Color From Tire Tracks": the color of dust is measured right behind each tire.
  It never applies to tire smoke from hard roads. "Brown Dirt Under Grass": the
  soil, not the green.
  "Dust From Driving" and "Ground Color in Smoke": dust on loose ground, and how
  strongly that ground colors its dust (0 to 10). Tire smoke from hard roads
  keeps its own color.
  "Trail Linger": how long smoke hangs around. "View Distance": how far
  away it is drawn.
  "Hot Track Smoke" and "Hot Track Time": low, dense smoke that keeps coming off
  the hot rubber your tires left on the road, and seconds until it has cooled.
  "Drive-Through Wake": how much smoke billows and trails behind a car that
  drives through it at speed.
  "Gravity": 1 is normal, 0 lets the smoke float up, up to 4 holds it down.
  "Simulation Speed": 1 is real time, 0.25 is slow motion, up to 3.
  "Use Game Lighting" turns the new lighting on or off. "MAX Realism" sets
  everything for realism; your own values come back when you turn it off.
Changes are saved by themselves. Each page ends with "Restore Defaults", which
resets that page to Realistic only.

The same settings are in "bin\plugins\Fluid Smoke Dynamics.ini". You can edit it while
playing. The menu rewrites that file, so comments you add are lost. A 2.3 file
with French names still works. A file the menu did not write is kept as
"Fluid Smoke Dynamics.before_menu.ini".

PERFORMANCE
-----------
On the author's test bench (RTX 4090, 1080p, a full drift) it takes about 6.4 ms
of GPU time per frame while there is smoke, and none without. With the presets:
High 5.9, Medium 5.0, Low 4.5, Very Low 3.7 ms. Slower cards take longer.
16 other cars smoking at once add about 2 ms.
It sleeps 20 s after the last smoke is gone, or once the tracks have cooled.
Above "GPU Budget" the smoke lowers its own quality.

SLOWER GRAPHICS CARD?
- "Performance Preset", on the Simple page under Main: High, Medium, Low or Very Low. Start with Low and go up.
  A preset sets the sliders below; your own values come back with Own Settings.
- Or choose Own Settings and try, on the Advanced page, most useful first:
  "Smoke Resolution": size of the smoke image. 0.5 is a good start.
  "Smoke Ray Steps": steps through nearby smoke. Try 48.
  "Distant Step Size": steps through distant smoke. Try 2.
  "View Distance": how far away smoke is drawn, in meters.
  "Light Ray Length": how far light is followed through the smoke, in meters.
  "Light Ray Detail": how finely light is followed.
- Still too slow: lower "Pressure Steps", also there.

LIMITS
------
- The mod finds out how the game stores the speed of each wheel by watching cars
  roll for a few seconds, once. It keeps that in "Fluid Smoke Dynamics.wheels".
  The mod's journal in the plugins folder then says "wheel spin is measured".
  Until then burnouts smoke at the rear tires. A new version of the game may need
  a new version of this mod for it.
The smoke is not part of the game's own ray tracing. Lamps come from the game. The
light of the sky and of everything around the smoke is taken from the surfaces on
screen; what is off screen is only remembered for a while.
The sun and moon do not light the smoke directly at dusk and in dark places yet.
Some ceilings and walls are still missed.
This version was made and tested for Vodka. It has not been tried in LMB yet.
How hard a tire spins is measured when the game reports it, else estimated.

IF SOMETHING IS WRONG
---------------------
Look in the mod's log file, beside the plugin in bin\plugins:
- "connected to the DLSS of Vodka" (or LMB, or "launcher"), then "smoke engine ready" = all is well;
- "settings added to the ViSE menu" = the two pages are in the menu;
- "from the game: surface color yes" = the new lighting has what it needs;
  "NO" = the light is estimated from the picture instead;
- "ground lookup works" = smoke follows the kind of ground; "every ground counts
  as asphalt" = the game did not answer;
- "people stir the smoke", "objects stir the smoke" = they were found;
- "the game's own lights are read" = lamps light the smoke;
- "color banding removal on" = dark smoke is smoothed after DLSS;
- "no camera in the DLSS call" = turn on Ray Reconstruction;
- "DLSS never found" = DLSS is off or the card is not NVIDIA.
After an error the mod turns itself off and the game's own smoke comes back.

A fork of Volumetric Drift Smoke 2.3 by robin00795, whose simulation was ported
from Volumetric Drift Smoke (Cyberpunk 2077).
Uses MinHook (BSD license, see the licenses folder).
