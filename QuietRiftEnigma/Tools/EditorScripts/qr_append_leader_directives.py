"""
qr_append_leader_directives.py -- which of the design's 124 leader directives the
game offers since heads of department act (2026-12-22,
Audits/2026-12-22/21_colony_work.md).

The sheet DT_MissionsLeaderDirectives.csv says what a head asks for. The rows of
DT_LeaderDirectiveBindings.csv say how the game reads it: a trigger, an
objective and what must exist, in the clauses of QRDirectiveRules.h. This script
writes the 68 rows that became possible with stores by kind, sleds, tiredness,
the lab, power, food tests, illness, places to defend from, raid reports and
scouts' reports, and corrects the reasons of rows that name what the game has.

Run from a shell (NOT inside UE -- writes the CSV directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_leader_directives.py            # write what differs
    python qr_append_leader_directives.py --check    # change nothing, verify

Idempotent. Every other row stays byte for byte as it was. Afterwards
    python qr_import_leader_directives.py --check
says whether every clause can be read; qr_update.run() imports the table.
"""

import csv
import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.getcwd()
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))
BINDINGS_CSV = os.path.join(DATA, "DT_LeaderDirectiveBindings.csv")

COLUMNS = ["MissionId", "Offered", "LeaderRole", "Trigger", "Objective", "Requires", "PartLabels", "Concern",
           "Priority", "Severity", "EscalateHours", "RepeatHours", "RewardXP", "RewardDeptMorale",
           "RewardColonyMorale", "RewardFocus", "RewardFocusHours", "ReadAs", "NotOffered"]
DESK = {"WOODCUT": "Gatherer", "MINER": "Miner", "HUNTER": "Scout", "FARMER": "Farmer", "ENGINEER": "Engineer",
        "RESEARCH": "Researcher", "MILITARY": "Guard", "LOGISTICS": "Hauler", "MEDICAL": "Medic", "CIVIC": "Cook"}

WOOD = "MAT_*_BARK,MAT_*_PLANK,MAT_ASTERBARK_LOG,MAT_SLAGROOT_LOG,MAT_VELVETSPINE_LOG"
VEINS = "MAT_FROSTSPARK_*,MAT_SPARKSTONE_*,MAT_MAGNET_*,MAT_SUNWIRE_VEIN,MAT_BLACKGLASS_PLATE"
FASTENERS = "CMP_FASTENER_SET,CMP_SCREW_SET,CMP_RIVET_SET,CMP_BRACKET_SET"
BOTTLES = "MAT_GLASS_BOTTLE,MAT_SOUR_BRINE_JAR,CON_SOLVENT_BOTTLE"
MEAT = "FOD_*_MEAT,MAT_BULK_MEAT_SACK"
CURES = "MED_ANTIBIOTIC,MED_ANTITOXIN,MED_ANTIPARASITIC"
REVIEW = "HeadLevel >= 4"   # "leader reaches high level": 4 of 5

