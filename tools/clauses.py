import os
import re
from dataclasses import dataclass

TAG = re.compile(
    r" (?P<standard>[A-Z][A-Za-z0-9]*(?:[/-][A-Za-z0-9]+)*(?: (?:[A-Z][A-Za-z0-9]*(?:[/-][A-Za-z0-9]+)*|[0-9]+(?:-[0-9]+)*))*)"
    r":(?P<year>[0-9]{4}) (?P<clause>(?:[A-Z]|[0-9]+)(?:\.[0-9]+)*)"
)
REGISTRY = "registry/clauses.tsv"
MATRIX = "build/conformance/matrix.tsv"
HEADER = ["standard", "year", "clause", "title"]


@dataclass(frozen=True, order=True)
class Clause:
    standard: str
    year: str
    clause: str

    def __str__(self):
        return f"{self.standard}:{self.year} {self.clause}"


@dataclass(frozen=True)
class Tag:
    path: str
    line: int
    clause: Clause
    isTest: bool

    def place(self):
        return f"{self.path}:{self.line}"


def clauseOf(text):
    match = TAG.fullmatch(text)
    return Clause(match["standard"], match["year"], match["clause"]) if match else None


def readRegistry(path, report):
    with open(path, encoding="utf-8", errors="replace") as file:
        lines = file.read().split("\n")
    if lines[-1] == "":
        lines.pop()
    if not lines or lines[0].split("\t") != HEADER:
        report(f"{path}:1: the first line is not the header standard, year, clause and title, separated by tabs")
        return None
    rows = {}
    for number, row in enumerate(lines[1:], 2):
        fields = row.split("\t")
        clause = clauseOf(f" {fields[0]}:{fields[1]} {fields[2]}") if len(fields) == len(HEADER) else None
        if clause is None:
            report(f"{path}:{number}: not a row of a standard, its year, a clause and a title, separated by tabs")
        elif clause in rows:
            report(f"{path}:{number}: {clause} is listed twice")
        else:
            rows[clause] = (fields[3], number)
    return rows


def writeMatrix(rows, tags):
    os.makedirs(os.path.dirname(MATRIX), exist_ok=True)
    with open(MATRIX, "w", encoding="utf-8", newline="\n") as file:
        file.write("\t".join([*HEADER, "code", "tests"]) + "\n")
        for clause, (title, _) in sorted(rows.items(), key=lambda row: row[1][1]):
            code = " ".join(tag.place() for tag in tags if tag.clause == clause and not tag.isTest)
            tests = " ".join(tag.place() for tag in tags if tag.clause == clause and tag.isTest)
            file.write("\t".join([clause.standard, clause.year, clause.clause, title, code, tests]) + "\n")


def checkClauses(tags, report):
    if not os.path.isfile(REGISTRY):
        if tags:
            report(f"{REGISTRY} is missing: the sources have clause tags, so list each clause there")
        return
    rows = readRegistry(REGISTRY, report)
    if rows is None:
        return
    for tag in tags:
        if tag.clause not in rows:
            report(f"{tag.place()}: {tag.clause} is not in {REGISTRY}")
    tested = {tag.clause for tag in tags if tag.isTest}
    untested = {}
    for tag in tags:
        if not tag.isTest and tag.clause not in tested:
            untested.setdefault(tag.clause, tag)
    for clause, tag in untested.items():
        report(f"{tag.place()}: {clause} has no test under tests/ with the same tag")
    writeMatrix(rows, tags)
