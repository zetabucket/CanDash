#!/usr/bin/env python3
"""Generate the dash's parameter table from a ZombieVerter param_prj.h.

Every PARAM_ENTRY and VALUE_ENTRY becomes one row: unique id, name, unit, category,
and (for enumerated values) the "N=Name" list so the dash can print "Run" instead of 1.

The unique id is what the dash puts on the CAN bus (SDO index 0x2100 | id>>8, subindex id&0xFF),
so this table must come from the same param_prj.h as the firmware in the car. Re-run after any
ZombieVerter firmware update:

    python tools/gen_params.py path/to/Stm32-vcu/include/param_prj.h \
        [path/to/errormessage_prj.h] -o firmware/components/dashcore/src/params_table.cpp
"""
import argparse
import re
import sys
from pathlib import Path


def join_continuations(text: str) -> str:
    return re.sub(r"\\\s*\n", " ", text)


def parse_defines(text: str) -> dict:
    """#define NAME "a" "b"  ->  {NAME: "ab"} (string-literal defines only)."""
    out = {}
    for m in re.finditer(r"^\s*#define\s+(\w+)\s+((?:\"[^\"]*\"\s*)+)\s*$", text, re.M):
        out[m.group(1)] = "".join(re.findall(r"\"([^\"]*)\"", m.group(2)))
    return out


def parse_enum(s: str):
    """'0=Off, 1=Run' -> [(0,'Off'),(1,'Run')] or None if not an enum string."""
    items = []
    for part in s.split(","):
        part = part.strip()
        m = re.fullmatch(r"(-?\d+)=(\S.*)", part)
        if not m:
            return None
        items.append((int(m.group(1)), m.group(2).strip()))
    return items or None


def is_bitfield(items) -> bool:
    vals = [v for v, _ in items if v != 0]
    if not vals or min(vals) < 0 or 3 in vals or max(vals) < 4:
        return False
    return all(v & (v - 1) == 0 for v in vals)


