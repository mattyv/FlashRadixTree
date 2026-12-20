#!/usr/bin/env python3
"""Turn Google Benchmark JSON (from frt_gbench / frt_gbench_splay) into Markdown tables, one per multiplier.

usage: gbench_table.py a.json [b.json ...]   (several files are merged, e.g. normal + splay)
Rows are containers, columns are insert/find/iterate/erase in ns per op (the `ns_per_op` counter).
With --benchmark_repetitions the median over the repetitions is used (the `median` aggregate if the file has one).
Exits non-zero if no usable rows are found, if the same benchmark appears in two files, or if a benchmark errored.
"""
import json
import statistics
import sys
from collections import defaultdict

OPS = ["insert", "find", "iterate", "erase"]


def main(paths):
    if not paths:
        sys.exit(__doc__)
    if len(set(paths)) != len(paths):
        sys.exit('error: the same file is given twice')
    iters = defaultdict(list)   # name -> ns_per_op of each repetition
    medians = {}                # name -> median aggregate
    owner = {}                  # name -> file
    problems = []
    for p in paths:
        with open(p) as f:
            data = json.load(f)
        for b in data["benchmarks"]:
            name = b.get("run_name", b["name"])
            parts = name.split("/")  # <op>/<container>/m<mult>[/real_time]
            name = "/".join(parts[:3])
            if len(parts) < 3 or parts[0] not in OPS or not parts[2].startswith("m"):
                continue
            if "error_occurred" in b or b.get("error_message"):
                problems.append(f"{name}: {b.get('error_message', 'error')}")
                continue
            if owner.setdefault(name, p) != p:
                problems.append(f"{name}: appears in both {owner[name]} and {p}")
                continue
            if b.get("run_type") == "aggregate":
                if b.get("aggregate_name") == "median":
                    medians[name] = b["ns_per_op"]
            else:
                iters[name].append(b["ns_per_op"])
    values = {}
    for name in list(dict.fromkeys(list(iters) + list(medians))):
        values[name] = medians.get(name, None)
        if values[name] is None:
            values[name] = statistics.median(iters[name])
    tables = defaultdict(lambda: defaultdict(dict))
    order = []
    for name, v in values.items():
        op, cont, mult = name.split("/")
        mult = int(mult[1:])
        if cont not in order:
            order.append(cont)
        tables[mult][cont][op] = v
    for pr in problems:
        print("error: " + pr, file=sys.stderr)
    if not values:
        print("error: no usable benchmark rows", file=sys.stderr)
        sys.exit(1)
    for mult in sorted(tables):
        print(f"### Key multiplier m={mult} (ns per op)\n")
        print("| container | " + " | ".join(OPS) + " |")
        print("|---|" + "---:|" * len(OPS))
        for cont in order:
            if cont in tables[mult]:
                row = tables[mult][cont]
                print(f"| {cont} | " + " | ".join(f"{row[o]:.1f}" if o in row else "-" for o in OPS) + " |")
        print()
    if problems:
        sys.exit(1)


if __name__ == "__main__":
    main(sys.argv[1:])
