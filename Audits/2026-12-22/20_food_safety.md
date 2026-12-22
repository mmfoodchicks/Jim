# Food safety: poison, sickness, rations and storage (22 December 2026)

Both parts: poison that differs per world and finding out about it (part one), then
sickness and cures, what the colony eats, and keeping food (part two). Type-checked
offline and tested as rules. Not yet built in Unreal or played.

One game hour is 50 real seconds, one game day 20 minutes.

## What a player notices

### Every world has its own poisons

- The world seed decides which wild plants, mushrooms and animals are poisonous, how
  strongly, and with what. Within a world it never changes, and nothing is rolled per
  bite. On average 6 of 25 foods are bad.
- Six kinds of poison: stomach (cramps, loses water), nerve (numb, no running), blood
  (loses most health), spore (cough, tires you out), dream (the bars on the HUD lie) and
  burning (very thirsty). Cooking takes half of it out on average, and next to nothing
  out of blood and dream.
- A meal is felt half an hour later. Doses add up in the body and half is gone after six
  hours, so one piece may be fine and three are not.
- The tooltip says what people know: unknown, observed, tasted or tested. Four ways to
  find out: look at the animal or plant (V), taste a little, eat it, or test it at a
  Research Bench. What one person learns, everybody knows, guests too.
- Food Basics, Ecology, Chemistry, Medicine, Agriculture and Water Safety each take some
  poison out of every meal.

### Four kinds of sickness

The line under the vitals names the sickness, what helps, and how long it still lasts.

| Sickness | From | Felt after | What it does | Lasts | What ends it |
|---|---|---|---|---|---|
| Mild illness | raw water | 3 h | loses water, tires sooner | 18 to 24 h | nullmint |
| Parasites | raw meat, plants from the wet lowland | 2 days | cramps, always hungry, wounds do not close | 4 to 6 days | antiparasitic (new) |
| Poisoning | the poisonous foods of this world | half an hour | by kind, see above | by kind | antitoxin; nullmint takes one step off, enough for a mild one |
| Bad food | anything spoiled or rotten | 5 h | costs 12 health, rotten food 36 | 24 h | antibiotic |

- **Rest and clean water** shorten mild illness and bad food: an hour asleep counts as
  three, every 125 mL of clean water as one. They do nothing against parasites.
- **Fire and drying kill parasites.** Fire takes out part of the poison, drying none.
- **Which animals carry parasites differs per world**, like the poison. Strider and
  shellmaw meat carry them most often. The tooltip warns about everything from the wet.
- **The antiparasitic** is made at a cookfire after the study "Parasites and Cures" (60
  points, after Fauna Ecology) from bitter crystal and resin. It also works before
  the cramps start.
- **Spoiled food can be eaten.** The first use warns, a second one within six seconds eats
  it. The same goes for food known to be poisonous or to carry parasites.

### The colony eats too

- The daily ration takes food that people know to be safe: dishes first, then raw food,
  the oldest first. Food nobody knows is served only when nothing else is left. Food
  known to make people ill is never served.
- A food that may be poisonous for all anybody knows goes to **one** person first; the others
  wait and eat it the next day on top of that day's own. One day of waiting is no hunger, a
  second one in a row is. If it goes wrong, a message names the person and the food, morale
  drops a little, and the whole camp has learned it.
- Ill colonists work slower. A medic treats them; without a medic it passes. Nobody in the
  colony dies of a meal.
- Food that is known to be poisonous no longer counts in "days of food", unless a fire
  makes it safe and somebody in camp is a cook. If nothing else is left, the message about
  hunger says so.
- Guests get the colony's alerts too (hunger, food running low); until now only the host did.

### Asleep and ill

- A sickness goes on while you sleep: it takes its health, water and food for the hours
  slept, and nothing heals until it is over. Somebody it would kill is not let to bed.
- One ration in six that lies in a wreck has a torn package. The card says so, and it
  lasts two or three days instead of for ever.

### Keeping food

Three new build pieces under "Food". Each says how it stands when somebody looks at it,
takes only food, and is saved with what is in it.

| Piece | Needs | Holds | What it does |
|---|---|---|---|
| Drying rack | Food Edibility Basics; 8 branches, 2 rope | 8 stacks, 16 kg | dries meat in 16 h, tubers in 12 h, mushrooms in 8 h; food on it ages at 40 % |
| Sealed food crate | Agriculture Tier 1; 6 planks, 2 resin, 1 cloth | 20 stacks, 60 kg | food keeps three times as long |
| Cold store | Power Engineering Tier 2; scrap, panels, polymer, wire, a circuit board | 40 stacks, 160 kg | food keeps eight times as long while it is cold |

- **The rack** is slower at night and all but stops in heavy rain, when hanging meat also
  goes off. A roof or trees keep the rain off; a fire or heater within 4 m helps. Meat
  becomes jerky, tubers and mushrooms become dried slices (new item, 20 days). Porters
  and cooks leave the rack alone.
