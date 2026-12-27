import functools
import os
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from clauses import Tag, checkClauses, clauseOf
from lexer import lexed
from tracked import ListError, contentOf, textFiles, trackedFiles

LINE_LIMIT = 250
CONTROL = re.compile(rb"[\x00-\x08\x0B-\x1F\x7F]")
SUFFIX = re.compile(r"\.[^./]+$")
BRAND = re.compile(r"vehiq[ _.\-]?labs", re.IGNORECASE)
TAG_FORM = "// <standard>:<year> <clause>, such as // ISO 15765-2:2016 9.6.5.2 or // W3C XML Schema Part 1:2004 3.2.4"


def checkText(files, report):
    checked = 0
    for file in textFiles(files):
        checked += 1
        for number, line in enumerate(contentOf(file).split(b"\n"), 1):
            if CONTROL.search(line):
                message = f"{file.path}:{number}: control byte or carriage return"
                if file.guessedBinary:
                    suffix = SUFFIX.search(file.path)
                    pattern = f"*{suffix.group()}" if suffix else file.path
                    message += f'; git guesses that the file is binary: if it is, declare it in .gitattributes with "{pattern} binary", otherwise remove the byte'
                report(message)
                break
    if not checked:
        report("no tracked text file was checked")


HEADER_SUFFIXES = (".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".ipp")


def sources(files):
    return [file for file in textFiles(files) if file.isSource()]


def headers(files):
    found = []
    for file in sources(files):
        name = file.path[: -len(".in")] if file.path.endswith(".in") else file.path
        if name.endswith(HEADER_SUFFIXES):
            found.append(file)
    return found


def checkLength(files, report):
    for file in sources(files):
        content = contentOf(file)
        count = content.count(b"\n") + (not content.endswith(b"\n") and content != b"")
        if count > LINE_LIMIT:
            report(f"{file.path}:{LINE_LIMIT + 1}: {count} lines, more than the {LINE_LIMIT} a source file may have")


@functools.cache
def lexedOf(file):
    return lexed(contentOf(file).decode("utf-8", "replace"))


def checkCaptures(files, report):
    for file in sources(files):
        for line in lexedOf(file).defaultCaptures:
            report(f"{file.path}:{line}: a lambda with a default capture; capture each name it uses, by copy or by reference")


def checkNamespaces(files, report):
    for file in headers(files):
        for directive in lexedOf(file).usingNamespaces:
            if not directive.inBody:
                report(f"{file.path}:{directive.line}: a using namespace directive in a header; a header brings no namespace into scope for its includers")


def tagsOf(files, report):
    tags = []
    for file in sources(files):
        for comment in lexedOf(file).comments:
            place = f"{file.path}:{comment.line}"
            clause = None if comment.block else clauseOf(comment.text)
            if comment.block:
                report(f"{place}: a block comment; the one comment allowed is a clause tag {TAG_FORM}")
            elif comment.lastLine != comment.line:
                report(f"{place}: a comment that a backslash continues on the next line")
            elif clause is None:
                report(f"{place}: a comment that is not a clause tag {TAG_FORM}")
            elif comment.afterCode:
                report(f"{place}: a clause tag after code; give it a line of its own")
            else:
                tags.append(Tag(file.path, comment.line, clause, file.isTest()))
    return tags


def checkComments(files, report):
    tagsOf(files, report)


def checkTags(files, report):
    checkClauses(tagsOf(files, lambda message: None), report)


def checkBrand(files, report):
    for file in files:
        for found in BRAND.finditer(file.path):
            if found.group() != "vehiqlabs":
                report(f"{file.path}: the path writes the brand as {found.group()}, not vehiqlabs")
    for file in textFiles(files):
        for number, line in enumerate(contentOf(file).decode("utf-8", "replace").split("\n"), 1):
            for found in BRAND.finditer(line):
                if found.group() != "vehiqlabs":
                    report(f"{file.path}:{number}: write the brand as vehiqlabs, not {found.group()}")


RULES = {"text": checkText, "length": checkLength, "comments": checkComments, "clauses": checkTags, "captures": checkCaptures, "namespaces": checkNamespaces, "brand": checkBrand}


def main(names):
    unknown = [name for name in names if name not in RULES]
    if unknown:
        print(f"unknown rule '{unknown[0]}': use {', '.join(RULES)} or none for all", file=sys.stderr)
        return 2
    try:
        files = trackedFiles()
    except ListError as error:
        print(error, file=sys.stderr)
        return 1
    failures = []
    for name in names or RULES:
        RULES[name](files, failures.append)
    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
