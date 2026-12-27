import os
import re
import subprocess
from dataclasses import dataclass

SOURCE_SUFFIXES = (".c", ".h", ".cc", ".cpp", ".cxx", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".ipp")
TESTS = "tests"


class ListError(Exception):
    pass


@dataclass(frozen=True)
class Tracked:
    path: str
    declaredBinary: bool
    guessedBinary: bool

    def isSource(self):
        name = self.path[: -len(".in")] if self.path.endswith(".in") else self.path
        return name.endswith(SOURCE_SUFFIXES) and not self.path.startswith("external/")

    def isTest(self):
        return self.path.split("/")[0] == TESTS


def listing():
    named = os.environ.get("PROJECT_FILES", "")
    if named:
        if not os.path.isfile(named) or os.path.getsize(named) == 0:
            raise ListError(f"PROJECT_FILES={named} is not a file with the list of tracked files")
        with open(named, "rb") as file:
            return file.read()
    try:
        return subprocess.run(["git", "ls-files", "-z", "--eol"], capture_output=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        raise ListError("no list of tracked files: run in a git checkout, or set PROJECT_FILES") from None


def attribute(info, name):
    return re.search(rf"(?:^|\s){re.escape(name)}(?:\s|$)", info) is not None


def trackedFiles():
    files = []
    for entry in listing().split(b"\0"):
        info, separator, path = entry.partition(b"\t")
        if not separator:
            continue
        name = os.fsdecode(path)
        if not os.path.isfile(name) or os.path.islink(name):
            continue
        text = info.decode("ascii", "replace")
        files.append(Tracked(name, attribute(text, "attr/-text"), attribute(text, "i/-text")))
    return files


def textFiles(files):
    return [file for file in files if not file.declaredBinary]


def contentOf(file):
    with open(file.path, "rb") as opened:
        return opened.read()
