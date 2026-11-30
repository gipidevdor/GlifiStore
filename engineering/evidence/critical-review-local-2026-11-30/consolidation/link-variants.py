import json
from pathlib import Path
import shlex
import subprocess
import sys

scratch = Path(sys.argv[1]).resolve()
build = scratch / 'build'
commands = json.loads((build / 'compile_commands.json').read_text())
source = scratch / 'reference/src/core/database.cpp'
command = next(entry for entry in commands if Path(entry['file']).resolve() == source)
args = shlex.split(command['command'])
output = scratch / 'selected/database.cpp.o'
args[args.index('-o') + 1] = str(output)
args[args.index(command['file'])] = str(scratch / 'selected/database.cpp')
subprocess.run(args, cwd=command['directory'], check=True)
compiler = args[0]
sdk = args[args.index('-isysroot') + 1] if '-isysroot' in args else None
platform_flags = ['-isysroot', sdk] if sdk else []
common_archive = [str(build / f'libglifistore_{member}.a') for member in ('engine', 'storage', 'grammar', 'foundation')]
for route, extra in [('reference', []), ('selected', [str(output)])]:
    subprocess.run([compiler, '-std=c++23', '-O3', '-DNDEBUG', *platform_flags,
                    '-I', str(scratch / 'reference/include'), str(scratch / 'probe.cpp'),
                    *extra, *common_archive, '-o', str(scratch / f'probe-{route}')], check=True)
