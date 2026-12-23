# 43 Rounds between depots, crops and plants, new places

2026-12-23. Backlog 9.21, 9.22, 9.23, 9.25. Rules are tested, the code is type-checked offline.
Nothing here has been built in Unreal or played.

## 9.21 Rounds between two depots, animals in harness, a cart

**What a player gets**

- At a depot: "New round to another depot". Six lines, each turned on with a press: where to, what
  goes there, what comes back, how it is carried, who goes, start. Up to six rounds at a time,
  80 m to 3 km long. The panel shows where the porter is, what they carry and why nobody leaves.
- The porter fetches the sled or the animal, loads, walks, unloads, loads the other goods and comes home.
  Near a player they do it in plain sight, sled or animal behind them. Out of sight the way is a clock.
- Long rounds start in the morning, never with a storm on the way or raiders about. A storm holds
  them up out there.
- Robbers can wait on a leg of 300 m or more, more so when a camp that has something against us
  lies within 1.5 km of the line. They take 40 to 70 % of the load and hurt the porter.
  A player within 200 m keeps them away.
- An animal in harness pulls a sled or a cart. Lead it there, crouch, F. The same again unhitches it.
- Hand Cart (Camp Workbench, Metalwork 1): 260 kg, easier than a sled on the level, slow on slopes,
  caught by trees sooner.

**Numbers** (all ours; the design only says that distant hauling follows a route)

| | |
|---|---|
| One kilometre there and back with a full sled | 20 game hours |
| Three kilometres | 60 game hours |
| Pace in sight | 1.8 m/s, 38 % less with a full sled, 15 % less with an animal |
| Robbed on one leg | 2 % a km, plus 4 to 14 % near a hostile camp, 25 % at most, up to 48 % less with practice |
| Left behind | half of the food and of the medicine |
| An animal pulls | Courser 180 kg, Tetherback 280 kg, Dray 400 kg before it is at its slowest (60 %) |

**How it is wired**

- `QRRouteRules.h` (numbers, `Tools/Tests/route_rules.cpp`), `UQRRouteDirector` on the game mode, looked
  at once a second from `UQRMissionDirector::PublishBoard`. Orders 33 to 35 of `QRSettlement` through
  `Server_Order`. Guests read `Routes` and `Stores` on the colony board, because far depots are not
  replicated to them.
- `AQRNPCColonist::RoutePace` marks somebody on a round: they count as on a trip, so no other job takes them.
- `AQRDragSled::Team` holds an animal or a porter at the rope, `UQRMountHusbandryComponent::SetDrover`
  lets an animal follow a porter. The cart is a third row in `QRSledRules.h`.
- Goods lie in the pack, on the sled and on the animal all the time, so a save in the middle of a
  round keeps them. Saved (v16): `FQRRoutesSaveData Routes`.
- Data: `qr_append_routes_crops_items.py`.

**Check in the editor**

1. Two depots 300 m apart, one hauler, a drag sled beside the first. Set a round, watch it once on foot.
2. Walk 200 m away and back while they are on the way: they and the sled must stand where they should.
3. Save while the porter is out, load: the round goes on with sled and goods.
4. A Dray in harness with a cart, led and ridden, on a slope and between trees.
5. A guest sets a round to a depot far from them.

**Open**

- An animal that is fetched from a shut pen appears beside the porter, and is put back the same way.
  After a load in the middle of a round it is not put back but stays near the depot.
- Out of sight the way is a straight line, across water as well.
- The cart is the drag sled on two cylinders.