- **The cold store** needs a power piece within 12 m. It is fully cold after two hours.
  Without power it stays cold for four and is warm after six.
- Porters carry food to the crate and the cold store, and cooks take it from there.

## Decisions

- From the design documents: risk per species, the weights of the poisons, their strength,
  6 % less poison per protocol level, the four sicknesses with their medicines, and
  "parasite risk" for courser and dray meat and the wet lowland. **Ours:** doses, times,
  how bad each symptom is, the odds of parasites per species, everything about storage.
- The design has poison as a chance per meal. That would make learning pointless, so the
  chance decides once per world. Only raw water stays a matter of luck.
- The first night stays fair: tubers, berries, meat scraps and everything cooked never do
  worse than a mild poisoning, and tubers and berries carry no parasites.
- Nullmint does not end a bad poisoning; it makes it milder. Otherwise nobody would make
  antitoxin.
- Colonists keep at least 10 health in a sickness from food. A player did not see that
  meal and could not have stopped it.
- Dried food remembers what it was made of, so poison stays in jerky as it does in a roast.

## Stand-ins for the art list

| What | Size | Stands in today |
|---|---|---|
| Drying rack | 70 x 190 x 165 cm | wooden poles, painted strips for the food (up to 12, by load) |
| Sealed food crate | 70 x 100 x 65 cm | crate from the construction pack |
| Cold store | 75 x 80 x 175 cm | painted boxes |
| Antiparasitic | bottle, 8 cm | the threadlock vial |
| Dried slices | bundle, 15 cm | the jerky strip |

Sounds: a cough, a retch, a shaky breath (0.5 to 2 s each); the hum of the cold store. No
sample dish lies on the Research Bench while a test runs.

## What is open

- The lines handed over for other files are in: dishes remember their raw foods, meals not
  felt yet and poison in the body are saved, the cold store draws its 0.15 kW from the
  grid, ill colonists work slower.
- **Review by Fable, six findings, all fixed**: the two above; sleep cured any poisoning; the
  whole camp ate an unknown food at once; food known to be poisonous counted as food; a
  leaked ration did not go off any sooner.
- The medic treats without using up medicine, as with wounds.
- Colonists do not hang food on a rack by themselves.
- A meal is raw or cooked; there is no half-cooked roast.
- What a colonist has eaten but does not feel yet is not saved. A sickness is.
- After a long sleep food has aged at the rate from before the sleep, even if the cold
  store lost its power in the night.
- `FOD_MAWCAP_CAP` and `FOD_NULLMINT_NODE` have rules, but nothing in the world gives them.
- `AQRFlora_RustcapFungus::bIsToxicVariant` is read by nothing and can go.

## Play-test steps

1. New survival world. Type `qr.Food` in the console: the log lists this world's poisons
   and parasites. Pick a poisonous food; its tooltip must say "Unknown".
2. Taste a little. After 50 seconds a note names the taste and the tooltip changes. Eat
   one: after 25 seconds the symptom shows as a note and under the vitals.
3. Take antitoxin: over. With a bad poisoning take nullmint: milder, not over.
4. Drink raw pool water until the stomach turns (2.5 minutes later). Drink clean water and
   sleep: the hours left drop fast.
5. Roast a poisonous food. The roast says what it was made from, and the poison is weaker.
6. Let meat spoil and use it: a warning. Use it again: eaten, and ill four minutes later.
7. Build a drying rack, hang 4 raw meat, look at it: it says how long. Stand in the rain
   with it, then put a roof over it. Take the jerky.
8. Build a cold store beside a running generator: "Cooling down", then "Cold". Switch the
   generator off: it says how long the cold lasts.
9. Leave only one unknown poisonous food in the depot and wait for a new day: somebody
   falls ill by name, a medic goes there, and the next day the colony goes hungry instead.
10. Sleep with a mild illness: over in the morning, thirstier. Try to sleep with a bad
    blood poisoning at low health: you are told to take medicine first.
11. Save, quit and load with a sickness, a half-dried rack and a cold store: all as before.
    With a guest: both read the same tooltips and the same line on the rack.

## Where things are

Numbers: `QRItems/Public/QRFoodRules.h` (poison), `QRSicknessRules.h` (sickness, cures),
`QuietRiftEnigma/Public/QRFoodStoreRules.h` (storage). Sentences: `Private/QRFoodWords.h`.
Tests: `food_rules.cpp`, `sickness_rules.cpp`, `food_store.cpp`. What people know and who
is served what: `UQRFoodLore`. The body: `UQRSurvivalComponent`. The pieces: `AQRFoodStore`.
Table rows: `Tools/EditorScripts/qr_append_food_safety_recipes.py`.
