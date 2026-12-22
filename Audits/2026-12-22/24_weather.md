# 24 | Weather that matters (22 December 2026)

The six kinds of bad weather existed, but only wind and solar power read them.
Now a storm is something you see coming, hide from and prepare for. Nothing
here has been built or played yet.

## What the player gets

- A storm every two to seven days, two to eight game hours long. Heat comes by
  day, ice fog by night, nothing twice in a row. The strength runs from 30 % to
  100 %; all numbers below are for the full 100 %.
- **Signs.** Two game hours ahead (100 real seconds) the sky and a line of text
  tell you what is coming, and the wind picks up. A **wind spire** that turns on
  the grid feels it ten hours ahead. The **Map Board** says what is on, how long
  it lasts and what the spire feels.
- **Any roof helps**: a finished ceiling or roof piece, a field shelter, a cave,
  a wreck. Trees keep half of it off.

| Weather | Players in the open | Everything else |
|---|---|---|
| Dust storm | choke after 128 s; respirator | guns foul twice as fast, animals and raiders see 55 % less, beds lose 5 % an hour, walls wear 2.5 times as fast |
| Acid rain | poisoned after 139 s; sealed suit | sight 20 % less, beds lose 10 % an hour, walls wear 5 times as fast |
| Vent eruption | thin air everywhere; near a vent field or on cracked ground the gas chokes in 31 s and seeps in under a roof, four degrees warmer | guns foul half as fast again, sight 25 % less, beds lose 4 % an hour |
| Heat wave | two degrees warmer, twice the thirst (under a roof half as much more) | beds lose 7 % an hour, watered beds 3 % |
| Ice fog | three degrees colder; warm legs halve that, a fire helps | sight 70 % less, beds lose 9 % an hour |
| Magnetic storm | the dot of a red dot sight goes dark at half strength and up | the power grid carries up to twice the load, an Ironstag's discharge hits twice as hard |

- **Beds.** Plants beaten down are gone from the row and from the harvest; at
  least a fifth is always left. Native crops lose 40 % as much. A roof over the
  bed keeps storms off. The bed says how much was lost. New study **Pest
  Watching** (Studies tab, from the research sheet): each level 8 % less lost.
- **Scouts** stay in camp when a storm is on or in the sky.
- Creative worlds have the look of it and none of the harm.

## How it is built

- `QRWeatherRules.h`: every number and word, tested without the engine
  (`weather_rules.cpp`). The documents name the kinds and a few effects and give
  no strengths, so the strengths are ours.
- `UQRWeatherComponent` (game state): settles the next storm as soon as the last
  one ends, so signs can be shown. Walks through a night slept through instead
  of jumping: a storm that began and ended in it still did its harm once.
- `QRSky`: what the rest of the game asks (`Now`, `Cover`, `Sight`, `Vents`,
  `Jams`, `GridLoad`, `WallWear`, `Outlook`).
- Harm to players goes through `UQRExposureComponent::Feel`, the same door as
  the bad air in the wreck rooms, so the same gear helps.
- Save v16: the storm that is on, the next one, and what each bed lost.

## Fixed on the way

- Weather was never saved: a reload always cleared the sky.
- Guests saw and heard no weather and got no messages. They have their own now,
  also after a respawn and when they join in the middle of a storm.
- Two settings and three functions that nothing read are gone.

## Open

- Colonists work slower or stop outdoors in a storm (report 21) but do not walk
  to a roof. Guards see as far as ever.
- No lightning, ash fall, frost or light in the sky (`ART_NEEDED.md`).
- Body temperature as a full system stays deferred, as decided.

## Check in the editor

1. Console: `QRSetWeather DustStorm 1 4` (kind, strength, game hours), the same
   for AcidRain, VentEruption, HeatWave, IceFog and MagneticStorm;
   `QRClearWeather` ends it. Text, particles, sound; walk under a roof:
   particles gone, wind quieter, breath comes back.
2. Dust storm in the open: the breath bar runs down in about two minutes. With a
   respirator it does not.
3. A cave, the Avionics Mast hall and a hull: does each count as a roof? Stand
   under a tree: half.
4. An uncovered and a covered bed side by side through acid rain.
5. Wait for the signs of a storm, sleep through it, wake: the beds lost some,
   walls took one bad hour, no message about a storm that is over.
6. Save during a storm, load: the same storm with the same hours left.
7. Guest: sees the particles, hears the wind, reads the lines, chokes too.
8. Map Board: the weather line, with and without a wind spire.
