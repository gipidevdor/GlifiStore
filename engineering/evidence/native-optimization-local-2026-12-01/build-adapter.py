import argparse
import json
import shlex
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("build", type=Path)
parser.add_argument("source", type=Path)
parser.add_argument("binary", type=Path)
parser.add_argument("--archives", type=Path)
options = parser.parse_args()
build, source, binary = [value.resolve() for value in (options.build, options.source, options.binary)]
compile_database = json.loads((build / "compile_commands.json").read_text())
comparator = next(entry for entry in compile_database if entry["file"].endswith("/benchmarks/sqlite_comparison.cpp"))
command = shlex.split(comparator["command"])
assert command[-2] == "-c" and Path(command[-1]) == Path(comparator["file"])
out = command.index("-o")
flags = command[:out] + command[out + 2:-2]
archives = options.archives.resolve() if options.archives else build
libraries = [archives / f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation")]
library = next(line.rpartition("=")[2] for line in (build / "CMakeCache.txt").read_text().splitlines()
               if line.startswith("SQLite3_LIBRARY:FILEPATH="))
argv = [*flags, "-I", str(Path(comparator["file"]).parent), str(source),
        *(str(path) for path in libraries), library, "-o", str(binary)]
binary.with_suffix(".build-argv.json").write_text(json.dumps(argv, indent=2) + "\n")
subprocess.run(argv, check=True, cwd=comparator["directory"])
