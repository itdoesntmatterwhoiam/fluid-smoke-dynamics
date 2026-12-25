FLUID SMOKE DYNAMICS 4.1.3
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
- light goes through it: bright where the sun, a flashlight or headlights hit it,
  darker behind, with a shadow on the road, walls and cars;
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
1. The game on PC with Vodka 0.8.1 or later. This mod was built on and for Vodka.
   Not tested on LMB, but it should work.
   Other launchers (VIctory...): not tested.
2. VISE (mod loader), installed on Vodka.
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
   the Vodka folder into the window and press Enter.
   (By hand: copy what is in "files" to VISE's plugins folder,
    Vodka\bin\plugins.)
3. Start the game, get in a car, drift.
Before 3.7 this mod was called Volumetric Drift Smoke, with files named
fumee_drift.* and drift_smoke_menu.asi. The installer saves those, and the Light
edition if it is there, in "bin\Fluid Smoke Dynamics backup". Then it takes them
out of plugins, because two smoke mods must not run at once, and carries your
settings over. (By hand: take them out yourself. Your fumee_drift.ini is carried
over the first time you start the game.)
It asks whether to use the new recommended settings (in the "recommended" folder)
or keep yours. If you switch, yours are saved as
"Fluid Smoke Dynamics.before_4.1.ini".
To go back: run UNINSTALL.bat, then copy the saved files into plugins.

UNINSTALL: UNINSTALL.bat (or delete "Fluid Smoke Dynamics.*" and
"Fluid Smoke Dynamics Menu.asi" in bin\plugins). It deletes your settings too.

SETTINGS
--------
Open the VISE menu and go to Extensions & Custom Menus:
- Fluid Smoke Dynamics - Simple: the main settings. On/off, amount on asphalt, opacity, brightness,
  height, dispersion, quality and its drop-off, duration, gravity, simulation
  speed, wind, performance.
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
  "Light Beams": how strongly flashlights and headlights light the smoke.
  "Fine Smoke Close to the Car": smoke around your car on cells half the size. Costs
  GPU time only while your tires smoke.
  "Other Vehicles' Dust Amount": dust of other cars on loose ground. 1 is as much as yours.
  "Smoke Color Temperature": -1 cool, 1 warm. 0 is neutral: only the light of the game colors it.
  "Smoke Hits Walls": smoke piles up at walls and barriers and slides along them.
  "Measured Car Shape" (Advanced): learns the real shape of your car while it stands.
  "Underglow in Smoke": how strongly underglow lights the smoke. 0 is none, 1 is realistic.
  "Underglow Shadow": the dark shape of the car in that smoke. 0 is none, 2 is dark and sharp.
  "Session Haze" and "Session Haze Time": the light fog that smoke leaves in closed
  air, such as a garage. Outside there is none: smoke thins out and is gone.
  "Maximum Lifetime": the most seconds smoke, dust or haze can stay. At 600, haze
  indoors follows Session Haze Time alone.
  "Ground" sliders: smoke on each kind of ground, as a share of asphalt. Rain
  uses the Wet Roads share and turns loose ground to mud; snowy weather uses the
  Snow share everywhere.
  "Tire Whirlpool": how strongly a spinning tire whirls the smoke around it. Best
  seen at Medium height; at High the cloud soon hides the wheel.
  "No Smoke on Wet Ground": no smoke or dust on anything wet. On by default.
  Off: "Smoke on Wet Roads" sets how much is left.
  "Other Vehicles That Smoke": how many other vehicles can smoke at once, nearest
  first, up to about 65 m away. 0 is only your own.
  "Dust": amount, density and linger (how long it hangs in the air) for dirt,
  sand, gravel and grass, each on its own.
  "Dust Weight": how much the kind of ground decides how dust moves.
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
- Fluid Smoke Dynamics - Advanced: fine tuning. Emission, tires and car, air movement,
  detail, light and color, game lighting, rendering.
Changes are saved by themselves. Each page ends with "Restore Defaults", which
resets that page only.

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

SLOWER GRAPHICS CARD? On the Simple page, under Performance:
- "Performance Preset": High, Medium, Low or Very Low. Start with Low and go up.
  A preset sets everything below; your own values come back with Own Settings.
- Or choose Own Settings and try, most useful first:
  "Smoke Resolution": size of the smoke image. 0.5 is a good start.
  "Smoke Ray Steps": steps through nearby smoke. Try 48.
  "Distant Step Size": steps through distant smoke. Try 2.
  "View Distance": how far away smoke is drawn, in meters.
  "Light Ray Length": how far light is followed through the smoke, in meters.
  "Light Ray Detail": how finely light is followed.
- Still too slow: lower "Pressure Steps" on the Advanced page, or turn off
  "Use Game Lighting".

LIMITS
------
- The mod finds out how the game stores the speed of each wheel by watching cars
  roll for a few seconds, once. It keeps that in "Fluid Smoke Dynamics.wheels".
  The mod's journal in the plugins folder then says "wheel spin is measured".
  Until then burnouts smoke at the rear tires. A new version of the game may need
  a new version of this mod for it.
The smoke is not part of the game's own ray tracing. It reads the result of it
(sun, sky, lamps, shadows, bounced light) from the surfaces on screen. Light from
things off screen is only remembered for a while, and the sun's path is
approximate. Shadows in the smoke come from the road that is on screen.
The color and strength of headlights are measured once for each car, from the road
they light, and then remembered. Until a car has been measured, its beam is like
most others.
The game does not tell a mod where the sun stands or what blocks it. "Light Shafts"
(Advanced) are therefore off: they change when the camera turns.
How hard a tire spins is measured when the game reports it, else estimated.

IF SOMETHING IS WRONG
---------------------
Look in the mod's log file, beside the plugin in bin\plugins:
- "connected to the DLSS of Vodka" (or "launcher"), then "smoke engine ready" = all is well;
- "settings added to the ViSE menu" = the two pages are in the menu;
- "from the game: surface color yes" = the new lighting has what it needs;
  "NO" = the light is estimated from the picture instead;
- "ground lookup works" = smoke follows the kind of ground; "every ground counts
  as asphalt" = the game did not answer;
- "people stir the smoke", "objects stir the smoke" = they were found;
- "headlights are on", "a flashlight is on" = that lamp lights the smoke;
- "color banding removal on" = dark smoke is smoothed after DLSS;
- "no camera in the DLSS call" = turn on Ray Reconstruction;
- "DLSS never found" = DLSS is off or the card is not NVIDIA.
After an error the mod turns itself off and the game's own smoke comes back.

A fork of Volumetric Drift Smoke 2.3 by robin00795, whose simulation was ported
from Volumetric Drift Smoke (Cyberpunk 2077).
Uses MinHook (BSD license, see the licenses folder).
