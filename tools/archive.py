import os
import sys
import zipfile

EARLIEST_MOMENT = (1980, 1, 1, 0, 0, 0)
MS_DOS = 0
FILE_ATTRIBUTE_ARCHIVE = 0x20


def entryOf(name):
    entry = zipfile.ZipInfo(name, EARLIEST_MOMENT)
    entry.compress_type = zipfile.ZIP_STORED
    entry.create_system = MS_DOS
    entry.external_attr = FILE_ATTRIBUTE_ARCHIVE
    return entry


def main(arguments):
    if len(arguments) < 2:
        print("name the archive and the files it holds, in their order: archive.py <archive> <file>...", file=sys.stderr)
        return 2
    archive, paths = arguments[0], arguments[1:]
    names = [os.path.basename(path) for path in paths]
    if len(set(name.casefold() for name in names)) != len(names):
        print(f"two files of the archive have the same name: {', '.join(names)}", file=sys.stderr)
        return 2
    with zipfile.ZipFile(archive, "w") as written:
        for path, name in zip(paths, names):
            with open(path, "rb") as file:
                written.writestr(entryOf(name), file.read())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
