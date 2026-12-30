# Fluid Smoke Dynamics 4.1.15

**Built on and for Vodka.**

## What this mod adds

- **The game's own sun and moon light the smoke:** the real direction, color, strength and shade, read from the game. The light of the sky and neon underglow shine into it too
- **Real shadows** from the smoke on the road, walls and cars
- **Smoke from the tires that really skid,** front or rear, by how much rubber they burn and the weight on them
- **Other cars smoke too,** up to 16 at once, and so do bikes, trucks and trailers
- **Dust from dirt, sand and gravel** in the color of the ground, just from driving
- **Snow spray** from the tires on snow and ice
- **Smoke that hits walls,** piles up, slides along them and fills garages
- **Hot tire tracks** that keep smoking after a burnout
- **Rain, snow, cold and wind** that change the smoke
- **Slow motion and pause** that the smoke follows
- **Separate presets for tire smoke, dirt dust, sand dust and snow:** Realistic, Strauss Zelnick (big, soft and slow), OLD (close to 2.3), or your own settings
- **142 settings in the VISE menu,** in English, with presets for slower graphics cards



https://github.com/user-attachments/assets/57d2c256-ac93-43a3-a455-2ebd7f9ea285

*Recorded in the game with an earlier version.*

Every cloud is simulated in 3D. Based on **Volumetric Drift Smoke 2.3 by robin00795**, who made the original mod and the core this one is built on.

## Photos

![Day and night burnouts in the game, with headlights and blue underglow in the smoke](docs/photos.jpg)

*In the game, recorded with an earlier version.*

![Test scenes: smoke from a scooter, a motorbike, cars and trucks in 4.0 and 4.1](docs/test_tire_sizes.png)

*Test scenes outside the game: since 4.1, the size of the smoke follows the size of the tire.*

## What to go and try

**Drifting.** Smoke peels off whichever tires are really skidding, front or rear, slams into the road, spreads and rolls outwards.

**Burnouts.** Fine streams whirl around the spinning wheel and up through the arch, then swallow the car. Stop, and the rubber you left on the road keeps smoking until it cools.

**Donuts.** The rear of the car sweeps the smoke outwards as it swings, and it curls back in behind you.

**Next to a wall.** Smoke piles up, slides along it and spills over low barriers.

**Street meets.** Other cars light up their tires too. By default the nearest six can smoke at once, and you can go up to 16.

**Anything from a scooter to a truck.** A thin tire makes a thin stream. A wide one makes a wall of smoke. Trailers and trikes work too, a motorbike's front tire only smokes when the brake locks it or nearly does, and planes puff at each tire when they touch down.

**Dirt roads.** Just drive. Dry dirt and gravel throw up dust in the color of the ground under your tires. Dirt hangs in the air, gravel drops fast. No drift needed.

**Beach shenanigans.** Tear across dry sand and drag a sandy cloud behind you that slowly settles. Donuts kick up even more.

**Night meets.** What headlights and street lamps light up on the road and walls shines back on the smoke. On a clear night outside the city, the moon lights it too. **Lamps From The Game** on the Advanced page, under Experimental, lets the lamps themselves light the smoke. It is experimental and off by default, because it can flicker.

**Snow.** Spin the tires on snow or ice and they throw up white, heavy spray that falls back down quickly.

**Neon.** Underglow lights the smoke around the car, and the body and wheels cast shadows in it. **Underglow Shadow** sets how dark they are.

**Golden hour.** Low sun turns the smoke warm, and smoke between you and the sun glows. Drift out from behind a house and the smoke goes from shade to sun. Houses, trees and cars cast their real shade into it, with softer edges farther from what casts them.

**Garages.** Smoke collects under the ceiling, fills the room with haze and drifts out through open doors and windows. **Session Haze** sets how much haze stays, and 0 is none. Outside, smoke thins out and is gone.

**Driving through it.** Blast through a cloud at speed and it billows and trails behind the car. Other cars and people on foot stir it as well.

**Bad weather.** Wet ground and wet tires don't smoke. Pull under a bridge, spin the tires dry, and the smoke comes back. Wind carries it away.

