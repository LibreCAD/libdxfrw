#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Plan and verify mechanical C++ source splits using libclang.

A manifest pins the original Git revision and partitions its source lines.
Ranges include declarations, comments and blank lines. Its optional regular
expression checks the qualified names in a range. For example:

    source: src/example.cpp
    baseline: pr106/p1-done
    prelude: 14
    src/example/first.cpp: 15-120 ^(?:first|Example::read)$
    src/example/second.cpp: 121-240 ^Example::

Each range is inclusive. Output paths may repeat for nonadjacent ranges.
List a private shared header using the same range syntax, and use
`include: relative/path.h` to insert its include in each generated .cpp.
Review shared state, linkage and the generated declarations before building.
`--apply` writes only absent paths. After review, remove the original file
and update the canonical build inventory. `--verify` reads the original from
Git, so the comparison still works after the source has moved. A
`refactored: qualified_function_name` entry explicitly excludes that function
body from the exact body comparison when a planned decomposition changes it;
all other function bodies remain checked.

Set LIBDXFRW_LIBCLANG to a libclang path if it is outside the platform search
paths. Pass project-specific compiler flags with repeated --clang-arg.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import ctypes as ct
from ctypes.util import find_library
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from metrics import functions, strip_code

ROOT = Path(__file__).resolve().parents[1]
FUNCTION_KINDS = {8, 21, 24, 25, 26, 30}
NAMESPACE = 22
BODY_KINDS = {202, 224}
CONTAINERS = {2, 3, 4, 5, 22, 23, 31, 32, 350}
NEXT = 1


class Cursor(ct.Structure):
    _fields_ = [("kind", ct.c_int), ("data_index", ct.c_int),
                ("data", ct.c_void_p * 3)]


class Location(ct.Structure):
    _fields_ = [("data", ct.c_void_p * 2), ("value", ct.c_uint)]


class Extent(ct.Structure):
    _fields_ = [("data", ct.c_void_p * 2), ("begin", ct.c_uint), ("end", ct.c_uint)]


class ClangString(ct.Structure):
    _fields_ = [("data", ct.c_void_p), ("flags", ct.c_uint)]


Visitor = ct.CFUNCTYPE(ct.c_uint, Cursor, Cursor, ct.c_void_p)


@dataclass(frozen=True)
class Definition:
    name: str
    kind: str
    first: int
    last: int
    body: bytes
    internal: bool


@dataclass(frozen=True)
class Scope:
    first: int
    last: int
    opener: str


@dataclass
class Source:
    definitions: list[Definition]
    scopes: list[Scope]
    indivisible: list[tuple[int, int, str]]
    file_variables: set[str]


