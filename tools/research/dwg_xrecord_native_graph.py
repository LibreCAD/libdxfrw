#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare XRECORDs through named dictionary edges in LibreDWG JSON.

Extension anchors use object type and handle. Equal anchors are candidates
for identity, and do not prove that an object survived a native resave.
"""
import argparse
from collections import Counter
import json
import subprocess


DICTIONARIES = {"DICTIONARY", "DICTIONARYWDFLT"}


class JsonObject(dict):
    def __init__(self, pairs):
        super().__init__(pairs)
        self.duplicate_keys = len(self) != len(pairs)
        self.pairs = pairs


def target(handle):
    return handle[-1] if handle else 0


def graph(objects):
    index = {}
    for obj in objects:
        if "handle" not in obj:
            continue
        h = target(obj["handle"])
        if h in index:
            raise ValueError(f"duplicate handle {h:x}")
        index[h] = obj
    roots = [obj for obj in index.values() if obj.get("object") in DICTIONARIES
             and target(obj.get("ownerhandle")) == 0]
    if len(roots) != 1:
        raise ValueError(f"expected one root dictionary, found {len(roots)}")
    records, edges = {}, Counter()

    def walk(dictionary, path, ancestors):
        h = target(dictionary["handle"])
        if h in ancestors:
            edges["cycles"] += 1
            return
        items = dictionary.get("items", {})
        counts = Counter(name for name, _ in items.pairs) if getattr(
            items, "duplicate_keys", False) else {}
        for name, ref in items.items():
            if counts.get(name, 0) > 1:
                edges["duplicate_names"] += 1
                continue
            child = index.get(target(ref))
            if child is None:
                edges["missing"] += 1
                continue
            if target(child.get("ownerhandle")) != h:
                edges["foreign"] += 1
                continue
            edges["owned"] += 1
            key = path + (name,)
            if child.get("object") == "XRECORD":
                if key in records:
                    raise ValueError("duplicate XRECORD path")
                records[key] = child
            elif child.get("object") in DICTIONARIES:
                walk(child, key, ancestors | {h})

    walk(roots[0], ("root",), set())
    for h, obj in index.items():
        ref = target(obj.get("xdicobjhandle"))
        if not ref:
            continue
        dictionary = index.get(ref)
        if not dictionary or dictionary.get("object") not in DICTIONARIES:
            edges["bad_extension"] += 1
            continue
        if target(dictionary.get("ownerhandle")) != h:
            edges["foreign_extension"] += 1
            continue
        kind = obj.get("object", obj.get("entity", "?"))
        walk(dictionary, ("extension", kind, str(h)), set())
    return records, edges


def compare(source, resave):
    a, ae = graph(source)
    b, be = graph(resave)
    common = a.keys() & b.keys()
    changed = Counter(field for path in common for field in ("cloning", "xdata")
                      if a[path].get(field) != b[path].get(field))
    return {"source_paths": len(a), "resave_paths": len(b),
            "same_paths": len(common), "source_only": len(a.keys() - b.keys()),
            "resave_only": len(b.keys() - a.keys()), "changed": dict(changed),
            "source_edges": dict(ae), "resave_edges": dict(be)}


def self_test():
    def obj(h, kind, owner, **extra):
        return dict(handle=[0, h], object=kind, ownerhandle=[0, owner], **extra)
    source = [obj(1, "DICTIONARY", 0, items={"item": [0, 2]}),
              obj(2, "XRECORD", 1, cloning=1, xdata=[[70, 5]]),
              obj(3, "LINE", 0, xdicobjhandle=[0, 4]),
              obj(4, "DICTIONARY", 3, items={"extra": [0, 5]}),
              obj(5, "XRECORD", 4, cloning=2, xdata=[])]
    same = compare(source, source)
    if same["same_paths"] != 2 or same["changed"]:
        raise ValueError("valid graph control failed")
    changed = [*source[:1], obj(2, "XRECORD", 1, cloning=1, xdata=[[70, 6]]),
               source[2], obj(4, "DICTIONARY", 9, items={"extra": [0, 5]}), source[4]]
    result = compare(source, changed)
    if (result["source_only"] != 1 or result["changed"] != {"xdata": 1}
            or result["resave_edges"].get("foreign_extension") != 1):
        raise ValueError("changed graph control failed")
    try:
        graph(source + [source[0]])
    except ValueError:
        pass
    else:
        raise ValueError("duplicate handle accepted")
    duplicate_items = JsonObject([("item", [0, 2]), ("item", [0, 2])])
    paths, edges = graph([obj(1, "DICTIONARY", 0, items=duplicate_items), *source[1:]])
    if len(paths) != 1 or edges.get("duplicate_names") != 1:
        raise ValueError("ambiguous dictionary entry accepted")


def read(executable, path):
    result = subprocess.run([executable, "-O", "minJSON", path], check=True,
                            capture_output=True, timeout=90)
    return json.loads(result.stdout, object_pairs_hook=JsonObject)["OBJECTS"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dwgread", default="dwgread")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--require-exact", action="store_true")
    parser.add_argument("files", nargs="*")
    args = parser.parse_args()
    self_test()
    if args.self_test and not args.files:
        print("XRECORD graph controls passed")
        return
    if len(args.files) != 2:
        parser.error("provide a source and a resave DWG")
    result = compare(*(read(args.dwgread, path) for path in args.files))
    print(json.dumps(result, sort_keys=True))
    edge_errors = any(count for key in ("source_edges", "resave_edges")
                      for edge, count in result[key].items() if edge != "owned")
    if args.require_exact and (result["source_only"] or result["resave_only"]
                               or result["changed"] or edge_errors):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