**Going big.** Set Smoke Height to Uncapped and watch smoke climb over the street until the wind takes it.

**Slow motion.** The smoke slows down with the game and freezes when you pause, so you can line up a shot.

## Compared with the original

| | Original 2.3 | Fluid Smoke Dynamics 4.1.15 |
|---|---|---|
| Who makes smoke | Your car, rear tires | Your car and up to 16 others, from the tires that skid |
| Size of the plume | The same for every tire | Follows the size of the tire |
| Light | One average color for the whole cloud | The game's own sun and moon, the sky and underglow shine into the smoke |
| Shadows | Inside the smoke only | Also on the road, walls and cars |
| Walls | Smoke goes through | Smoke piles up and slides along |
| Indoors | Same as outside | No rain, only the wind that comes in, and smoke gathers under the ceiling |
| Dirt, sand, gravel | Same smoke as on asphalt | Dust in the color of the ground, also from just driving |
| Snow and ice | Same smoke as on asphalt | Snow spray |
| Weather | No effect | Rain, snow, cold and wind |
| Slow motion and pause | Smoke runs on | Smoke follows the game |
| After a burnout | The trail fades | Hot tire tracks keep smoking, and haze can build up indoors |
| Height | One | Low, Medium, High, Uncapped |
| Settings | 36, in a French text file | 142, in the VISE menu, in English, with smoke presets |

**What it costs your graphics card:** a long burnout is the heavy part, about 9.7 ms a frame on an RTX 4090 at 1080p in an earlier 4.1 version. The original took 2.7 ms. Both were measured outside the game at different times, so take it as a rough comparison. On a slower card, start with a Performance Preset.

[Every change since 2.3](CHANGES_SINCE_2.3.md) · [Version history](CHANGELOG.md) · [Sources on smoke and light](docs/smoke_research.md)

## You need
- **Vodka 0.8.1 or later, with VISE**
- An NVIDIA RTX card
- DLSS and Ray Reconstruction turned on in the game's options

## Install
1. Close the game.
2. Download the zip from Releases and unpack it.
3. Run `INSTALL.bat`. If it cannot find the game, drag the game folder into the window.

**Install by hand**
1. Close the game.
2. Download `Fluid_Smoke_Dynamics_4.1.15_files_only.zip` from Releases and unpack it.
3. Place both `.asi` files in your VISE plugins folder: `Vodka\bin\plugins`.
4. Optional, for the recommended settings: put `Fluid Smoke Dynamics.ini` in the same folder. It replaces your own settings if you have any.
5. Start the game.

The settings are in the VISE menu, under Extensions & Custom Menus. Game running slow? Start with **Performance Preset** on the Simple page.

## Good to know
- Not tested on LMB, but it should work.
- Drive straight for a few seconds first, so the mod can measure how your wheels turn.
- Other cars smoke up to about 65 m away. Their smoke is softer when they are farther from your car.
- Some ceilings and walls are still missed, so smoke can go through them. If the wall finder gives you trouble, turn off **Find Walls and Ceilings** on the Simple page.
- At dusk, at dawn and in dark places, the sun and moon do not light the smoke directly yet.
- Headlights and flashlights show no beam in the smoke for now. The old beams were guessed, so they were taken out.
- **Lamps From The Game** can flicker at night. It is off by default.
- At a low frame rate, a long burnout on the spot leaves more smoke in the air than at 60 frames per second.
- Light from lamps that are off screen may be missing.
- The game's own tire smoke is hidden for every car. You can turn that off.

## Build it yourself
The source of 4.1.15 is in `Fluid_Smoke_Dynamics_4.1.15_source.zip` under Releases. You need Visual Studio with C++, the Windows SDK, and a copy of the VISE source, which is not included. Put that copy in a folder named `vise` here, then run `build.bat`. `test.bat` runs the tests outside the game.

## Credits
- **robin00795**: the original mod, including the 3D smoke simulation, the connection to DLSS and hiding the game's own tire smoke
- Volumetric Drift Smoke for Cyberpunk 2077: the simulation the original was ported from
- MinHook by Tsuda Kageyu (BSD license, in `package/licenses`)
