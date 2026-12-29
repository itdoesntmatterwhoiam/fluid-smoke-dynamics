# What changed since the original 2.3

Fluid Smoke Dynamics is based on Volumetric Drift Smoke 2.3 by robin00795. The core is theirs: the 3D smoke simulation, the connection to DLSS, hiding the game's own tire smoke, and the smoke flowing around cars. This page compares 2.3 with 4.1.14 directly. Things added and later removed between the two are left out. The version-by-version history is in [CHANGELOG.md](CHANGELOG.md).

## At a glance

| | Original 2.3 | Fluid Smoke Dynamics 4.1.14 |
|---|---|---|
| Language | French | English (French settings files still work) |
| Settings | 36, in a text file | 142, in the VISE menu and in the file |
| Light on the smoke | One average color for the whole cloud | Follows the game's own sun and moon, the sky and underglow through the smoke |
| Shadows | Inside the smoke, from one fixed direction | Inside the smoke and on the road, walls and cars, from the real light direction |
| Height | One | Low, Medium, High, Uncapped |
| Ground | Same smoke everywhere | Depends on the surface, rain and snow |
| Older smoke | 50 cm layers, up to 10 m high | 25 cm layers near the road, up to 44 m high |
| GPU time in a long burnout, RTX 4090 at 1080p | 2.7 ms | About 9.7 ms in an earlier 4.1 version (measured separately, so a rough comparison) |

## Light and shadows
- Light passes through the smoke: bright on the side it hits, darker behind, glowing when the light is behind thin smoke.
- The sun and moon come from the game itself: direction, color, strength and shade. All other light comes from what the game shows on the surfaces around the smoke.
- Lamps From The Game: headlights, street lamps and other lamps light the smoke, from the list the game itself keeps. Experimental and off by default, because it can flicker.
- Underglow lights the smoke under your car and the nearest other one, in its real color. The body and wheels cast shadows in it, and Underglow Shadow sets how dark they are.
- The smoke casts a shadow on the road, walls and cars.
- Smoke in the shade of a house, a tree or a car stays dark. The edges of the shade get softer with distance.
- Sun shafts and shades fade in and out instead of jumping. Sun Shaft Fade sets how fast.
- Thick smoke has a limit to how bright it gets, so it never glows white by itself.
- The Shadows slider controls the smoke's shadows, on itself and on the world.
- Smoke takes the light of the spot it is in. In complete darkness it is black.
- Low sun colors the smoke. Smoke gets whiter in cold weather.
- Smoke shows in smooth surfaces.
- Less color banding in dark scenes.

## Tires and other cars
- Smoke comes from the tires that really skid, front or rear, including wheelspin, slides and locked brakes. In 2.3 it always came from the rear tires.
- The size of the plume follows the size of the tire, from a scooter to a truck. The width of a tire is estimated.
- Every tire is judged on its own: motorbikes that lean, wheelies, trailers, trikes and quads. The front tire of a motorbike smokes when the brake locks it or nearly does. Planes give a short puff at each tire when they touch down.
- Traffic that only brakes or drives off makes no smoke.
- Tire Heat: a tire has to get hot before it smokes, so a short chirp stays clean. You can turn it off.
- A tire on a person or an animal makes no smoke.
- Other vehicles make smoke and dust by the same rules: 6 at once by default, up to 16, to about 65 m away.
- Wet tires do not smoke until spinning has thrown the water off.

## Shape and movement
- Four heights. Low stays under a foot, Medium reaches about the roof, High goes well above it, and Uncapped rises as far as heat and wind take it.
- Smoke hits the road, spreads and rolls outwards.
- Smoke piles up at walls near your car, slides along them and spills over low barriers.
- The mod finds roofs, walls and openings around the smoke. Inside there is no rain and only as much wind as comes in. Smoke collects under the ceiling and leaves through open doors and windows, never through walls.
- Close to your car the smoke is worked out on cells of 6 cm, so streams and edges are finer, and it follows the measured shape of the car.
- In donuts and slides, the swinging car sweeps the smoke around.
- The smoke follows the speed of the game: it slows down in slow motion and stands still in a pause.
- A spinning tire whirls smoke around the wheel and through the arch.
- Cars that drive through the smoke drag it along. People and loose objects leave wakes too.
- The game's weather wind and gusts move the smoke.
- Hot tire tracks: the rubber left on the road keeps giving off low, dense smoke until it cools.
- Session Haze: in closed air, such as a garage, a light fog can build up. You choose how much and how long it stays. Outside, smoke thins out and is gone.
- Light dust hangs in the air longer than tire smoke.
- Softer edges, without straight cuts where the smoke gets thin.
- New sliders for dispersion, expansion, gravity, simulation speed, how long the trail stays and the longest time anything can stay.

## Ground and weather
- Asphalt, concrete, stone, metal, wood, dirt, mud, sand, gravel, grass and snow each have their own amount.
- Driving on dirt, sand and gravel raises dust, also without a burnout. Its color is measured from the ground under each tire.
- Tires throw up snow on snow and ice. It is white, heavy and falls back quickly, with its own amount, thickness and linger.
- Dirt dust floats, sand settles, and gravel dust drops fast. Each has its own amount, density and linger settings.
- Wet ground makes no smoke, and rain turns loose ground to mud. You can switch smoke on wet ground back on.

## Menu and settings
- A preset each for tire smoke, dirt dust, sand dust and snow. Changing one never changes the others.
- Find Walls and Ceilings can be turned off.
- Turning the mod off and on clears all smoke.
- Two pages in the VISE menu, Simple and Advanced. Changes are saved by themselves.
- Restore Defaults on each page, and a MAX Realism switch that gives your own values back when turned off.
- Values that were fixed in the code can now be changed.

## Performance and installing
- Performance presets for slower graphics cards, from High to Very Low, or separate sliders for each part.
- View Distance up to 1000 m.
- Smoke Quality, Quality Drop-Off and GPU Budget. Above the budget, the smoke lowers its own quality.
- The installer saves your previous version and settings, and can keep your current settings.
- Automatic tests outside the game cover both ways of connecting to DLSS, the menu, and going back to 2.3.

## Worth knowing
- It is heavier than 2.3. If you want speed first, the original is the better choice.
- Light from things off screen is only remembered for a while.
- At dusk, at dawn and in dark places, the sun and moon do not light the smoke directly yet.
- Headlights and flashlights show no beam in the smoke for now.
- Built on and for Vodka. Not tested on LMB, but it should work.
- It still needs an NVIDIA RTX card with DLSS and Ray Reconstruction on.
