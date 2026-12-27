import bisect
import re
from dataclasses import dataclass

SPLICE = re.compile(r"\\[ \t\v\f]*\n")
RAW_PREFIXES = {"R", "u8R", "uR", "UR", "LR"}
HEADER_DIRECTIVES = {"include", "include_next", "import", "embed"}
HEADER_TESTS = {"__has_include", "__has_include_next", "__has_embed"}
RAW_DELIMITER = re.compile(r"[^ ()\\\t\v\f\n]{0,16}\(")


@dataclass(frozen=True)
class Comment:
    block: bool
    line: int
    lastLine: int
    text: str
    afterCode: bool


class Source:
    def __init__(self, text):
        self.physical = text
        characters, self.lines, self.offsets = [], [], []
        line, start = 1, 0
        for splice in [*SPLICE.finditer(text), None]:
            end = splice.start() if splice else len(text)
            for offset in range(start, end):
                characters.append(text[offset])
                self.lines.append(line)
                self.offsets.append(offset)
                line += text[offset] == "\n"
            if splice:
                line += 1
                start = splice.end()
        self.text = "".join(characters)
        self.lines.append(line)
        self.offsets.append(len(text))

    def logicalAt(self, offset):
        return bisect.bisect_left(self.offsets, offset)


def isWordCharacter(character):
    return character.isalnum() or character == "_" or (character != "" and not character.isascii())


class Lexer:
    def __init__(self, text):
        self.source = Source(text)
        self.text = self.source.text
        self.at = 0
        self.codeLines = set()
        self.found = []
        self.tokens = []
        self.lineStart = True
        self.hash = False
        self.headerNext = None

    def peek(self, distance=0):
        index = self.at + distance
        return self.text[index] if index < len(self.text) else ""

    def comments(self):
        while self.at < len(self.text):
            self.token()
        return self.found

    def token(self):
        character, start = self.peek(), self.at
        if character == "\n":
            self.at += 1
            self.lineStart, self.hash, self.headerNext = True, False, None
            return
        if character.isspace():
            self.at += 1
            return
        if character == "/" and self.peek(1) in ("/", "*"):
            self.comment(self.peek(1) == "*")
            return
        expected, self.headerNext = self.headerNext, None
        hashed, self.hash = self.hash, False
        if character == "<" and expected == "<":
            self.headerName()
        elif character == "(" and expected == "(":
            self.at += 1
            self.headerNext = "<"
        elif character in "\"'":
            self.quoted(character)
        elif isWordCharacter(character) and not character.isdigit():
            self.word(hashed)
        elif character.isdigit() or (character == "." and self.peek(1).isdigit()):
            self.number()
        else:
            self.at += 1
            self.hash = character == "#" and self.lineStart
        self.tokens.append((self.text[start : self.at], self.source.lines[start]))
        self.codeLines.update(self.source.lines[start : self.at])
        self.lineStart = False

    def comment(self, block):
        start = self.at
        end = self.text.find("*/" if block else "\n", start + 2)
        self.at = len(self.text) if end < 0 else end + (2 if block else 0)
        body = self.text[start + 2 : len(self.text) if end < 0 else end]
        line = self.source.lines[start]
        self.found.append(Comment(block, line, self.source.lines[self.at - 1], body, line in self.codeLines))

    def quoted(self, quote):
        self.at += 1
        while self.at < len(self.text) and self.peek() not in (quote, "\n"):
            self.at += 2 if self.peek() == "\\" else 1
        if self.peek() == quote:
            self.at += 1

    def headerName(self):
        while self.at < len(self.text) and self.peek() != "\n":
            self.at += 1
            if self.text[self.at - 1] == ">":
                return

    def word(self, hashed):
        start = self.at
        while isWordCharacter(self.peek()):
            self.at += 1
        word = self.text[start : self.at]
        if word in RAW_PREFIXES and self.peek() == '"' and self.raw():
            return
        if hashed and word in HEADER_DIRECTIVES:
            self.headerNext = "<"
        elif word in HEADER_TESTS:
            self.headerNext = "("

    def raw(self):
        physical = self.source.physical
        opening = self.source.offsets[self.at] + 1
        delimiter = RAW_DELIMITER.match(physical, opening)
        if delimiter is None:
            return False
        closing = ")" + physical[opening : delimiter.end() - 1] + '"'
        end = physical.find(closing, delimiter.end())
        self.at = len(self.text) if end < 0 else self.source.logicalAt(end + len(closing))
        return True

    def number(self):
        self.at += 1
        while self.at < len(self.text):
            character = self.peek()
            if character in "+-" and self.text[self.at - 1] in "eEpP":
                self.at += 1
            elif character == "'" and isWordCharacter(self.peek(1)):
                self.at += 2
            elif isWordCharacter(character) or character == ".":
                self.at += 1
            else:
                return


@dataclass(frozen=True)
class Directive:
    line: int
    inBody: bool


@dataclass(frozen=True)
class Lexed:
    comments: list
    defaultCaptures: list
    usingNamespaces: list
    calls: dict


def defaultCapturesIn(tokens):
    return [line for index, (token, line) in enumerate(tokens[:-2]) if token == "[" and tokens[index + 1][0] in ("&", "=") and tokens[index + 2][0] in ("]", ",")]


def usingNamespacesIn(tokens):
    found = []
    braces = []
    pendingNamespace = False
    previous = ""
    for index, (lexeme, line) in enumerate(tokens):
        if lexeme == "using" and index + 1 < len(tokens) and tokens[index + 1][0] == "namespace":
            found.append(Directive(line, any(not isNamespace for isNamespace in braces)))
        if lexeme == "{":
            braces.append(pendingNamespace)
            pendingNamespace = False
        elif lexeme == "}":
            if braces:
                braces.pop()
            pendingNamespace = False
        elif lexeme == "namespace":
            pendingNamespace = previous != "using"
        elif lexeme in (";", "(", "="):
            pendingNamespace = False
        previous = lexeme
    return found


def lexed(text):
    lexer = Lexer(text)
    found = lexer.comments()
    calls = {}
    for (token, line), (following, _) in zip(lexer.tokens, lexer.tokens[1:]):
        if following == "(":
            calls.setdefault(token, line)
    return Lexed(found, defaultCapturesIn(lexer.tokens), usingNamespacesIn(lexer.tokens), calls)