class Clang:
    def __init__(self, arguments: list[str]):
        selected = os.environ.get("LIBDXFRW_LIBCLANG")
        if not selected and sys.platform == "darwin":
            clang = Path(subprocess.check_output(["xcrun", "--find", "clang"],
                                                 text=True).strip())
            selected = str(clang.parents[1] / "lib" / "libclang.dylib")
        selected = selected or find_library("clang")
        if not selected:
            raise ValueError("libclang not found. Set LIBDXFRW_LIBCLANG to its path.")
        self.lib = ct.CDLL(selected)
        self.arguments = ["-x", "c++", "-std=c++17", "-I" + str(ROOT / "src"),
                          "-I" + str(ROOT / "src/intern"), "-I" + str(ROOT / "dwg2dxf")]
        if sys.platform == "darwin":
            sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
            self.arguments.extend(["-isysroot", sdk])
        self.arguments.extend(arguments)
        ptr, cint, uint, char = ct.c_void_p, ct.c_int, ct.c_uint, ct.c_char_p
        self.bind("createIndex", ptr, cint, cint)
        self.bind("disposeIndex", None, ptr)
        self.bind("parseTranslationUnit", ptr, ptr, char, ct.POINTER(char), cint,
                  ptr, uint, uint)
        self.bind("disposeTranslationUnit", None, ptr)
        self.bind("getTranslationUnitCursor", Cursor, ptr)
        self.bind("getCursorLocation", Location, Cursor)
        self.bind("Location_isFromMainFile", cint, Location)
        self.bind("getCursorExtent", Extent, Cursor)
        self.bind("getRangeStart", Location, Extent)
        self.bind("getRangeEnd", Location, Extent)
        self.bind("getFileLocation", None, Location, ct.POINTER(ptr),
                  ct.POINTER(uint), ct.POINTER(uint), ct.POINTER(uint))
        self.bind("getCursorSpelling", ClangString, Cursor)
        self.bind("getCursorSemanticParent", Cursor, Cursor)
        self.bind("getCursorKindSpelling", ClangString, cint)
        self.bind("getCursorLinkage", cint, Cursor)
        self.bind("getCString", char, ClangString)
        self.bind("disposeString", None, ClangString)
        self.bind("visitChildren", uint, Cursor, Visitor, ptr)
        self.bind("getNumDiagnostics", uint, ptr)
        self.bind("getDiagnostic", ptr, ptr, uint)
        self.bind("getDiagnosticSeverity", cint, ptr)
        self.bind("getDiagnosticSpelling", ClangString, ptr)
        self.bind("disposeDiagnostic", None, ptr)

    def bind(self, name, result, *arguments):
        fn = getattr(self.lib, "clang_" + name)
        fn.restype = result
        fn.argtypes = arguments
        setattr(self, name, fn)

    def string(self, value):
        try:
            return (self.getCString(value) or b"").decode("utf-8")
        finally:
            self.disposeString(value)

    def name(self, cursor):
        return self.string(self.getCursorSpelling(cursor))

    def qualified_name(self, cursor):
        names = [self.name(cursor)]
        parent = self.getCursorSemanticParent(cursor)
        while parent.kind in CONTAINERS - {350}:
            name = self.name(parent)
            names.append(name or "(anonymous namespace)")
            parent = self.getCursorSemanticParent(parent)
        return "::".join(reversed(names))

    def children(self, cursor):
        children = []

        @Visitor
        def collect(child, _parent, _data):
            if self.Location_isFromMainFile(self.getCursorLocation(child)):
                children.append(child)
            return NEXT

        self.visitChildren(cursor, collect, None)
        return children

    def point(self, location):
        line, offset = ct.c_uint(), ct.c_uint()
        self.getFileLocation(location, None, ct.byref(line), None, ct.byref(offset))
        return line.value, offset.value

    def extent(self, cursor):
        span = self.getCursorExtent(cursor)
        return (self.point(self.getRangeStart(span)), self.point(self.getRangeEnd(span)))

    def scan(self, path, allow_diagnostics=False):
        data = path.read_bytes()
        arguments = (ct.c_char_p * len(self.arguments))(*map(os.fsencode, self.arguments))
        index = self.createIndex(0, 0)
        tu = self.parseTranslationUnit(index, os.fsencode(path), arguments,
                                       len(arguments), None, 0, 0)
        try:
            if not tu:
                raise ValueError(f"could not parse {path}")
            errors = []
            for i in range(self.getNumDiagnostics(tu)):
                diagnostic = self.getDiagnostic(tu, i)
                try:
                    if self.getDiagnosticSeverity(diagnostic) >= 3:
                        errors.append(self.string(self.getDiagnosticSpelling(diagnostic)))
                finally:
                    self.disposeDiagnostic(diagnostic)
            if errors and not allow_diagnostics:
                raise ValueError(f"{path}: " + "\n".join(errors[:8]))
            source = Source([], [], [], set())
            self.scan_children(self.getTranslationUnitCursor(tu), data, source)
            return source
        finally:
            if tu:
                self.disposeTranslationUnit(tu)
            self.disposeIndex(index)

    def scan_children(self, parent, data, source):
        for cursor in self.children(parent):
            (first, start), (last, end) = self.extent(cursor)
            kind = cursor.kind
            if kind == NAMESPACE:
                brace = data.find(b"{", start, end)
                if brace < 0:
                    raise ValueError(f"could not read namespace opener at line {first}")
                source.scopes.append(Scope(first, last, data[start:brace + 1].decode()))
            else:
                source.indivisible.append((first, last, self.name(cursor)))
            if kind == 9 and parent.kind in {NAMESPACE, 350}:
                source.file_variables.add(self.name(cursor))
            if kind in FUNCTION_KINDS:
                for child in self.children(cursor):
                    if child.kind in BODY_KINDS:
                        (_, body_start), (_, body_end) = self.extent(child)
                        source.definitions.append(Definition(
                            self.qualified_name(cursor), self.string(self.getCursorKindSpelling(kind)),
                            first, last, data[body_start:body_end],
                            self.getCursorLinkage(cursor) in (2, 3)))
                        break
            elif kind in CONTAINERS:
                self.scan_children(cursor, data, source)


