#!/usr/bin/env python3
"""Turn Google Benchmark JSON (from frt_gbench / frt_gbench_splay) into Markdown tables, one per multiplier.

usage: gbench_table.py a.json [b.json ...]   (several files are merged, e.g. normal + splay)
Rows are containers, columns are insert/find/iterate/erase in ns per op (the `ns_per_op` counter).
"""
import json
import sys
from collections import defaultdict

OPS = ["insert", "find", "iterate", "erase"]


def main(paths):
    if not paths:
        sys.exit(__doc__)
    tables = defaultdict(lambda: defaultdict(dict))  # mult -> container -> op -> ns
    order = []
    for p in paths:
        with open(p) as f:
            data = json.load(f)
        for b in data["benchmarks"]:
            if b.get("run_type") == "aggregate" or "error_occurred" in b:
                continue
            parts = b["name"].split("/")
            if len(parts) < 3 or parts[0] not in OPS:
                continue
            op, cont, mult = parts[0], parts[1], int(parts[2].lstrip("m"))
            if cont not in order:
                order.append(cont)
            tables[mult][cont][op] = b["ns_per_op"]
    for mult in sorted(tables):
        print(f"### Key multiplier m={mult} (ns per op)\n")
        print("| container | " + " | ".join(OPS) + " |")
        print("|---|" + "---:|" * len(OPS))
        for cont in order:
            if cont in tables[mult]:
                row = tables[mult][cont]
                cells = [f"{row[o]:.1f}" if o in row else "-" for o in OPS]
                print(f"| {cont} | " + " | ".join(cells) + " |")
        print()


if __name__ == "__main__":
    main(sys.argv[1:])
