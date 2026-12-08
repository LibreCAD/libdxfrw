#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Size, structure and duplication metrics for the tracked source tree.

    tools/metrics.py [--json OUT] [--compare BASELINE] [--base REF]
                     [--build-dir DIR] [--window N]

Areas: src, dwg2dxf, tests (C++), tools (Python, research excluded), research
(tools/research, docs/research, metadata). "Logic" lines exclude generated data
tables (DATA_RE). Functions are measured with a brace scanner that ignores
comments, strings and preprocessor lines; nested lambdas count toward their
enclosing function.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
CXX = (".cpp", ".cc", ".c", ".h", ".hpp", ".inc")
DATA_RE = re.compile(r"(cptable\d+|cptable_\w+|casefold_data)\.h$")
AREAS = {
    "src": lambda p: p.startswith("src/") and p.endswith(CXX),
    "dwg2dxf": lambda p: p.startswith("dwg2dxf/") and p.endswith(CXX),
    "tests": lambda p: p.startswith("tests/") and p.endswith(CXX),
    "tools_py": lambda p: p.startswith("tools/") and p.endswith(".py"),
}
RESEARCH = ("metadata/",)
FUNC_LIMITS = (150, 400, 1000)
FILE_LIMIT = 2500
HEAD_STOP = re.compile(r"^(template\s*<.*?>\s*)?(typedef\s+)?(class|struct|union|namespace|extern)\b")


def git(*args: str) -> str:
    return subprocess.run(["git", *args], cwd=ROOT, check=True,
                          capture_output=True, text=True).stdout


def tracked() -> list[str]:
    return [p for p in git("ls-files").splitlines() if (ROOT / p).is_file()]


def strip_code(text: str) -> str:
    """Return text with comments, strings, chars and preprocessor lines blanked
    (newlines kept so line numbers survive)."""
    out, i, n = [], 0, len(text)
    bol = True
    while i < n:
        c = text[i]
        if bol and c in " \t#":
            j = i
            while j < n and text[j] in " \t":
                j += 1
            if j < n and text[j] == "#":
                while j < n and not (text[j] == "\n" and text[j - 1] != "\\"):
                    out.append("\n" if text[j] == "\n" else "")
                    j += 1
                i = j
                continue
        bol = c == "\n"
        if text.startswith("//", i):
            while i < n and text[i] != "\n":
                i += 1
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        elif c == "R" and text.startswith('R"', i) and (i == 0 or not text[i - 1].isalnum()):
            m = re.match(r'R"([^()\\ ]{0,16})\(', text[i:])
            if m:
                end = text.find(")" + m.group(1) + '"', i + m.end())
                j = n if end < 0 else end + len(m.group(1)) + 2
                out.append('""' + "\n" * text.count("\n", i, j))
                i = j
            else:
                out.append(c)
                i += 1
        elif c == "'" and i and text[i - 1].isalnum():
            out.append(c)
            i += 1
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            out.append(c + c + "\n" * text.count("\n", i, j))
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def classify(head: str) -> str:
    head = " ".join(head.split())
    if not head:
        return "other"
    if HEAD_STOP.match(head) and "(" not in head.split("{")[0].split(":")[0]:
        return "decl"
    if head.startswith("enum"):
        return "other"
    probe = re.sub(r"operator\s*[^\s(]+", "operator", head)
    depth = 0
    for ch in probe:
        depth += (ch == "(") - (ch == ")")
        if ch == "=" and depth == 0:
            return "other"
    return "func" if "(" in head else "other"


def functions(text: str):
    """Yield (start_line, length, header) for each top-level function body."""
    code = strip_code(text)
    stack: list[tuple] = []  # (kind, line, header, saved_head)
    head: list[str] = []
    line = 1
    for ch in code:
        if ch == "\n":
            line += 1
            head.append(" ")
            continue
        in_body = bool(stack) and stack[-1][0] not in ("decl",)
        if ch == "{":
            if in_body:
                stack.append(("other", line, "", None))
            else:
                text_head = " ".join("".join(head).split())
                text_head = re.sub(r"^((public|private|protected)\s*:\s*)+", "", text_head)
                if re.search(r"\)\s*:[^;{}]*\b\w+\s*$", text_head):
                    stack.append(("init", line, "", head))  # brace in ctor init list
                else:
                    kind = classify(text_head)
                    stack.append((kind, line, text_head[:120], None))
            head = []
        elif ch == "}":
            if stack:
                kind, ln, info, saved = stack.pop()
                if kind == "func":
                    yield ln, line - ln + 1, info
                head = saved + ["x"] if kind == "init" else []
        elif ch == ";" and not in_body:
            head = []
        elif not in_body:
            head.append(ch)


def norm_lines(text: str) -> list[str]:
    out = []
    for raw in text.splitlines():
        s = " ".join(raw.split())
        if s and not re.fullmatch(r"[{}();,\s]*|#endif|break;|else|\} else \{", s):
            out.append(s)
    return out


def duplication(files: dict[str, list[str]], window: int) -> dict:
    seen: set[bytes] = set()
    total = dup = 0
    for path in sorted(files):
        lines = files[path]
        total += len(lines)
        marked = bytearray(len(lines))
        for i in range(len(lines) - window + 1):
            key = hashlib.blake2b("\n".join(lines[i:i + window]).encode(), digest_size=12).digest()
            if key in seen:
                marked[i:i + window] = b"\x01" * window
            else:
                seen.add(key)
        dup += sum(marked)
    return {"lines": total, "duplicated": dup, "percent": round(100.0 * dup / max(total, 1), 2)}


