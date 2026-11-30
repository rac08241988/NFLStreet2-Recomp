# Generate a dtk symbols.txt for NFL Street 2 using the mitsevox/nflstreet2 decomp's
# analysis seeds (config/GN7E69-rev0/analysis.json), then overlay its names.tsv.
import json, sys, subprocess, re, pathlib
DECOMP = pathlib.Path('/workspace/gc-recomp/repos/nflstreet2-decomp')
OUT = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(DECOMP / 'tools'))
import analyze
plan = json.loads((DECOMP / 'config/GN7E69-rev0/analysis.json').read_text())
dol = OUT.parent / 'work/main.dol'
seed = "".join(f"{i['symbol']} = .text:{i['start']}; // type:{k} size:0x{int(i['end'],16)-int(i['start'],16):X}\n"
               for key, k in (("data_ranges", "object"), ("function_seeds", "function")) for i in plan[key])
seed += "".join(f"{n} = ABS:{a}; // type:label\n" for n, a in plan["absolute_symbols"].items())
(OUT / 'symbols.txt').write_text(seed)
(OUT / 'splits.txt').write_text(analyze.section_description(plan["section_kinds"]))
cfg = (f"object: {json.dumps(str(dol))}\nsymbols: symbols.txt\nsplits: splits.txt\nwrite_asm: false\nskip_cfa_ranges:\n"
       + "".join(f"  - start: .text:{r['start']}\n    end: .text:{r['end']}\n" for r in plan["data_ranges"])
       + "block_relocations:\n"
       + "".join(f"  - source: .text:{r['start']}\n    end: .text:{r['end']}\n" for r in plan["data_ranges"]))
(OUT / 'config.yml').write_text(cfg)
subprocess.run(['dtk', 'dol', 'split', '-j', '4', 'config.yml', str(OUT.parent / 'work/split-out')], cwd=OUT, check=True,
               stdout=subprocess.DEVNULL)
# overlay names from names.tsv (address -> SDK/sibling name) onto fn_XXXXXXXX entries
names = {}
for l in open(DECOMP / 'config/GN7E69-rev0/boundaries/names.tsv'):
    if l.startswith('0x'):
        f = l.split('\t'); names[int(f[0], 16)] = (f[2], int(f[1]))
rows = (OUT / 'symbols.txt').read_text().splitlines(); out = []; used = set(); n = 0
for r in rows:
    m = re.match(r'^(\S+) = (\.\w+):0x([0-9A-Fa-f]+); // (.*)$', r)
    if m and 'type:function' in r:
        a = int(m.group(3), 16)
        if a in names and names[a][0] not in used and re.match(r'^[A-Za-z_][\w@$]*$', names[a][0]):
            used.add(names[a][0]); r = f"{names[a][0]} = {m.group(2)}:0x{a:08X}; // {m.group(4)}"; n += 1
    out.append(r)
ov = [l.split() for l in open(OUT / 'overrides.txt') if l.strip() and not l.startswith('#')]
for a, sz, nm in ov:
    a = int(a, 16); sz = int(sz, 16)
    out = [r for r in out if not re.match(rf'^\S+ = \.\w+:0x{a:08X};', r)]
    if sz: out.append(f"{nm} = .text:0x{a:08X}; // type:function size:0x{sz:X}")
(OUT / 'symbols.txt').write_text("\n".join(out) + "\n")
print("functions:", sum('type:function' in r for r in out), "named from names.tsv:", n)