@dataclass(frozen=True)
class Part:
    path: str
    first: int
    last: int
    names: re.Pattern


@dataclass
class Manifest:
    source: str
    baseline: str
    prelude: int
    verify_only: bool
    limit: int
    includes: list[str]
    verify_paths: list[str]
    verify_headers: list[str]
    exceptions: dict[str, int]
    refactored: set[str]
    parts: list[Part]

    def limit_for(self, path):
        return self.exceptions.get(path, self.limit)


def project_path(text):
    candidate = Path(text)
    if (not re.fullmatch(r"[A-Za-z0-9_./+-]+", text) or
            candidate.is_absolute() or ".." in candidate.parts or
            not (ROOT / candidate).resolve().is_relative_to(ROOT)):
        raise ValueError(f"expected a repository-relative path: {text}")
    return text


def read_manifest(path):
    setting, parts, includes, verify_paths, verify_headers = {}, [], [], [], []
    exceptions, refactored = {}, set()
    verify_only = False
    for row in path.read_text().splitlines():
        row = row.strip()
        if not row or row.startswith("#"):
            continue
        key, value = (p.strip() for p in row.split(":", 1))
        if key == "include":
            includes.append(project_path(value))
        elif key == "verify":
            verify_paths.append(project_path(value))
        elif key == "verify_header":
            verify_headers.append(project_path(value))
        elif key == "verify_only":
            if value not in {"true", "false"}:
                raise ValueError("verify_only must be true or false")
            verify_only = value == "true"
        elif key == "exception":
            exception_path, maximum = value.split()
            exception_path = project_path(exception_path)
            if exception_path in exceptions:
                raise ValueError(f"duplicate line-limit exception: {exception_path}")
            exceptions[exception_path] = int(maximum)
        elif key == "refactored":
            name = value.replace("(anonymous namespace)::", "")
            if not name or name in refactored:
                raise ValueError(f"invalid or duplicate refactored function: {value}")
            refactored.add(name)
        elif key in {"source", "baseline", "prelude", "limit"}:
            if key in setting:
                raise ValueError(f"duplicate manifest setting: {key}")
            setting[key] = value
        else:
            span, *pattern = value.split(maxsplit=1)
            first, last = map(int, span.split("-"))
            parts.append(Part(project_path(key), first, last, re.compile(pattern[0] if pattern else ".")))
    source = project_path(setting["source"])
    if ((not parts and not (verify_only and verify_paths))
            or any(part.path == source for part in parts)):
        raise ValueError("manifest needs new output paths")
    output_headers = {p.path for p in parts if p.path.endswith(".h")}
    output_headers.update(path for path in verify_paths if path.endswith(".h"))
    if any(name not in output_headers for name in includes):
        raise ValueError("shared include must be an output .h path or verify path")
    output_paths = {part.path for part in parts} | set(verify_paths) | set(verify_headers)
    if set(exceptions) - output_paths:
        raise ValueError("line-limit exception must name an output or verify path")
    if any(maximum <= int(setting.get("limit", 3000))
           for maximum in exceptions.values()):
        raise ValueError("line-limit exception must exceed the default limit")
    return Manifest(source, setting["baseline"], int(setting["prelude"]),
                    verify_only, int(setting.get("limit", 3000)), includes,
                    verify_paths, verify_headers, exceptions, refactored, parts)


def original(manifest):
    return subprocess.check_output(["git", "show", f"{manifest.baseline}:{manifest.source}"], cwd=ROOT)