def c_str(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


RX7_EXTRA = [(2306, "ContStat", "RX7CONTSTAT"), (2400, "FltRed", "RX7FLTRED"), (2401, "FltAmber", "RX7FLTAMB"),
             (2402, "FltRedEn", "RX7FLTRED"), (2403, "FltAmbEn", "RX7FLTAMB")]
RX7_ENUMS = {
    "RX7CONTSTAT": "0=Off, 1=Closed, 2=Bleeding, 3=Ok, 4=NoSense, 5=Welded, 6=BusLost",
    "RX7FLTRED": "0=none, 1=CONTWELD, 2=BUSLOST, 4=PRECHARGE, 8=OVERVOLT, 16=HVIL, 32=BMSLOST, 64=CELLHIGH, 128=CELLLOW, 256=BATTHOT, 512=MOTORHOT, 1024=INVHOT, 2048=LVFAIL, 4096=ISOFAULT, 8192=SOCCRIT",
    "RX7FLTAMB": "0=none, 1=BATTCOLD, 2=IMBALANCE, 4=SOCLOW, 8=HOTDERATE, 16=LVLOW, 32=SHUNTLOST, 64=CONTNOSENSE, 128=KEYPADLOST, 256=INVCANLOST, 512=ISOLOW",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("param_prj")
    ap.add_argument("errormessage_prj", nargs="?")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()

    text = join_continuations(Path(a.param_prj).read_text(encoding="utf-8", errors="replace"))
    defines = parse_defines(text)
    ver = re.search(r"#define\s+VER\s+(\S+)", text)
    ver = ver.group(1) if ver else "unknown"

    if a.errormessage_prj:
        et = join_continuations(Path(a.errormessage_prj).read_text(encoding="utf-8"))
        names = re.findall(r"ERROR_MESSAGE_ENTRY\((\w+)\s*,", et)
        # libopeninv numbers errors from 1; 0 means no error.
        defines["errorListString"] = ", ".join(["0=NONE"] + [f"{i+1}={n}" for i, n in enumerate(names)])

    rows = []
    for m in re.finditer(r"PARAM_ENTRY\(\s*(\w+)\s*,\s*(\w+)\s*,\s*(\"[^\"]*\"|\w+)\s*,"
                         r"\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*(\d+)\s*\)", text):
        cat, name, unit, mn, mx, df, pid = m.groups()
        rows.append(dict(kind="PARAM", cat=defines.get(cat, cat), name=name, unit=unit,
                         min=float(mn), max=float(mx), id=int(pid)))
    for m in re.finditer(r"VALUE_ENTRY\(\s*(\w+)\s*,\s*(\"[^\"]*\"|\w+)\s*,\s*(\d+)\s*\)", text):
        name, unit, pid = m.groups()
        rows.append(dict(kind="VALUE", cat="Values", name=name, unit=unit, min=0.0, max=0.0, id=int(pid)))

    if not rows:
        sys.exit("no PARAM_ENTRY / VALUE_ENTRY found")
    # RX7 fork fault interface v3 (ContStat, FltRed, FltAmber and their En masks). Added when the
    # source param_prj.h doesn't define them yet, so the dash can decode them on either firmware.
    have = {r["id"] for r in rows}
    for pid, name, en in RX7_EXTRA:
        if pid not in have:
            rows.append(dict(kind="VALUE", cat="Values", name=name, unit=en, min=0.0, max=0.0, id=pid))
    defines.update({k: v for k, v in RX7_ENUMS.items() if k not in defines})
    ids = [r["id"] for r in rows]
    dup = {i for i in ids if ids.count(i) > 1}
    if dup:
        sys.exit(f"duplicate ids: {sorted(dup)}")

    enum_tables = {}
    for r in rows:
        u = r["unit"]
        r["enum"] = None
        if u.startswith('"'):
            r["unit"] = u.strip('"')
        elif u in defines and parse_enum(defines[u]):
            r["enum"] = u
            enum_tables[u] = parse_enum(defines[u])
            r["unit"] = ""
        else:
            r["unit"] = ""  # enum macro we can't resolve (e.g. CAN_DEV) -> show raw number

    # The dash only reads; flag values vs settable parameters for the picker groups.
    rows.sort(key=lambda r: (r["kind"] != "VALUE", r["cat"], r["name"].lower()))

    o = []
    o.append("// GENERATED by tools/gen_params.py from ZombieVerter param_prj.h. Do not edit.")
    o.append(f"// Source firmware version: {ver}")
    o.append('#include "params_table.h"\n')
    o.append("namespace dash {\n")
    o.append(f'const char* const kZvFirmwareVersion = "{ver}";\n')
    for en, items in sorted(enum_tables.items()):
        o.append(f"static const EnumItem k_{en}[] = {{")
        for v, n in items:
            o.append(f"    {{{v}, {c_str(n)}}},")
        o.append("};")
    o.append("")
    o.append("const ParamInfo kParams[] = {")
    for r in rows:
        en = r["enum"]
        etab = f"k_{en}" if en else "nullptr"
        ecount = len(enum_tables[en]) if en else 0
        bf = "true" if en and is_bitfield(enum_tables[en]) else "false"
        kind = "ParamKind::Value" if r["kind"] == "VALUE" else "ParamKind::Setting"
        o.append(f"    {{{r['id']}, {c_str(r['name'])}, {c_str(r['unit'])}, {c_str(r['cat'])}, {kind}, "
                 f"{etab}, {ecount}, {bf}}},")
    o.append("};")
    o.append("const int kParamCount = sizeof(kParams) / sizeof(kParams[0]);\n")
    o.append("}  // namespace dash")
    Path(a.out).write_text("\n".join(o) + "\n", encoding="utf-8")
    print(f"{len(rows)} entries ({sum(r['kind']=='VALUE' for r in rows)} values), "
          f"{len(enum_tables)} enum tables, firmware {ver} -> {a.out}")


if __name__ == "__main__":
    main()
