# Flashlights & More

Lights for Arma Reforger: a bright handheld flashlight that you aim where you look, and a crewed searchlight on a tripod. Each comes in a high-power (HP) and a low-power (LP) version.

## Which light to pick

| Light | Range | Used as | Cost | Good for |
| --- | --- | --- | --- | --- |
| **Flashlight HP** | 90 m | Handheld | 5 supplies | Open ground |
| **Flashlight LP** | 45 m | Handheld | 5 supplies | Buildings and close woods |
| **Searchlight HP** | 360 m | Crewed tripod | 50 supplies | Airfields and long approaches |
| **Searchlight LP** | 180 m | Crewed tripod | 50 supplies | Checkpoints and small bases |

The LP versions are separate items. They reach half as far as the HP versions and have half the brightness. The models, beam shapes, stances and controls are the same. The description of each light in the game also states its range.

## Flashlight HP and LP

Both are held in the hand, never clipped to the character. You can carry one of each.

- **Two ways to hold it.** On its own, the flashlight is raised beside the head. With a pistol out, it is held in a crossed-wrist stance and the pistol can still be aimed and fired.
- **Follows the pistol.** The stance works while aiming down the sights and when the pistol is lowered. When the pistol is fully lowered, the light moves up beside the head.
- **Stronger than the stock flashlights.** The HP version reaches 90 m and the LP version 45 m, compared with 40 m for the stock ones.
- **Beam like a real flashlight.** A small bright centre of about 6° fades quickly into a wide, dim spill of about 64°. The spill is a little brighter than in real life, so you can see around you.
- **Stays lit when dropped.** If the holder dies with the light on, it falls to the ground and keeps shining until someone picks it up.
- **Own model and textures.**

Both are in the US, USSR and FIA arsenals under equipment, and cost 5 supplies each.

### Controls

These are the game's own flashlight controls, shown with their default bindings.

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Take out or put away | Tap `L` | Hold D-pad up |
| Light on or off | Hold `L` | Double-press D-pad up |

If you also carry a stock flashlight, the handheld one is used first. If you carry both the HP and the LP version, the key works with the one you have out.

## Searchlight HP and LP

A lamp on a tripod with a battery box, crewed by one person like an emplacement.

- **Turns all the way round.** The operator holds both handles, walks around the tripod with the lamp, and can tilt it from 35° down to 60° up.
- **Two ranges.** The HP version reaches 360 m and the LP version 180 m. The beam is narrow, as on a real searchlight: a bright centre of 4 to 5° with very little light around it, about 0.5% of the brightness of the centre.
- **Easy to switch.** Whoever operates it uses the flashlight key (`L`, or D-pad up). Anyone standing next to it can use the action on the lamp.
- **Can be destroyed.** It breaks when it takes enough damage.

In Game Master both are listed with the tripods of the US, USSR and FIA. Both are also in the list for building emplacements and cost 50 supplies each.

## Good to know

- While lying down with a pistol, the flashlight uses the raised hold.
- The flashlight cannot be held together with a pistol inside a vehicle, or while climbing or swimming.
- All of the lights get dimmer towards the end of their range.
- The game does not draw a light that reaches more than about 500 m from your camera. If you stand further along a searchlight's beam, the mod therefore draws the far part with a second light on your PC. It leaves the far part out when something blocks the beam before it.
- Multiplayer was tested with two players on a hosted game. Dedicated servers have not been tested yet.

## Working on the mod

1. Clone or download this repository into your Arma Reforger addons folder.
2. In the Arma Reforger Tools launcher, add the existing project `addon.gproj` and open it.

The mod only depends on the base game. `resourceDatabase.rdb` is not in the repository because Workbench creates it.

## License

Copyright (c) 2026 BrandenCmd. Licensed under the [Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike). In short, and without replacing the [full text](LICENSE):

- Credit the author.
- No commercial use.
- Use it in Arma games only.
- Share adapted versions under the same license.

The flashlight and searchlight prefabs are based on base game prefabs, and the mod uses base game animations, sounds, materials and icons by reference. That content belongs to Bohemia Interactive. This mod is not made or endorsed by Bohemia Interactive.
