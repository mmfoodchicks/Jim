"""Inventory committed Word documents, nested archives and workbooks.
Requires Python 3 and openpyxl. --index emits section offsets and fingerprints.
--find REGEX searches all body paragraphs, tables and worksheet rows.
The default ID check tests data presence only. It cannot confirm gameplay.
"""
import argparse
import csv
import hashlib
import io
import json
import re
import subprocess
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import openpyxl

ROOT = Path(__file__).resolve().parents[2]


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT)


def sources(paths):
    seen = set()

    def read(path, data):
        digest = hashlib.sha256(data).hexdigest()
        if digest in seen:
            return
        seen.add(digest)
        if path.endswith('.zip'):
            with ZipFile(io.BytesIO(data)) as archive:
                for name in archive.namelist():
                    if not name.endswith('/'):
                        yield from read(path + '!' + name, archive.read(name))
        else:
            yield path, data, digest

    for ext in ('.docx', '.xlsx', '.zip'):
        for path in paths:
            if path.endswith(ext):
                yield from read(path, git('show', 'HEAD:' + path))


def paragraphs(data):
    with ZipFile(io.BytesIO(data)) as doc:
        body = ET.fromstring(doc.read('word/document.xml'))
        for p in body.findall('.//{*}p'):
            text = ''.join(t.text or '' for t in p.findall('.//{*}t')).strip()
            if text:
                style = p.find('{*}pPr/{*}pStyle')
                kind = next(iter(style.attrib.values()), '') if style is not None else ''
                yield kind, text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--find')
    mode.add_argument('--index', action='store_true')
    args = parser.parse_args()
    search = re.compile(args.find, re.I) if args.find else None
    paths = git('ls-tree', '-r', '--name-only', '-z', 'HEAD').decode().split('\0')
    index = {}
    sheets = {}
    for path, data, digest in sources(paths):
        name = Path(path.split('!')[-1]).name
        record = index[path] = dict(sha256=digest)
        if path.endswith('.docx'):
            record['sections'] = []
            for i, (style, text) in enumerate(paragraphs(data), 1):
                if style.startswith(('Heading', 'Title')):
                    record['sections'].append([i, style, text])
                if search and search.search(text):
                    print(f'{name} [{i}] {text}')
                record['paragraphs'] = i
        elif path.endswith('.xlsx'):
            workbook = openpyxl.load_workbook(io.BytesIO(data), read_only=True)
            record['sheets'] = {}
            for sheet in workbook:
                rows = []
                for i, row in enumerate(sheet.values, 1):
                    values = [str(cell).strip() if cell is not None else '' for cell in row]
                    if not any(values):
                        continue
                    rows.append(values)
                    if search and search.search(' '.join(values)):
                        print(f'{name} {sheet.title} [{i}] ' + ' | '.join(values))
                record['sheets'][sheet.title] = len(rows)
                if 'v1_5' in name:
                    sheets[sheet.title] = rows
            workbook.close()
        else:
            raise ValueError(f'Unclassified handoff file {path}')
    if args.index:
        print(json.dumps(index, indent=2, ensure_ascii=False))
    if search or args.index:
        return
    for path, data in index.items():
        print(Path(path.split('!')[-1]).name, data.get('paragraphs', 0),
              len(data.get('sections', [])), len(data.get('sheets', {})))
    files = {Path(f).stem: f for f in paths if f.endswith('.csv')}
    missing = 0
    for title, table in {
        'Items_Master': 'Items_Master', 'Recipes': 'Recipes', 'Reference_Components': 'ReferenceComponents',
        'Missions_Main_Questline': 'MissionsMainQuestline', 'Missions_Leader_Directives': 'MissionsLeaderDirectives',
        'Missions_Side_Quests': 'MissionsSideQuests', 'Missions_Faction_Contracts': 'MissionsFactionContracts',
        'Procedural_Mission_Templates': 'ProceduralMissionTemplates', 'Leader_Parameters': 'LeaderParameters',
        'Leader_Conditions_Debuffs': 'LeaderConditions', 'Leader_Moral_Compass': 'LeaderMoralCompass',
        'Visual_Flora': 'Flora_v15', 'Visual_Fauna': 'Species_v15',
        'Variables_Canonical': 'VariablesCanonical', 'Variables_Save': 'VariablesSave',
        'Variables_Worldgen': 'VariablesWorldgen', 'Food_Nutrition_Stats': 'FoodNutritionStats',
    }.items():
        source = sheets[title]
        first = 2 if source[0][0] == title else 1
        expected = {r[0] for r in source[first:] if r[0]}
        rows = csv.reader(io.StringIO(git('show', 'HEAD:' + files['DT_' + table]).decode('utf-8-sig')))
        actual = {r[0].strip() for r in rows if r}
        missing += len(expected - actual)
        print(f'{title}: {len(expected & actual)}/{len(expected)}', *sorted(expected - actual))
    if missing:
        raise SystemExit(f'Missing {missing} design IDs')


if __name__ == '__main__':
    main()