def plan(manifest, source, scan, announce=True):
    lines = source.decode().splitlines(keepends=True)
    prelude = "".join(lines[:manifest.prelude])
    if manifest.prelude < 0 or manifest.limit < 1:
        raise ValueError("invalid prelude or line limit")
    cursor = manifest.prelude + 1
    outputs, use_symbols, definitions_by_part = defaultdict(list), defaultdict(set), defaultdict(int)
    for part in manifest.parts:
        if part.first != cursor or not part.first <= part.last <= len(lines):
            raise ValueError(f"{part.path}: noncontiguous source range at line {cursor}")
        cursor = part.last + 1
        for first, last, name in scan.indivisible:
            if first < part.first <= last or first <= part.last < last:
                raise ValueError(f"{part.path}: range breaks declaration {name} at {first}-{last}")
        for definition in scan.definitions:
            if part.first <= definition.first <= part.last:
                if not part.names.search(definition.name):
                    raise ValueError(f"{part.path}:{definition.first}: unexpected {definition.name}")
                definitions_by_part[part.path] += 1
        opening = [s.opener for s in scan.scopes if s.first < part.first <= s.last]
        closing = [s for s in scan.scopes if s.first <= part.last < s.last]
        fragment = "".join(lines[part.first - 1:part.last])
        wrapped = "\n".join(opening + [fragment.rstrip("\n")] + ["}"] * len(closing))
        outputs[part.path].append(wrapped + "\n")
        use_symbols[part.path].update(re.findall(r"\b[A-Za-z_]\w*\b", strip_code(fragment)))
    if cursor != len(lines) + 1:
        raise ValueError(f"unassigned source after line {cursor - 1}")
    if sum(definitions_by_part.values()) != len(scan.definitions):
        raise ValueError("split prelude contains function definitions")
    rendered = {}
    for path, chunks in outputs.items():
        includes = ("".join(f'#include "{os.path.relpath(header, Path(path).parent)}"\n'
                            for header in manifest.includes) if path.endswith(".cpp") else "")
        output_text = prelude + includes + "\n".join(chunks)
        source_dir = Path(manifest.source).parent
        output_dir = Path(path).parent
        if source_dir != output_dir:
            def relocate(match):
                name = match.group(2)
                original = ROOT / source_dir / name
                if not original.is_file():
                    return match.group(0)
                relative = Path(os.path.relpath(original, ROOT / output_dir)).as_posix()
                return match.group(1) + relative + match.group(3)
            output_text = re.sub(r'(#include\s+")([^"]+)(")', relocate,
                                 output_text)
        rendered[path] = output_text
        if path.endswith(".h"):
            guard = "LIBDXFRW_SPLIT_" + re.sub(r"\W", "_", path).upper()
            rendered[path] = f"#ifndef {guard}\n#define {guard}\n{rendered[path]}#endif\n"
        count = len(rendered[path].splitlines())
        limit = manifest.limit_for(path)
        if count > limit:
            raise ValueError(f"{path}: {count} lines exceeds limit {limit}")
        if announce:
            exception = " (explicit exception)" if path in manifest.exceptions else ""
            print(f"{path}: {count} lines, {definitions_by_part[path]} definitions{exception}")
    if announce:
        print("Possible shared helper uses, including definitions:")
        candidates = {d.name for d in scan.definitions if d.internal}
        candidates.update(scan.file_variables)
        for name in sorted(candidates):
            uses = [path for path, words in use_symbols.items() if name.rsplit("::", 1)[-1] in words]
            if len(uses) > 1:
                marker = " [file-scope data]" if name in scan.file_variables else ""
                print(f"  {name}{marker}: {', '.join(uses)}")
        for definition in scan.definitions:
            body = strip_code(definition.body.decode())
            variables = scan.file_variables & set(re.findall(r"\b[A-Za-z_]\w*\b", body))
            if definition.internal and (variables or re.search(r"\bstatic\s+", body)):
                details = ", ".join(sorted(variables))
                print(f"  review helper state: {definition.name}" + (f" ({details})" if details else ""))
    return rendered


