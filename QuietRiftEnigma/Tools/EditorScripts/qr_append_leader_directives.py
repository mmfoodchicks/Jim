"""
qr_append_leader_directives.py -- which of the design's 124 leader directives the
game offers since heads of department act (2026-12-22,
Audits/2026-12-22/21_colony_work.md).

The sheet DT_MissionsLeaderDirectives.csv says what a head asks for. The rows of
DT_LeaderDirectiveBindings.csv say how the game reads it: a trigger, an
objective and what must exist, in the clauses of QRDirectiveRules.h. This script
writes the 60 rows that became possible with stores by kind, sleds, tiredness,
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
}

# Rows that stay out, whose old reason names something the game has by now.
REASONS = {
    "WOODCUT_003": "noise markers cannot be placed and a felling job without an alert is not recorded",
    "WOODCUT_006": "no wildfire, and no line of brush can be cleared",
    "WOODCUT_009": "storms exist, but work under cover and storm injuries are not recorded against a job",
    "MINER_005": "colonists do not wear masks or hazard gear",
    "MINER_006": "animals hear noise, but how loud a job was is not recorded",
    "MINER_011": "no other camp claims a deposit, so there is nothing to share, sabotage or defend",
    "HUNTER_008": "a hunt without a wasted shot is not recorded",
    "FARMER_001": "there is no quarantine store: porters bring every food to the pantry. Untested food is asked for by LD_RESEARCH_001",
    "FARMER_007": "only two crops can be sown, and there is no seed stock",
    "FARMER_010": "a heat wave passes within a day, and rations cannot be set",
    "ENGINEER_004": "no store for one building site: builders draw from every depot in reach",
    "ENGINEER_009": "power exists, but no maintenance schedule, spare-part buffer or shutoff priority",
    "RESEARCH_011": "Remnant modules do not disturb the power grid",
    "RESEARCH_013": "traded goods are what they look like: nothing is sabotaged or incompatible",
    "RESEARCH_016": "what is classified is kept in each player's own journal, not for the colony",
    "MILITARY_003": "a drill is an act the game keeps no record of",
    "MILITARY_009": "other camps send no scouts who could be stopped or misled",
    "MILITARY_010": "nobody is taken captive and nobody changes sides",
    "MILITARY_011": "a camp's leader can be killed, not captured, turned or discredited",
    "LOGISTICS_002": "nothing to stage: a bench draws from every store in reach and from the pack at no loss",
    "LOGISTICS_008": "camps trade through an envoy at the gate; there is no convoy to plan",
    "LOGISTICS_010": "newcomers arrive with a job, there is no quarantine, and LD_CIVIC_002 asks for the bunks",
    "LOGISTICS_011": "no caravan route: one person pulls a sled, and nobody is sent along a route with one",
    "MEDICAL_004": "no quarantine bed, and tools or water are not kept apart",
    "MEDICAL_006": "scouts and hunters carry no medical kit",
    "MEDICAL_008": "a drill is an act the game keeps no record of",
    "MEDICAL_011": "no med station or quarantine to build",
    "CIVIC_004": "rations are the same for everybody and nobody hoards",
    "CIVIC_006": "answered at the gate itself when a group arrives (UQRNeighbourDirector)",
    "CIVIC_007": "nobody of the camp steals or sabotages",
    "CIVIC_009": "terms are made with a camp's envoy (UQRNeighbourDirector), not at a desk",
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
