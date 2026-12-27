import concurrent.futures
import os
import re
import subprocess
import sys

ROOTS = ("src", "apps", "tests")
CLANG_QUERY = os.environ.get("CLANG_QUERY", "clang-query")
BOUND = re.compile(r'^(?P<file>.+?)(?::(?P<line>[0-9]+):[0-9]+|\((?P<place>[0-9]+),[0-9]+\)): note: "root" binds here$', re.MULTILINE)
MESSAGE = "a class that is not final and declares no virtual or protected destructor; mark it final, or give a base one of those"


def posixRegex(text):
    return re.sub(r"([.^$*+?()\[\]{}|\\])", r"\\\1", text)


def matcher(root):
    separator = "[/\\\\]"
    files = f"^(({posixRegex(root)}){separator})?({'|'.join(ROOTS)}){separator}.*[.](hpp|cpp)$"
    return (
        "cxxRecordDecl(isDefinition(), unless(isFinal()), unless(isLambda()), unless(isImplicit()), unless(isUnion()), "
        "unless(isTemplateInstantiation()), unless(hasMethod(cxxDestructorDecl(anyOf(isVirtual(), isOverride(), isProtected())))), "
        f'isExpansionInFileMatching("{files}"))'
    )


def matches(database, source, query):
    done = subprocess.run([CLANG_QUERY, "-p", database, "-c", "set output diag", "-c", f"match {query}", source], capture_output=True, text=True)
    if done.returncode != 0:
        return None, f"{source}: clang-query fails: {done.stderr.strip().splitlines()[-1] if done.stderr.strip() else done.returncode}"
    return {(os.path.relpath(found["file"]).replace(os.sep, "/"), int(found["line"] or found["place"])) for found in BOUND.finditer(done.stdout)}, None


def main(database, sources):
    root = os.path.abspath(os.curdir)
    query = matcher(root)
    found, failures = set(), []
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for places, failure in pool.map(lambda source: matches(database, source, query), sources):
            found |= places or set()
            failures += [failure] if failure else []
    for path, line in sorted(found):
        failures.append(f"{path}:{line}: {MESSAGE}")
    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], [line for line in sys.stdin.read().split("\n") if line.endswith(".cpp")]))
