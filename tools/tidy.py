import concurrent.futures
import json
import os
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import finals


def analysed(database, source):
    done = subprocess.run(["clang-tidy", "--quiet", "-p", database, source], capture_output=True, text=True)
    findings = [line for line in (done.stdout + done.stderr).splitlines() if "warning:" in line or "error:" in line]
    return findings if findings or done.returncode == 0 else [f"{source}: clang-tidy fails with {done.returncode}"]


def main(database):
    with open(os.path.join(database, "compile_commands.json"), encoding="utf-8") as file:
        sources = sorted({entry["file"] for entry in json.load(file) if entry["file"].endswith(".cpp")})
    failures = []
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for findings in pool.map(lambda source: analysed(database, source), sources):
            failures += findings
    for failure in failures:
        print(failure, file=sys.stderr)
    return finals.main(database, [os.path.relpath(source) for source in sources]) or (1 if failures else 0)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
