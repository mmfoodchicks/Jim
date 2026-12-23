"""What caves name in code exists: the crew's things, the logs and rope of a
frame, what the shoring study costs. Run: python3 Tools/Tests/test_caves.py"""
import csv
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
GAME = ROOT / 'Source/QuietRiftEnigma/Private'

items = {row['ItemId'] for row in csv.DictReader((ROOT / 'Content/QuietRift/Data/DT_ItemStats.csv').open(encoding='utf-8-sig'))}
rules = (GAME / 'QRCaveRules.h').read_text(encoding='utf-8')
roof = (GAME / 'QRCaveRoof.cpp').read_text(encoding='utf-8')

crew = re.search(r'Crew\[\] = \{(.*?)\n\t\};', rules, re.S).group(1)
named = set(re.findall(r'\{"([A-Z_]+)"', crew))
assert len(named) == 7, named
named |= set(re.findall(r'TEXT\("((?:MAT|MED|FOD|CMP|CON)_[A-Z_]+)"\)', roof))
assert {'MAT_BINDING_ROPE', 'MAT_STONE_CHUNK', 'MAT_GLASSBARK_LOG'} <= named
missing = sorted(named - items)
assert not missing, missing

micro = (ROOT / 'Source/QRCraftingResearch/Public/QRMicroResearchRules.h').read_text(encoding='utf-8')
stat = re.search(r'TEXT\("(CaveIn\w+)"\)', roof).group(1)
assert f'"{stat}"' in micro, 'the study that calms a roof is not on sale'
print(f'caves: ok ({len(named)} items)')