def measure(window: int) -> dict:
    files = tracked()
    res: dict = {"areas": {}, "files_total": len(files)}
    norm_src: dict[str, list[str]] = {}
    norm_tests: dict[str, list[str]] = {}
    longest: list = []
    for area, pred in AREAS.items():
        rows = []
        for p in filter(pred, files):
            text = (ROOT / p).read_text(errors="replace")
            data = bool(DATA_RE.search(p))
            n = text.count("\n") + (not text.endswith("\n") and bool(text))
            rows.append((p, n, data))
            if p.endswith(CXX) and not data:
                (norm_tests if area == "tests" else norm_src)[p] = norm_lines(text)
                for ln, length, head in functions(text):
                    longest.append((length, p, ln, head, area))
        logic = [r for r in rows if not r[2]]
        big = max(logic, key=lambda r: r[1], default=("", 0, False))
        res["areas"][area] = {
            "files": len(rows), "lines": sum(r[1] for r in rows),
            "logic_lines": sum(r[1] for r in logic),
            "data_lines": sum(r[1] for r in rows if r[2]),
            "max_file": {"path": big[0], "lines": big[1]},
            "files_over_limit": sum(1 for r in logic if r[1] > FILE_LIMIT),
        }
    longest.sort(reverse=True)
    for key, keep in (("functions", lambda f: f[4] in ("src", "dwg2dxf")),
                      ("functions_tests", lambda f: f[4] == "tests")):
        sel = [f for f in longest if keep(f)]
        res[key] = {f"ge_{lim}": sum(1 for f in sel if f[0] >= lim) for lim in FUNC_LIMITS}
        res[key]["lines_in_ge_1000"] = sum(f[0] for f in sel if f[0] >= 1000)
        res[key]["top"] = [{"lines": f[0], "path": f[1], "line": f[2], "head": f[3]}
                           for f in sel[:20]]
    size_histogram = {"areas": {}, "files": {}}
    for area in ("src", "dwg2dxf", "tests"):
        area_functions = [f for f in longest if f[4] == area]
        size_histogram["areas"][area] = {
            "functions": len(area_functions),
            **{f"ge_{limit}": sum(1 for f in area_functions if f[0] >= limit)
               for limit in FUNC_LIMITS},
        }
        paths = sorted({f[1] for f in area_functions})
        for path in paths:
            file_functions = [f for f in area_functions if f[1] == path]
            counts = {f"ge_{limit}": sum(1 for f in file_functions if f[0] >= limit)
                      for limit in FUNC_LIMITS}
            if counts["ge_150"]:
                size_histogram["files"][path] = {
                    "functions": len(file_functions), **counts,
                }
    res["function_size_histogram"] = size_histogram
    res["duplication_src_dwg2dxf"] = duplication(
        {p: l for p, l in norm_src.items()}, window)
    res["duplication_tests"] = duplication(norm_tests, window)
    res["research"] = {
        "files": sum(1 for p in files if p.startswith(RESEARCH)),
        "bytes": sum((ROOT / p).stat().st_size for p in files if p.startswith(RESEARCH)),
    }
    return res


def build_facts(build_dir: Path) -> dict:
    out: dict = {}
    r = subprocess.run(["ctest", "--test-dir", str(build_dir), "-N"],
                       capture_output=True, text=True)
    m = re.search(r"Total Tests:\s*(\d+)", r.stdout)
    if m:
        out["ctest_registered"] = int(m.group(1))
    libs = sorted(build_dir.glob("libdxfrw*.a")) + sorted(build_dir.glob("libdxfrw*.so"))
    out["library_bytes"] = {p.name: p.stat().st_size for p in libs}
    return out


def pr_files(base: str) -> dict:
    try:
        names = git("diff", "--name-only", f"{base}...HEAD").split()
        stat = git("diff", "--shortstat", f"{base}...HEAD").strip()
    except subprocess.CalledProcessError:
        return {}
    return {"base": base, "changed_files": len(names), "shortstat": stat}


def flat(d: dict, prefix: str = "") -> dict:
    out = {}
    for k, v in d.items():
        if k == "top":
            continue
        key = f"{prefix}{k}"
        if isinstance(v, dict):
            out.update(flat(v, key + "."))
        elif isinstance(v, (int, float)):
            out[key] = v
    return out


def report(cur: dict, base: dict | None) -> str:
    c, b = flat(cur), flat(base) if base else {}
    width = max(len(k) for k in c)
    lines = []
    for k in sorted(c):
        delta = f"  ({c[k] - b[k]:+g})" if k in b and b[k] != c[k] else ""
        lines.append(f"{k:<{width}}  {c[k]:>12g}{delta}")
    for key in ("functions", "functions_tests"):
        top = cur.get(key, {}).get("top", [])[:6]
        if top:
            lines.append(f"\nlongest {key.replace('_', ' ')}:")
            lines += [f"  {t['lines']:>6}  {t['path']}:{t['line']}  {t['head'][:70]}" for t in top]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--json", help="write metrics to this file")
    ap.add_argument("--compare", help="baseline JSON to diff against")
    ap.add_argument("--base", help="git ref for the PR changed-file count")
    ap.add_argument("--build-dir", type=Path, help="CMake build dir (ctest count, lib size)")
    ap.add_argument("--window", type=int, default=10, help="duplicate window in lines")
    a = ap.parse_args()
    cur = measure(a.window)
    if a.base:
        cur["pr"] = pr_files(a.base)
    if a.build_dir:
        cur["build"] = build_facts(a.build_dir)
    base = json.loads(Path(a.compare).read_text()) if a.compare else None
    if a.json:
        Path(a.json).write_text(json.dumps(cur, indent=1, sort_keys=True) + "\n")
    print(report(cur, base))
    return 0


if __name__ == "__main__":
    sys.exit(main())