# id: trigger, objective, requires, labels, concern,
#     (priority, severity, patience h or 0 = by tier, repeat h or 0 = once), (XP, desk morale, colony morale), focus,
#     how it differs from the sheet
OFFERED = {
    "WOODCUT_002": (
        "WallsOpen >= 1 or Waiting:MAT_*_LOG,MAT_*_PLANK >= 1", "Peak Kinds:MAT_*_LOG >= 2",
        "Pieces:Depot >= 1 and Kinds:MAT_*_LOG < 2", "Kinds of logs in the stores",
        "We cut one kind of tree for everything. Bring in a log of another, so we learn what each is good for.",
        (6, .4, 0, 0), (0, 3, 0), "",
        "Trigger: something waits for wood while the stores hold one kind of log. The samples are the logs themselves."),
    "WOODCUT_004": (
        "Tired:Gatherer >= 1 or Tired:Hauler >= 1", "Level Sleds >= 1 and Gain Kept:Timber >= 8",
        "Pieces:Depot >= 1 and Sleds < 1 and Tech:TN_PRIM_HAULING >= 1", "A sled or travois; Timber into a Log Yard",
        "We carry logs on our backs, and it shows. Build a sled and bring the next load on it.",
        (6, .5, 0, 0), (1, 2, 0), "",
        "Trigger: a woodcutter or porter is very tired and the camp has no sled. Objective: a sled or travois, and 8 more "
        "logs or planks in a store kept as Log Yard. Whether the sled carried them is not checked."),
    "WOODCUT_005": (
        "WornTools >= 2", "Level WornTools <= 0", "", "Tools to mend",
        "Our edges are gone. If nobody mends the tools, we will soon be felling trees with bad words.",
        (6, .5, 0, 120), (1, 2, 0), "",
        "Worn = an axe, pick or knife of the stores or the crew below 30 % of its durability."),
    "WOODCUT_007": (
        "Waiting:%s >= 1" % WOOD, "Gain Stock:%s >= 6" % WOOD, "", "Bark, planks or special logs",
        "A bench waits for better wood than the pile behind the fire.",
        (5, .5, 0, 96), (1, 2, 0), "",
        "Trigger: a bench has a job laid out and lacks bark, planks or a log other than glassbark."),
    "WOODCUT_008": (
        "Blocked:Nodes >= 1", "Level Relays >= 1 and Gain Kept:Timber >= 8", "Pieces:Depot >= 1 and Relays < 1",
        "A store 40 m or more out; Timber into a Log Yard",
        "The trees near the camp are gone. Put a store out by the next stand, and we will fill it.",
        (5, .5, 0, 0), (1, 3, 0), "",
        "Trigger: a woodcutter finds no tree in reach of a store. The log cache is any store 40 m or more from the camp's middle; "
        "shelter and marker are not asked for."),
    "WOODCUT_010": (
        "WallsOpen >= 4", "Peak Stock:MAT_*_LOG,MAT_*_PLANK >= 20 and Level WallsOpen <= 0", "Pieces:Depot >= 1",
        "Logs and planks in store; Walls to finish",
        "Four walls stand open and the yard will not finish them. Timber first, questions later.",
        (4, .6, 0, 168), (2, 2, 2), "TimberPriority",
        "Planned expansion = 4 or more walls laid out and unfinished."),
    "WOODCUT_012": (
        REVIEW, "Peak Kept:Timber >= 16 and Level WornTools <= 0 and Level Wounded <= 0 and Held Days >= 2", "Depots:Timber >= 1",
        "Timber in the Log Yard; Tools to mend; People hurt; Hours in order",
        "Two days without a dull axe, an empty yard or a hurt back. Then you may call me the best there is.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "The route needs no defending; whether a player hauled is not checked."),
    "MINER_002": (
        "Caves:Near >= 1", "Peak Stock:TOL_RESIN_TORCH,EQP_HEADLAMP >= 2 and Count FacesDug >= 6",
        "Pieces:Depot >= 1 and Roster:Miner >= 1 and Stock:TOL_RESIN_TORCH,EQP_HEADLAMP < 2", "Torches or headlamps in store; Ore dug in caves",
        "There is a cave near here with ore in it, and it is black as pitch in there. Two lights in the store, and then we see what the rock gives.",
        (5, .4, 0, 0), (2, 3, 0), "",
        "Lamps on stands do not exist; a light is carried. Colonists do not go into caves, players dig there."),
    "MINER_003": (
        "Caves:Loose >= 50", "Count Shored >= 2", "Roster:Miner >= 1", "Timber frames put up in caves",
        "The roof in that cave is talking. Two frames under it before anybody swings a pick in there again.",
        (7, .6, 48, 96), (2, 3, 1), "",
        "Trigger: the roof of a room in a cave within 3 km is strained to half of what it bears."),
    "MINER_009": (
        "Caves:Shut >= 1", "Level Caves:Shut <= 0 and Count Cleared >= 1", "Roster:Miner >= 1", "Rooms of caves shut by a fall; Falls dug away",
        "The roof came down in there. Somebody has to dig it out, and put timber under what is left.",
        (6, .5, 0, 96), (3, 4, 2), "",
        "Nobody is trapped behind a fall: colonists stay out of caves."),
    "MINER_004": (
        "Loose:Ore >= 4", "Level Depots:Ore >= 1 and Gain Kept:Ore >= 4", "Pieces:Depot >= 2", "Ore Bins; Ore into them",
        "There is ore under the rope and ore under the food. Give it a store of its own.",
        (6, .4, 0, 0), (1, 2, 0), "",
        "Wrong bins = ore, crystals or ingots in a store that is not kept as Ore Bins."),
    "MINER_007": (
        "Waiting:%s >= 1" % VEINS, "Gain Stock:%s >= 3" % VEINS, "", "Rare ore in the stores",
        "The bench wants an ore we do not have here. Somebody has to go and find a vein of it.",
        (5, .5, 0, 96), (1, 3, 0), "",
        "Trigger: a bench lacks frostspark, sparkstone, magnet stone, sunwire or blackglass. Claim marker and escort are not asked for."),
    "MINER_008": (
        "Tired:Miner >= 1 or Blocked:Nodes >= 1", "Level Relays >= 2", "Pieces:Depot >= 1 and Relays < 2 and Roster:Miner >= 1",
        "Stores 40 m or more out",
        "My people walk more than they dig. Two stores out on the way would halve it.",
        (5, .5, 0, 0), (1, 3, 0), "",
        "A dump point is any store 40 m or more from the camp's middle."),
    "MINER_012": (
        REVIEW, "Level Relays >= 1 and Peak Kept:Stone >= 16 and Level Wounded <= 0 and Held Days >= 2", "Depots:Stone >= 1",
        "A store 40 m or more out; Stone in the Stone Pile; People hurt; Hours in order",
        "Two days of stone without a crushed finger. That is all I ever wanted from a mine.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "Supports, lamps and masks do not exist for a mine."),
    "HUNTER_002": (
        "Foods:Meat >= 1", "Level Foods:Meat <= 0", "Pieces:Lab >= 1", "Untested meat in the stores",
        "Nobody has looked at that meat yet. A piece goes on the Research Bench before the rest goes in the pot.",
        (7, .5, 48, 72), (1, 1, 0), "",
        "Classified = tested on the Research Bench (food lore). Eating it all up ends the request too."),
    "HUNTER_003": (
        "FoodDays < 2", "Gain Stock:%s >= 4" % MEAT, "Pieces:Depot >= 1", "Meat in the stores",
        "We are down to scraps. There is meat on legs out there, and we know how to use a knife.",
        (8, .7, 48, 96), (1, 0, 2), "",
        "Track, kill and butcher are read as the meat that reaches the stores."),
    "HUNTER_004": (
        "SpoiledFood >= 2", "Level Pieces:Larder >= 1 and Gain Stock:%s >= 4 and Level SpoiledFood <= 0" % MEAT,
        "Pieces:Depot >= 1 and Pieces:Larder < 1 and Roster:Hunter >= 1 and Tech:TN_FOOD_BASICS >= 1",
        "Drying rack, food crate or cold store; Meat in the stores; Spoiled food in the stores",
        "Half of what I carry home is green before anybody cooks it. Give the meat a place of its own.",
        (6, .5, 0, 0), (1, 2, 0), "",
        "The field cache is any piece that keeps food longer; the way home itself is not followed."),
    "HUNTER_012": (
        REVIEW, "Gain Reports >= 3", "Reports >= 1 and Roster:Scout >= 1", "Scouts' reports on the Map Board",
        "Three more reports, and I can tell you what lives within a day's walk of this fire.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "A complete report is read as three scouting trips pinned to the Map Board."),
    "FARMER_002": (
        "Beds:Planted < 4", "Level Beds:Planted >= 4", "Pieces:Plot >= 1", "Planted beds",
        "One good bed is a garden. Four are supper. Give me four.",
        (7, .5, 0, 0), (0, 3, 1), "",
        "4 planted beds, the lower end of the sheet's 4 to 12 starts. Farmers sow and water by themselves."),
    "FARMER_004": (
        "Beds:RawWater >= 1", "Level Beds:RawWater <= 0", "", "Beds on raw water",
        "The beds drink from the creek, and the creek carries spores. Give them clean water.",
        (6, .5, 0, 96), (1, 2, 0), "",
        "WaterFit is read as beds that draw infected water. Clean water poured on a bed or treated water ends it."),
    "FARMER_005": (
        "Mounts:Hungry >= 1", "Level Mounts:Hungry <= 0", "", "Hungry animals",
        "The animals have not been fed. Nobody rides until they have.",
        (6, .5, 48, 48), (1, 1, 0), "",
        "Underfed = a tame animal a quarter past its feeding time."),
    "FARMER_012": (
        REVIEW, "Level Beds:AtRisk <= 0 and Level DirtyFarmers <= 0 and Level FoodDays >= 4 and Held Days >= 3", "Beds:Earth >= 1",
        "Beds at risk; Farmers with dirty hands; Days of food; Hours in order",
        "Clean hands, clean rows, food for four days. Keep it so for three, and I will stop talking about it.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "Quarantine and livestock feed are not part of it."),
    "ENGINEER_002": (
        "Waiting:%s >= 1" % FASTENERS, "Gain Stock:%s >= 5" % FASTENERS, "", "Fasteners, screws, rivets or brackets",
        "The bench stands still for want of screws. Make some, or take them out of the wrecks.",
        (7, .5, 0, 96), (0, 3, 0), "",
        "A set is a handful, so 5 sets stand for the sheet's 10 to 30 pieces."),
    "ENGINEER_003": (
        "Waiting >= 2", "Level Waiting <= 0", "", "Benches waiting for goods",
        "Two benches stand still. Something is missing in the chain. Find it.",
        (6, .5, 0, 72), (1, 2, 0), "",
        "A broken chain = a bench with a job laid out that lacks an ingredient within its reach."),
    "ENGINEER_005": (
        "Waiting:%s >= 1" % BOTTLES, "Gain Stock:%s >= 2" % BOTTLES, "", "Bottles or jars",
        "It is all there except something to put it in. Blow a bottle or find one.",
        (6, .5, 0, 96), (1, 2, 0), "",
        "Trigger: a bench lacks a bottle or jar. The kiln makes bottles."),
    "ENGINEER_006": (
        "PowerShort >= 1", "Level PowerShort <= 0", "", "Benches short of power",
        "The lights dip and the benches crawl. The grid gives less than we ask of it.",
        (6, .6, 0, 96), (1, 3, 0), "",
        "PowerQuality is read as a wired bench in a brownout or without power."),
    "ENGINEER_007": (
        "WallsWorn >= 1", "Level WallsWorn <= 0 and Level Pieces:Lamp >= 2 and Peak Stock:MAT_*_LOG,MAT_*_PLANK >= 8", "Pieces:Lamp < 2",
        "Walls needing repair; Lit lamps; Timber kept at hand",
        "One side of the wall is weak and dark. Mend it, light it, and keep timber within reach.",
        (5, .5, 0, 0), (1, 0, 3), "",
        "Which side a lamp stands on is not checked; the repair cache is timber in the stores near the office."),
    "ENGINEER_010": (
        "Sleds < 1 or Roster:Hauler < 1", "Level Sleds >= 1 and Level Roster:Hauler >= 1",
        "Waiting >= 1 and Pieces:Depot >= 1 and Tech:TN_PRIM_HAULING >= 1", "A sled or travois; Porters",
        "The heavy goods are the bottleneck. One sled and one pair of hands would free the rest of us.",
        (4, .5, 0, 0), (2, 3, 0), "",
        "Bottleneck = a bench waits while the camp has no sled or no porter."),
    "ENGINEER_012": (
        REVIEW, "Level WallsWorn <= 0 and Level Waiting <= 0 and Level PowerShort <= 0 and Held Days >= 2", "Pieces:Bench >= 3",
        "Walls needing repair; Benches waiting; Benches short of power; Hours in order",
        "Walls sound, benches fed, lights steady. Two days of that and I will admit it is a settlement.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "The five warnings are read as walls, stations and power."),
    "RESEARCH_001": (
        "Foods:Plant >= 3", "Level Foods:Plant <= 0", "Pieces:Lab >= 1", "Untested plants in the stores",
        "Three things in the stores have no name yet. Test them before somebody does it with a spoon.",
        (7, .5, 0, 96), (1, 3, 0), "",
        "Unknown = raw native food in the stores that nobody has tested on the Research Bench."),
    "RESEARCH_002": (
        "StuckProjects >= 1", "Level StuckProjects <= 0", "", "Projects waiting for a part",
        "The work has stopped. We need the part itself, not another guess.",
        (7, .5, 0, 96), (1, 2, 0), "",
        "Stalled = the project on a Research Bench lacks a reference part."),
    "RESEARCH_004": (
        "Study:MR_HARVEST_YIELD_WOOD < 1", "Peak Stock:MAT_*_LOG >= 4 and Level Study:MR_HARVEST_YIELD_WOOD >= 1",
        "Pieces:Lab >= 1 and Roster:Gatherer >= 1", "Log samples; Improved Wood Harvest studied",
        "I watched the cutters all morning. Give me four logs and the bench, and every tree will give more.",
        (5, .4, 0, 0), (1, 2, 0), "",
        "The project is the colony study Improved Wood Harvest."),
    "RESEARCH_005": (
        "Study:MR_MEDICINE_POTENCY < 1", "Level Study:MR_MEDICINE_POTENCY >= 1", "Pieces:Lab >= 1 and Tech:TN_MEDICINE_T1 >= 1",
        "Medicine Potency studied",
        "Our stitches hold, but they heal badly. I would like to study that properly.",
        (5, .4, 0, 0), (1, 2, 0), "",
        "The project is the colony study Medicine Potency."),
    "RESEARCH_006": (
        "Stock:%s >= 1" % MEAT, "Level Foods:Meat <= 0 and Gain Protocol:Animal >= 1", "Pieces:Lab >= 1 and Protocol:Animal < 6",
        "Untested meat in the stores; Protocol levels gained",
        "One good steak proves nothing. I want every meat tested, and a better rule for the next one.",
        (4, .4, 0, 168), (1, 2, 0), "",
        "The ledger is every meat in the stores tested, and one more level of the animal protocol, which finished research gives."),
    "RESEARCH_007": (
        "Protocol:Plant < 6", "Gain Protocol:Plant >= 1", "Pieces:Lab >= 1 and Foods:Any >= 1", "Protocol levels gained",
        "We test by habit, not by rule. One more step in the protocol and fewer of us will be ill.",
        (4, .4, 0, 168), (1, 3, 0), "",
        "The protocol level comes from finished research and the Clean Rows studies."),
    "RESEARCH_008": (
        "PartsMissing:TN_OPTICS_T2 >= 1", "Level PartsMissing:TN_OPTICS_T2 <= 0", "Pieces:Lab >= 1 and Tech:TN_METALWORK_T1 >= 1",
        "Optics parts still missing",
        "I can draw you the lens. I cannot make it without something true to measure it by. Try the avionics wrecks.",
        (5, .4, 0, 0), (1, 3, 0), "",
        "The reference is the Optics Calibration Prism that Optics Tier 2 needs; avionics wrecks carry it."),
    "RESEARCH_010": (
        "Beds:Mutated >= 1", "Level Study:MR_CROP_YIELD >= 1 and Level Beds:Mutated <= 0", "Pieces:Lab >= 1 and Study:MR_CROP_YIELD < 1",
        "Crop Mutation Study; Mutated beds",
        "That row is not our crop any more. Let me study what it became, and then burn it.",
        (5, .6, 0, 0), (1, 3, 0), "",
        "Analysis = the colony study on crop mutation."),
    "RESEARCH_012": (
        "Stock:%s < 1" % CURES, "Level Tech:TN_MEDICINE_T1 >= 1 and Peak Stock:%s >= 2" % CURES,
        "Pieces:Lab >= 1 and Tech:TN_MEDICINE_T1 < 1", "Medicine Tier 1; Cures in the stores",
        "The medicine from the ship will not last. The mawcap may do the same work. Let me find out.",
        (4, .6, 0, 0), (2, 3, 0), "",
        "The local substitute is what Medicine Tier 1 teaches to make."),
    "MILITARY_001": (
        "Stock:WPN_* >= 1", "Level Pieces:Rack >= 1 and Level Kits >= 2", "Pieces:Depot >= 1 and Kits < 2",
        "Armory racks; Militia kits on them",
        "If it starts tonight, who has a gun, and where is it? I want a rack with kits on it.",
        (7, .6, 0, 0), (1, 4, 0), "",
        "The audit is read as its result: a rack with 2 militia kits."),
    "MILITARY_002": (
        "Posts:WatchPost < 2", "Level Posts:WatchPost >= 2 and Level Roster:Guard >= 2", "Roster >= 5 and Tech:RS_WOODWORK_T0 >= 1",
        "Watch posts; Guards",
        "We fight from behind whatever we fall over. Two posts, and somebody who knows how to stand at them.",
        (7, .5, 0, 0), (1, 3, 0), "",
        "A cover position is a watch post; assigning defenders is having two guards."),
    "MILITARY_005": (
        "Roster:Guard < 2", "Level Roster:Guard >= 2 and Level Pieces:Lamp >= 2 and Held Days >= 1", "Roster >= 5",
        "Guards; Lit lamps; Hours of patrol",
        "One pair of eyes cannot watch every side. Give me a second guard and two lamps.",
        (6, .5, 0, 0), (1, 3, 0), "",
        "Guards walk their rounds by themselves; coverage is a day with two of them and two lit lamps."),
    "MILITARY_006": (
        "WallsWorn >= 1 or Raids:Loss >= 1", "Level Posts:Supplied >= 1 and Level WallsWorn <= 0 and Peak Kept:Medical >= 3 and Held Days >= 1",
        "Posts:SafeRoom >= 1 and Roster:Guard >= 1",
        "Refuge with supplies in it; Walls needing repair; Medicine in a Medical Store; Hours ready",
        "Say they come through that wall tonight. Who hides where, and who gets a bandage? I want it ready before we need it.",
        (5, .5, 0, 168), (1, 3, 0), "",
        "The rehearsal is read as what it is for: a safe room with supplies, sound walls and medicine at hand, for a day."),
    "MILITARY_012": (
        REVIEW, "Level Kits >= 4 and Level Roster:Guard >= 2 and Level Posts:Supplied >= 1 and Held Days >= 3", "Pieces:Rack >= 1",
        "Militia kits; Guards; Refuge with supplies in it; Hours in order",
        "Three days ready, without a gap. After that I will sleep like the rest of you.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "The refuge is a safe room or a rally point. Rounds, lights and the medical route are not checked."),
    "LOGISTICS_001": (
        "Loose >= 30", "Gain Kept >= 20", "Pieces:Depot >= 2", "Goods into their own store",
        "There are nails in the food and food in the timber. Tell each store what it is for.",
        (7, .5, 0, 168), (1, 3, 0), "",
        "Categories = the kinds a depot is given in its own panel. Porters sort by themselves once a store has one."),
    "LOGISTICS_003": (
        "FoodDays < 3", "Level Depots:Pantry >= 1 and Level FoodDays >= 4", "Pieces:Depot >= 2 and Depots:Pantry < 1",
        "A Pantry; Days of food",
        "I can tell you what we eat in a day. I cannot tell you what we have. Give me a pantry.",
        (7, .6, 0, 0), (1, 0, 2), "",
        "Targets are fixed by the size of the crew; safe and suspect food are told apart on the item card."),
    "LOGISTICS_005": (
        "Loose:Armory >= 8", "Level Depots:Armory >= 1 and Gain Kept:Armory >= 8", "Pieces:Depot >= 2",
        "A locker for arms or rounds; Arms and rounds into it",
        "Whoever needs a round tonight has to dig for it under the hides. One locker, one place.",
        (6, .5, 0, 0), (1, 2, 0), "",
        "Designated = a depot kept as Armory Locker; built = the Ammunition Locker piece. Either will do."),
    "LOGISTICS_006": (
        "Waiting >= 2", "Level Roster:Hauler >= 2 and Level Relays >= 1", "Roster >= 5 and Relays < 1",
        "Porters; A store 40 m or more out",
        "Everybody wants it carried and nobody carries it. Two porters, and a store out on the way.",
        (5, .5, 0, 0), (1, 3, 0), "",
        "Porters choose their own trips by shortage; the relay is any store 40 m or more from the camp's middle."),
    "LOGISTICS_007": (
        "SpoiledFood >= 4", "Level Depots:Pantry >= 1 and Level SpoiledFood <= 0", "Pieces:Depot >= 1",
        "A Pantry; Spoiled food in the stores",
        "Good food goes bad next to bad food. Keep it cool, eat the old first and throw the rest out.",
        (5, .5, 0, 120), (1, 0, 2), "",
        "Rotation is the cook's own rule (what turns first is cooked first); a Pantry halves spoiling."),
    "LOGISTICS_009": (
        "Unserved >= 1", "Level Served >= 3 and Level Unserved <= 0", "Pieces:Bench >= 3",
        "Benches a store supplies; Benches out of reach",
        "Some benches stand too far from any store. Put one where the work is.",
        (4, .5, 0, 0), (2, 3, 0), "",
        "Pull radius = the reach within which a bench draws from a depot."),
    "LOGISTICS_012": (
        REVIEW, "Level Filled >= 5 and Level SpoiledFood <= 0 and Held Days >= 3", "Pieces:Depot >= 3",
        "Kinds of goods in full; Spoiled food; Hours in order",
        "Five kinds of goods, none of them short, for three days. That is what a store is.",
        (3, .3, 0, 0), (3, 4, 0), "RetireCondition",
        "No stockout = at or above what the depot panel says is wanted."),
    "MEDICAL_001": (
        "Wounded >= 1", "Level Depots:Medical >= 1 and Peak Kept:Medical >= 3", "Pieces:Depot >= 1 and Depots:Medical < 1",
        "A Medical Store; Medicine and bandages in it",
        "The first one is hurt, and the bandages are under the tubers. Give me a store for them.",
        (8, .6, 48, 0), (0, 2, 1), "",
        "The triage spot is a depot kept as Medical Store."),
    "MEDICAL_002": (
        "Sick >= 1", "Level Sick <= 0 and Level SpoiledFood <= 0", "SpoiledFood >= 1",
        "People who are ill; Spoiled food in the stores",
        "Somebody ate what the rest of us could smell. Throw it out, and find me something for the stomach.",
        (8, .6, 48, 72), (1, 0, 2), "",
        "The source is read as the spoiled food in the stores. Ill = poisoned, infected or sick."),
    "MEDICAL_003": (
        "Wounded >= 2 or Tired >= 2", "Peak Stock:MED_SPLINT,MED_BANDAGE >= 4 and Level Tired <= 0", "Pieces:Depot >= 1",
        "Splints and bandages; People very tired",
        "They work until they drop, and then they come to me. Bandages, splints, and a night's sleep.",
        (7, .6, 0, 96), (1, 0, 2), "",
        "The work and rest schedule is read as nobody being very tired: more hands, beds and roofs, or a day off."),
    "MEDICAL_005": (
        "Downcast >= 2", "Level Wounded <= 0 and Count Talked >= 3", "Roster >= 4",
        "People hurt; People you have talked to",
        "It is not only the wounds. Sit with them. They will not ask you to.",
        (7, .6, 0, 120), (1, 0, 4), "",
        "Morale crash = two people below 35. The comfort routine is talking to three of the crew."),
    "MEDICAL_007": (
        "Stock:%s < 2" % CURES, "Peak Stock:%s >= 4" % CURES, "Pieces:Depot >= 1 and Tech:TN_MEDICINE_T1 >= 1", "Cures in the stores",
        "One dose left, and everybody has a cough. I need enough that I do not have to choose.",
        (5, .5, 0, 144), (1, 2, 0), "",
        "Thresholds for use cannot be set."),
    "MEDICAL_009": (
        "Raids:Loss >= 1", "Level Wounded <= 0 and Level Tired <= 0 and Level WallsWorn <= 0 and Count Talked >= 2", "Roster >= 3",
        "People hurt; People very tired; Walls needing repair; People you have talked to",
        "They are not afraid of the raiders any more. They are afraid of the next night. Mend them, mend the wall, sit with them.",
        (7, .6, 0, 72), (1, 0, 4), "",
        "Recent = a raid with losses in the last three days. There is no memorial to build."),
    "MEDICAL_010": (
        "Stock:EQP_SEALED_SUIT < 1", "Peak Stock:EQP_SEALED_SUIT >= 1 and Peak Stock:EQP_RESPIRATOR >= 1 and Peak Stock:MED_ANTITOXIN >= 2",
        "Pieces:Depot >= 1 and Tech:TN_TAILORING_T2 >= 1", "Sealed suit in the stores; Respirator; Antitoxin",
        "If you mean to open those rooms in the wrecks, nobody goes in wearing a shirt. Suit, mask and antitoxin on the shelf first.",
        (4, .5, 0, 0), (1, 2, 0), "",
        "The planned trip is read as knowing how to make a sealed suit while none lies ready. There is no place to wash off dust."),
    "MEDICAL_012": (
        REVIEW, "Level Wounded <= 0 and Held Days >= 3", "Depots:Medical >= 1", "People hurt; Hours in order",
        "Three days with nobody on my table. I will not know what to do with my hands.",
        (3, .3, 0, 0), (3, 0, 5), "RetireCondition", "No untreated injury = nobody hurt."),
    "CIVIC_001": (
        "Morale < 55", "Count Talked >= 3", "Roster >= 4", "People you have talked to",
        "People are talking, only not to you. Go and talk to them.",
        (7, .5, 0, 120), (0, 0, 3), "",
        "The camp talk is a word (F, Who are you?) with three of the crew."),
    "CIVIC_003": (
        "Posts:SafeRoom < 1 or Posts:RallyPoint < 1", "Level Posts:SafeRoom >= 1 and Level Posts:RallyPoint >= 1 and Level Posts:Supplied >= 1",
        "Roster >= 5 and Tech:RS_METALWORK_T0 >= 1", "Safe room; Rally point; Places with supplies in them",
        "When the alarm goes, half of us run in circles. Show people where to hide and where to meet.",
        (6, .6, 0, 0), (1, 0, 2), "",
        "Minimal supplies = food, drink or medicine in one of the two; people passing by fill them from the depots."),
    "CIVIC_005": (
        "GreenHeads >= 1", "Level GreenHeads <= 0 and Count Talked >= 2", "Roster >= 4", "Heads still inexperienced; People you have talked to",
        "Somebody new gives orders here. Let them show what they can do, and be seen to stand behind them.",
        (5, .4, 240, 0), (1, 0, 2), "",
        "Inexperienced = below 10 leadership XP. A head earns it at the desk while the department works."),
    "CIVIC_008": (
        "Tired:Cook >= 1 or Tired:Hauler >= 1", "Level Tired:Cook <= 0 and Level Tired:Hauler <= 0 and Count Talked >= 2", "",
        "Tired cooks; Tired porters; People you have talked to",
        "Nobody thanks the ones who cook and carry, and they are worn out. Thank them, and let them sleep.",
        (6, .5, 0, 120), (1, 0, 3), "", "Rotation is read as nobody in the two jobs being very tired."),
    "CIVIC_012": (
        REVIEW, "Level Morale > 70 and Level Packing <= 0 and Held Days >= 5", "Roster >= 6",
        "Colony morale; People who want to leave; Hours in order",
        "Five good days in a row. I would like to see whether we can still do that.",
        (3, .3, 0, 0), (3, 0, 5), "RetireCondition", "A grievance = somebody who has given notice."),
    # ── Second round, 2026-12-23: what QRMissionCamp.cpp reads and writes down ──
    "WOODCUT_003": (
        "Pressure >= 40 or Visits >= 1", "Gain Stock:MAT_*_LOG >= 6 and Level Visits <= 0 and Level Pressure <= 40",
        "Pieces:Depot >= 1 and Roster:Gatherer >= 1", "Logs in the stores; Hunters circling the camp; How strongly hunters are drawn here",
        "They hear us, and then they come. Six logs, and no shot fired near the camp while we fell them.",
        (6, .4, 0, 0), (1, 4, 0), "",
        "Noise markers do not exist. Quiet is read as what it is for: hunters stay away, and little draws them to the camp."),
    "WOODCUT_006": (
        "Pressure >= 40 or Raids:Any >= 1", "Level Cover <= 1", "Posts:WatchPost >= 1 and Cover >= 4",
        "Trees in the view of a watch post",
        "A watch post is no good if all it sees is bark. Fell whatever stands within twenty metres of it.",
        (5, .4, 0, 0), (1, 3, 0), "",
        "Nothing burns in the wild, so the ring is cleared for sight: trees within 20 m of a watch post. One may stay."),
    "WOODCUT_009": (
        "Storms >= 1", "Gain Stock:MAT_*_LOG >= 10 and Count SafeStorms >= 1", "Pieces:Depot >= 1 and Roster:Gatherer >= 1",
        "Logs in the stores; Storms with nobody hurt",
        "The weather sets the hours now, not I. Ten logs between the storms, and a roof over everybody when one comes.",
        (6, .5, 0, 240), (1, 4, 0), "",
        "A shift window is the time between storms: the crew goes under a roof by itself. Hurt = an accident at work or on a hunt during "
        "acid rain, a dust storm or a vent eruption. Scouts on the road are not counted."),
    "WOODCUT_011": (
        "Stumps >= 8", "Level Wish:Timber <= 0 and Held Days >= 2", "Roster:Gatherer >= 1 and Stock:MAT_*_LOG >= 8",
        "Timber the crew may still fetch; Days of rest for the grove",
        "Look at it, all stumps. Tell them at the depot: no more timber, for two days. The wood needs a rest, and so do I.",
        (4, .3, 0, 0), (2, 4, 1), "",
        "The ban is set at a depot (What we keep in stock, Timber, Bring no more). What the player fells is not counted."),
    "MINER_006": (
        "Pressure >= 40 or Visits >= 1", "Gain Stock:%s >= 4 and Level Visits <= 0 and Level Pressure <= 40" % VEINS,
        "Pieces:Depot >= 1 and Roster:Miner >= 1", "Rare ore in the stores; Hunters circling the camp; How strongly hunters are drawn here",
        "Every blow carries down the valley. Four pieces of ore, and nothing with teeth following the sound home.",
        (5, .4, 0, 0), (1, 4, 0), "",
        "A pick makes no noise the game counts. The threshold is how strongly hunters are drawn to the camp."),
    "MINER_010": (
        "Rooms:Airless >= 1", "Gain Rooms:Aired >= 1 and Peak Stock:CON_FILTER_*,EQP_RESPIRATOR >= 1", "Roster:Miner >= 1 and HeadLevel >= 2",
        "Rooms without air cleared out; Filters or a respirator in the stores",
        "There are rooms in those wrecks nobody can breathe in, and good metal behind the doors. Find a filter and open one.",
        (4, .3, 0, 0), (2, 4, 0), "",
        "The air-poor pocket is a locked wreck room without air."),
    "HUNTER_001": (
        "Pressure >= 30 or Visits >= 1", "Gain Pins:Danger >= 1 and Level Visits <= 0", "Pieces:Depot >= 1",
        "Danger marked on the map; Hunters circling the camp",
        "Something has been round the fence at night. Find where it walks, mark it on the map, and leave it be.",
        (6, .4, 0, 0), (1, 3, 0), "",
        "The tracks are not followed step by step: the mark on the map is the result."),
    "HUNTER_006": (
        "Pressure >= 30 or Visits >= 1", "Gain Archive:Hunters >= 1", "Archive:Hunters < 6", "Hunting animals studied",
        "I don't know that one, and it knows us. Get close enough to study it, and come back with all your fingers.",
        (5, .4, 0, 0), (1, 3, 1), "",
        "Studying it is enough, alive or dead; the sample is what a carcass gives anyway."),
    "HUNTER_007": (
        "Archive:Fauna >= 1", "Count HerdsWatched >= 1", "Pens:Any >= 1 and Mounts:Tame < 2", "Herds watched without scaring them",
        "Walk up to a herd, slowly. Stand there. If they go on eating, we can talk about bringing one home.",
        (4, .3, 0, 0), (1, 3, 1), "",
        "Read as 20 seconds within 60 m of three or more of a kind while none of them runs. Young or hurt ones are not marked."),
    "HUNTER_008": (
        "Wounded >= 1 or Downcast >= 1", "Count CleanKills >= 1", "Roster:Hunter >= 1", "Kills with no shot wasted",
        "The last one went wrong, and it sits in my hands. Let me have one clean hunt. Two shots, not more.",
        (4, .3, 0, 0), (0, 4, 1), "RetireCondition",
        "Asked when somebody is hurt or low. Counts a kill by one of our hunters with two shots or fewer. Good weapons in the stores help."),
    "HUNTER_009": (
        "Raids:Any >= 1 or Pressure >= 50", "Gain Pins >= 3 and Gain Reports >= 1", "Reports >= 1 and Roster:Scout >= 1",
        "Marks put on the map; Scouts' reports on the Map Board",
        "It's the dark hours that get people killed. Three marks on the map where they could come from, and a scout to look.",
        (5, .4, 0, 0), (1, 4, 0), "",
        "Any three marks count, and whether they were made at night is not checked."),
    "HUNTER_010": (
        "Pressure >= 60", "Level Pressure <= 35 and Level Visits <= 0 and Held Days >= 1", "Pieces:Depot >= 1 and HeadLevel >= 2",
        "How strongly hunters are drawn here; Hunters circling the camp; Hours of calm",
        "One of them leads, and the rest follow it to our food. Kill it, starve them out, scrub the place. I want one quiet day.",
        (7, .6, 0, 0), (2, 4, 1), "",
        "Every way counts that brings the pressure down: kills, clean pens and stores, less noise."),
    "HUNTER_011": (
        "FoodDays < 3", "Gain Herds >= 1 and Gain Reports >= 1", "Reports >= 1 and Roster:Scout >= 1 and HeadLevel >= 2",
        "Herds found again on a new pasture; Scouts' reports on the Map Board",
        "The meat has walked off. Find out where it went, and put it on the map before somebody else does.",
        (4, .4, 0, 0), (2, 4, 0), "",
        "Reads a herd the players had met before and meet again on another pasture."),
    "FARMER_006": (
        "SickAnimals >= 1", "Level SickAnimals <= 0 and Level Pens:Quarantine >= 1 and Level Pens:Pit >= 1", "Pens:Any >= 1",
        "Sick animals; Quarantine pens; Waste pits",
        "One of them is off its feed. Put it apart, clean up behind it, and pray it was only the one.",
        (8, .6, 0, 0), (1, 4, 0), "",
        "That the sick one is moved into the quarantine pen is not checked, only that it gets well."),
    "FARMER_009": (
        "Pressure >= 40 or Visits >= 1", "Level Pens:Pit >= 1 and Level Pens:Lit >= 1 and Level Posts:WatchPost >= 1 and Held Days >= 1",
        "Pens:Any >= 1 and Mounts:Tame >= 1", "Waste pits; Pens with a lamp near; Watch posts; Hours ready",
        "They can smell the stock from the ridge. A pit, a light and somebody awake, or we feed them.",
        (6, .5, 0, 0), (1, 4, 0), "",
        "The pen is its own wall, and the watch path is a watch post."),
    "ENGINEER_011": (
        "Claims:Any >= 1", "Level Claims:Depot >= 1 and Level Claims:Power >= 1 and Held Days >= 1", "Claims:Any >= 1 and HeadLevel >= 2",
        "Sites of ours with a stocked depot; Sites of ours with a power piece; Hours it stood",
        "We put a relay out there and walked away. Give it a depot with something in it and its own power, or it dies on us.",
        (5, .4, 0, 0), (2, 4, 0), "",
        "Beside = within 60 m of the site. The maintenance kit is whatever lies in the depot."),
    "RESEARCH_009": (
        "Remnants:Awake >= 1", "Gain Remnants:Understood >= 1 and Level Remnants:Runaway <= 0", "Pieces:Lab >= 1",
        "Studies of a waking site; Sites running away",
        "It is warm. After all that time, it is warm. Go and look, touch nothing you need not, and do not wake it further.",
        (5, .4, 0, 0), (2, 4, 0), "",
        "The logs are the study of an awake site."),
    "RESEARCH_015": (
        "Leads >= 2", "Level Leads >= 5", "Leads < 5", "Leads on the capital",
        "Two scraps that agree make a pattern. Bring me five and I will tell you where they give their orders.",
        (5, .4, 0, 0), (2, 4, 0), "",
        "The leads are the ones of the journal: fragments, data cores, posts, witnesses."),
    "RESEARCH_016": (
        REVIEW, "Level Archive:Flora >= 5 and Level Archive:Fauna >= 3 and Level Remnants:Understood >= 1", "Pieces:Lab >= 1",
        "Plants studied; Animals studied; Studies of a waking site",
        "Five plants, three beasts and one of their machines, properly written up. Then whoever comes after us starts ahead.",
        (3, .3, 0, 0), (3, 4, 1), "RetireCondition",
        "What any player has studied counts. Materials need no study in this game, so the two of them are left out."),
    "MILITARY_003": (
        "Raids:Any >= 1 or Downcast >= 1", "Count Drills >= 1", "Posts:SafeRoom >= 1 and Roster:Guard >= 1", "Drills that went well",
        "They will freeze or they will run. Let us find out which while nobody is shooting. Call a drill from my desk.",
        (6, .4, 0, 240), (1, 4, 1), "",
        "Called at a leader office. It went well when nine in ten reach a safe room or rally point in time. No weapon is handed out."),
    "MILITARY_004": (
        "Stock:AMO_* < 40", "Count CleanKills >= 2", "Roster:Hunter >= 1 and Stock:AMO_* >= 4", "Kills with no shot wasted",
        "We are shooting faster than we are pressing rounds. Two kills, two shots each at most. Then I will believe we can hold a wall.",
        (5, .4, 0, 240), (1, 3, 0), "",
        "The drill is a hunt by one of our hunters. Two shots or fewer for each kill."),
    "MILITARY_007": (
        "Pressure >= 40 or Raids:Any >= 1", "Count Escorted >= 5 and Level Wounded <= 0", "Roster >= 4 and Pieces:Depot >= 1",
        "Loads brought in with you near; People hurt",
        "I can't spare anybody for the woods. Go out with them yourself, five loads, and bring everyone back whole.",
        (6, .5, 0, 240), (1, 4, 1), "",
        "A load cut, dug or shot 60 m or more from the camp with a player within 40 m. Everybody of the camp has to be well at the end."),
    "MILITARY_008": (
        "Raids:Any >= 1", "Gain Outposts:Down >= 1", "Outposts:Standing >= 1 and Roster:Guard >= 2 and HeadLevel >= 2", "Posts of the capital put out of action",
        "They have a post out there with better guns than ours. Take it or burn it. I don't mind which.",
        (5, .5, 0, 0), (2, 4, 1), "",
        "The cache is a post of the capital. Selling what we know of it to another camp is not possible."),
    "MILITARY_009": (
        "Raids:Any >= 1", "Level Readiness >= 6 and Held Days >= 1", "Roster:Guard >= 1 and HeadLevel >= 2",
        "Guard, kits, shelter, walls, medicine, light; Hours ready",
        "They have seen what we have. They will be back for it. Six things have to stand, and stand for a day.",
        (6, .6, 0, 0), (2, 4, 0), "",
        "No camp sends scouts who could be stopped or misled, so this is the second half: the defence itself."),
    "MILITARY_011": (
        "Raids:Any >= 1", "Gain Camps:Leaderless >= 1", "Camps:Raiders >= 1 and HeadLevel >= 2", "Raiding camps without their leader",
        "Their people follow one voice. Take it away and half of them go home. I am not telling you how.",
        (4, .5, 0, 0), (3, 4, 1), "",
        "Counts a camp that has lost its leader or fallen. Nobody can be captured, turned or discredited."),
    "LOGISTICS_004": (
        "Reports >= 1 or Relays >= 1", "Gain Pins:Shelter >= 1 and Gain Pins:Danger >= 1 and Level Relays >= 1", "Roster:Hauler >= 1 and Pieces:Depot >= 1",
        "Resting places marked; Dangers marked; Depots out on the way",
        "My people walk all day. Mark me one road: where to rest, where not to go, and a depot at the far end.",
        (5, .3, 0, 0), (1, 4, 0), "",
        "Read as one shelter and one danger marked on a map and a depot 40 m or more from the middle of the camp."),
    "MEDICAL_006": (
        "Wounded >= 1", "Count Dressings >= 3", "Roster:Hunter >= 1 and Stock:MED_BANDAGE,MED_SUTURE_KIT >= 1", "Trips with a dressing in the pack",
        "They come back with sleeves tied round it. Keep bandages in the stores and they will take one along. I want to see three do it.",
        (6, .5, 0, 240), (1, 4, 0), "",
        "Hunters and scouts take one from the stores by themselves; the player keeps them stocked."),
    "MEDICAL_008": (
        "Raids:Loss >= 1 or Wounded >= 2", "Count Drills >= 1 and Level Posts:Supplied >= 1 and Peak Kept:Medical >= 2",
        "Posts:SafeRoom >= 1 and Depots:Medical >= 1", "Drills that went well; Refuges with supplies in them; Medicine in a Medical Store",
        "From the wall to my table, how long? Nobody knows. Call the drill, and put bandages where they will end up.",
        (6, .5, 0, 240), (1, 4, 0), "",
        "Nobody is carried: the drill is the run to the safe rooms, called at a leader office."),
    "CIVIC_009": (
        "Camps:Friends >= 1", "Gain Camps:Deals >= 2", "Roster >= 4", "Deals and gifts with other camps",
        "Good will goes stale like bread. Trade with them, or give them something, twice. Then it is worth calling a word.",
        (4, .3, 0, 0), (1, 3, 1), "",
        "Of the terms on the sheet, trade is the one a request can ask for. A treaty is made at their gate when they offer one."),
    # Since the camp has water, sickbeds and a memorial (Audits/2026-12-22/39, 40).
    "MEDICAL_004": (
        "Sick >= 1", "Level Living:Sickbed >= 1 and Level Living:Latrine >= 1", "Roster >= 5",
        "A sickbed; A latrine",
        "They're coughing on each other in there. Give me a bed for the sick ones, and dig a latrine. Away from the fire, please.",
        (8, .6, 48, 0), (1, 3, 0), "",
        "Quarantine is the sickbed: whoever lies in it passes nothing on. Tools and food are not kept apart."),
    "MEDICAL_011": (
        REVIEW, "Level Living:Sickbed >= 2 and Level Living:Latrine >= 1 and Level Living:Cask >= 1 and Peak Kept:Medical >= 10", "Living:Sickbed >= 1 and Roster:Medic >= 1",
        "Sickbeds; A latrine; A cask or rain catcher; Medicine in a Medical Store",
        "I've stitched people up on a crate since we landed. I want two sickbeds, a latrine and a cask, and ten pieces of medicine on the shelf.",
        (3, .3, 0, 0), (3, 4, 1), "RetireCondition",
        "The med station is the sickbeds and the Medical Store together."),
    "CIVIC_010": (
        "Living:Unmourned >= 1", "Level Living:Memorial >= 1 and Count Services >= 1", "Living:Unmourned >= 1",
        "A memorial; A service for the dead",
        "There are people buried out there and no stone. I want one with their names on it, and an hour of everybody's day.",
        (6, .5, 0, 48), (0, 4, 0), "",
        "The service is held with F at the memorial, by day. It ends grief at once."),
    # Since machines wear, eight crops can be sown, runs go on supply and prisoners are held (Audits/2026-12-22/41 to 45).
    "FARMER_007": (
        "Crops:Sown <= 1", "Gain Crops:Known >= 2 and Level Crops:Sown >= 3",
        "Beds:Planted >= 2 and Crops:Known <= 6", "Crops tried out; Different crops on the beds",
        "One crop in every bed. If a rot takes to it, that's all of them gone. Try two of the wild ones and get three kinds in the ground.",
        (5, .4, 0, 0), (2, 4, 0), "",
        "Classified = tested on the Research Bench, grown once in a trial bed or eaten. A sample is one piece of the crop."),
    "FARMER_011": (
        "HeadLevel >= 3", "Level Crops:Vaulted >= 3 and Level Crops:VaultedEarth >= 1 and Held Days >= 1",
        "Tech:TN_AGRICULTURE_T1 >= 1 and Beds:Planted >= 2", "Crops put by in the vault; Potatoes from Earth in the vault; Hours kept",
        "If the beds go, there's nothing to put back in the ground. Build me a vault and shut three crops away in it, potatoes too. Nobody eats those.",
        (4, .4, 0, 0), (3, 4, 2), "",
        "The vault is a store of its own (PL_SEED_VAULT_T1). Four pieces of a crop count as enough to start again. The settling ending does not ask for it."),
    "ENGINEER_008": (
        "Machines:WornBench >= 1", "Level Machines:WornBench <= 0 and Count Serviced >= 1",
        "", "Worn benches; Machines serviced",
        "That bench is a quarter worn. One part fixes it today, two when it has stopped.",
        (6, .5, 48, 120), (1, 3, 0), "",
        "Calibration = a service with the part the bench asks for. A worn bench makes no bad parts; it stops."),
    "ENGINEER_009": (
        "Machines:Any >= 6", "Level Machines:Worn <= 0 and Peak Stock:CMP_FASTENER_SET,CMP_FUSE_LINK_PACK >= 6 and Level PowerShort <= 0 and Held Days >= 2",
        "Pieces:Depot >= 1 and HeadLevel >= 2", "Machines due for service; Spare parts in the stores; Benches short of power; Hours in order",
        "Six machines now, and I'm mending them with what's in my pockets. Six spare parts in the stores, everything serviced, two days without a stop.",
        (5, .5, 0, 0), (2, 4, 0), "",
        "The maintenance schedule is the engineers' own (QRUpkeepRules.h). Nobody can say what is switched off first."),
    "MILITARY_010": (
        "Prisoners >= 1", "Count Questioned >= 1 and Count Settled >= 1",
        "", "Questions put to a prisoner; Prisoners let go or taken in",
        "We have a prisoner. Ask what they know. Then let them go or take them in. My people can't stand at that door forever.",
        (7, .6, 72, 120), (1, 3, 1), "",
        "Secured = brought to the camp and held. Treating is feeding: a prisoner eats with the camp. A prisoner who escapes counts as neither."),
    "LOGISTICS_008": (
        "Runs:Long >= 1", "Count Convoys >= 1 and Gain Pins:Shelter >= 1",
        "Roster:Hauler >= 1 and HeadLevel >= 2", "Legs walked with one of you beside them; Fallback places marked",
        "They walk that road alone with our goods on their back. Go with them once, and mark a place to put the load down if it comes to that.",
        (5, .4, 0, 0), (2, 4, 0), "",
        "Asked once a run of 200 m or more is set up; a shorter leg does not count. A player has to be within 200 m for most of the way. The manifest is what the run takes and brings. The cache is a shelter marked on the map."),
    "LOGISTICS_010": (
        "Unhoused >= 3", "Level Unhoused <= 0 and Count Talked >= 3 and Level Living:Sickbed >= 1",
        "Roster:Hauler >= 1 and Tech:RS_CAMP_T0 >= 1", "Colonists without a bunk; People you have talked to; Sickbeds",
        "Three of them sleep on the ground and I don't know what any of them can do. A bed each, a word with each, and a sickbed in case one starts coughing.",
        (6, .5, 72, 120), (1, 0, 3), "",
        "A newcomer is read as a colonist without a bunk. Everybody eats the same, so no ration is set."),
    "LOGISTICS_011": (
        "Blocked:Nodes >= 1 or Waiting >= 1", "Level Runs >= 1 and Count RunsDone >= 2",
        "Relays >= 1 and Runs < 1 and Roster:Hauler >= 1", "Supply runs set up; Runs that came home",
        "There's a depot out there with goods in it, and we fetch them when somebody thinks of it. Set up a run. Out, back, out again, without anyone asking.",
        (5, .4, 0, 0), (3, 4, 1), "",
        "The route is a supply run between two depots, with a sled or a pack animal where there is one. Rest and danger are the run's own rules (QRRouteRules.h)."),
}

# Rows that stay out, whose old reason names something the game has by now.
REASONS = {
    "MINER_005": "colonists do not wear masks or hazard gear",
    "MINER_011": "no other camp claims a deposit, so there is nothing to share, sabotage or defend",
    "FARMER_001": "there is no quarantine store: porters bring every food to the pantry. Untested food is asked for by LD_RESEARCH_001",
    "FARMER_010": "a heat wave passes within a day, and rations cannot be set",
    "ENGINEER_004": "no store for one building site: builders draw from every depot in reach",
    "RESEARCH_011": "Remnant modules do not disturb the power grid",
    "RESEARCH_013": "traded goods are what they look like: nothing is sabotaged or incompatible",
    "LOGISTICS_002": "nothing to stage: a bench draws from every store in reach and from the pack at no loss",
    "CIVIC_004": "rations are the same for everybody and nobody hoards",
    "CIVIC_006": "answered at the gate itself when a group arrives (UQRNeighbourDirector)",
    "CIVIC_007": "nobody of the camp steals or sabotages",
    "HUNTER_005": "there are no traps to set",
    "RESEARCH_014": "a core is studied or used like any other find: nobody asks how it should be handled",
    "CIVIC_011": "the camp has no council on what it wants to be; its course is chosen in the main story",
}


def _line(cells):
    out = io.StringIO()
    csv.writer(out, lineterminator="").writerow(cells)
    return out.getvalue()


def _number(value):
    return ("%g" % value)


def _offered(key):
    trigger, objective, requires, labels, concern, pace, reward, focus, read_as = OFFERED[key]
    priority, severity, patience, repeat = pace
    xp, desk, colony = reward
    return ["LD_" + key, "1", DESK[key.split("_")[0]], trigger, objective, requires, labels, concern,
            _number(priority), _number(severity), _number(patience), _number(repeat), _number(xp), _number(desk),
            _number(colony), focus, "24" if focus == "TimberPriority" else "0", read_as, ""]


def main(check=False):
    with io.open(BINDINGS_CSV, encoding="utf-8", newline="") as f:
        text = f.read()
    end = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(end)
    if next(csv.reader([lines[0].lstrip("\ufeff")])) != COLUMNS:
        raise RuntimeError("unexpected columns in " + BINDINGS_CSV)
    seen, changed = set(), []
    for i, line in enumerate(lines[1:], 1):
        if not line:
            continue
        old = next(csv.reader([line]))
        key = old[0][3:]
        if key in OFFERED:
            new = _offered(key)
        elif key in REASONS and old[1] != "1":
            new = old[:-1] + [REASONS[key]]
        else:
            continue
        seen.add(key)
        if new != old:
            lines[i] = _line(new)
            changed.append(key)
    missing = (set(OFFERED) | set(REASONS)) - seen
    if missing:
        raise RuntimeError("no row for " + ", ".join(sorted(missing)))
    print("[directives] {} rows offered here, {} reasons, {} differ{}".format(
        len(OFFERED), len(REASONS), len(changed), "" if check or not changed else ", written"))
    if changed and not check:
        with io.open(BINDINGS_CSV, "w", encoding="utf-8", newline="") as f:
            f.write(end.join(lines))
    return not (check and changed)


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
