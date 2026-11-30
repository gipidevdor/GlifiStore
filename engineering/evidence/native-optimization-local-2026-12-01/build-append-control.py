"""Recompile just the executor with the native INSERT admission disabled."""

import json
from pathlib import Path
import shlex
import subprocess
import sys

build, scratch = [Path(argument).resolve() for argument in sys.argv[1:]]
commands = json.loads((build / "compile_commands.json").read_text())
executor = next(item for item in commands if item["file"].endswith("/src/execution/executor.cpp"))
code = Path(executor["file"]).read_text()
guard = "    if (!keyed && table.delta.stores_bigints()) {\n        if (auto cells = prepare_bigint_append("
assert code.count(guard) == 1
scratch.mkdir(exist_ok=True)
source = scratch / "executor-control.cpp"
object_file = scratch / "executor-control.o"
source.write_text(code.replace(guard, guard.replace("if (!keyed", "if (false && !keyed"), 1))
argv = shlex.split(executor["command"])
assert argv[-2] == "-c"
index = argv.index("-o")
argv[index + 1] = str(object_file)
argv[-1] = str(source)
# Preserve includes relative to the original translation unit.
argv[1:1] = ["-iquote", str(Path(executor["file"]).parent)]
subprocess.run(argv, cwd=executor["directory"], check=True)
commands_file = subprocess.check_output(["ninja", "-C", str(build), "-t", "commands",
                                         "glifistore_sqlite_comparison"], text=True).splitlines()
link = shlex.split(commands_file[-1])[2:-2]
assert link[0].endswith("c++") and link[link.index("-o") + 1] == "glifistore_sqlite_comparison"
index = link.index("-o")
link[index + 1] = str(scratch / "append-control")
link.insert(index, str(object_file))
subprocess.run(link, cwd=build, check=True)
(scratch / "control-build-argv.json").write_text(json.dumps({"compile": argv, "link": link}, indent=2) + "\n")
