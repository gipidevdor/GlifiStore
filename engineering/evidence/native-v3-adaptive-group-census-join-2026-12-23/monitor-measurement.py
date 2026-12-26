#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Record concurrent native compilation and verification process absence during measurements."""
import datetime
from pathlib import Path
import subprocess
import sys
import time

sentinel = Path(sys.argv[1])
while sentinel.is_file():
    now = datetime.datetime.now(datetime.timezone.utc).isoformat()
    processes = subprocess.check_output(['ps','-axo','pid,ppid,%cpu,rss,command'], text=True).splitlines()
    current = [line.strip() for line in processes if any(pattern in line for pattern in
               ('/bin/clang-tidy ', '/usr/bin/clang++ ', '/usr/bin/c++ ', '/bin/clang++ ', '/bin/ninja ', 'ctest --test-dir ', '/glifistore_') )
               and 'monitor-measurement.py' not in line]
    print(now, '\n'.join(current) if current else '(no matching processes)', flush=True)
    time.sleep(2)