def hashes(definitions):
    return Counter((d.name.replace("(anonymous namespace)::", "").removeprefix("drw_detail::"),
                    hashlib.sha256(d.body.replace(b"\r\n", b"\n")).hexdigest())
                   for d in definitions)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    for operation in ("list", "plan", "apply", "verify"):
        mode.add_argument("--" + operation, type=Path)
    parser.add_argument("--clang-arg", action="append", default=[])
    args = parser.parse_args()
    try:
        clang = Clang(args.clang_arg)
        if args.list:
            scan = clang.scan(args.list.resolve())
            for d in sorted(scan.definitions, key=lambda d: d.first):
                role = "helper" if d.internal else "definition"
                print(f"{d.first:5}-{d.last:<5} {d.kind:<18} {role:<10} {d.name}")
            print(f"{len(scan.definitions)} Clang definitions; "
                  f"{len(list(functions(args.list.read_text())))} metrics scanner spans")
            return 0
        manifest = read_manifest(args.plan or args.apply or args.verify)
        if manifest.verify_only and not args.verify:
            raise ValueError("verification-only manifests support --verify only")
        origin = ROOT / manifest.source
        source = original(manifest)
        if args.verify:
            # Preserve quoted includes from the original source directory.
            clang.arguments.extend(["-iquote", str(origin.parent)])
            with tempfile.TemporaryDirectory(prefix="libdxfrw-split-") as scratch:
                baseline = Path(scratch) / manifest.source
                baseline.parent.mkdir(parents=True, exist_ok=True)
                baseline.write_bytes(source)
                baseline_headers = []
                for header in manifest.verify_headers:
                    header_path = Path(header)
                    baseline_header = Path(scratch) / header_path
                    baseline_header.parent.mkdir(parents=True, exist_ok=True)
                    baseline_header.write_bytes(subprocess.check_output(
                        ["git", "show", f"{manifest.baseline}:{header}"], cwd=ROOT))
                    baseline_headers.append(baseline_header)
                before = list(clang.scan(
                    baseline, allow_diagnostics=baseline.suffix == ".inc").definitions)
                for baseline_header in baseline_headers:
                    before.extend(clang.scan(baseline_header).definitions)
            after = []
            outputs = ([p.path for p in manifest.parts] + manifest.verify_paths
                       + manifest.verify_headers)
            seen_parts = []
            for path in dict.fromkeys(outputs):
                output = ROOT / path
                limit = manifest.limit_for(path)
                if len(output.read_text().splitlines()) > limit:
                    raise ValueError(f"{path} exceeds {limit} lines")
                # Include fragments are compiled in their aggregator, so a
                # fragment may reference an internal helper in an earlier
                # part. Pre-include earlier fragments in source order while
                # scanning the current fragment as the main file. This gives
                # Clang the same declarations as the actual aggregator and
                # still counts each function body only once.
                part_clang = Clang(args.clang_arg)
                part_clang.arguments.extend(["-iquote", str(origin.parent)])
                if output.suffix == ".inc":
                    for previous in seen_parts:
                        if Path(previous).suffix == ".inc":
                            part_clang.arguments.extend(
                                ["-include", str(ROOT / previous)])
                after.extend(part_clang.scan(
                    output, allow_diagnostics=output.suffix == ".inc").definitions)
                seen_parts.append(path)
            before_names = {d.name.replace("(anonymous namespace)::", "")
                            for d in before}
            after_names = {d.name.replace("(anonymous namespace)::", "")
                           for d in after}
            missing_refactors = manifest.refactored - before_names - after_names
            if missing_refactors:
                raise ValueError("refactored functions not found before or after split: "
                                 + ", ".join(sorted(missing_refactors)))
            old = hashes(d for d in before
                         if d.name.replace("(anonymous namespace)::", "")
                         not in manifest.refactored)
            new = hashes(d for d in after
                         if d.name.replace("(anonymous namespace)::", "")
                         not in manifest.refactored)
            if old != new:
                raise ValueError(f"function bodies differ: {sum((old-new).values())} missing, "
                                 f"{sum((new-old).values())} added")
            preserved = sum(
                1 for d in after
                if d.name.replace("(anonymous namespace)::", "")
                not in manifest.refactored)
            print(f"Preserved {preserved} function bodies")
            if manifest.refactored:
                print("Explicitly refactored functions: "
                      + ", ".join(sorted(manifest.refactored)))
            return 0
        if origin.read_bytes() != source:
            raise ValueError(f"{origin} differs from the manifest baseline")
        rendered = plan(manifest, source, clang.scan(origin))
        if args.apply:
            if any((ROOT / path).exists() for path in rendered):
                raise ValueError("refusing to overwrite split output")
            for path, text in rendered.items():
                output = ROOT / path
                output.parent.mkdir(exist_ok=True, parents=True)
                with output.open("x") as handle:
                    handle.write(text)
        return 0
    except (KeyError, OSError, ValueError, re.error, subprocess.CalledProcessError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
