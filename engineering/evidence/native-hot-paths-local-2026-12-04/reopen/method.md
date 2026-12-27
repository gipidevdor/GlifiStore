# Private decoder append control

The control compares the original catalog codec from revision `6a86416`
with the same translation unit compiled against the candidate delta directory
header. Both executables link the same production Release static libraries.
The selected codec object is linked before the archive in both builds.
The candidate overlay changes only how the private aligned decoder attaches
new block owners. The outer snapshot admission, recovery and payload check
use identical code. The exact compiler and link invocations are retained
in [build-argv.json](build-argv.json).

The probe seeds each of three files once. The short control contains 24
keyed BIGINT rows. The large files contain 100,000 rows, one native unkeyed
BIGINT delta and one ordered keyed BIGINT delta. Both executables verify
every typed SQL row in each file before measuring. The seed source, query
and settings are identical.

In the codec interval only the owning catalog decode is timed.
Before these samples every decoded cell and the canonical re-encoding
are checked. The short codec case has 81 iterations per process and the
other cases have 21. In the file interval the public database open is
timed with one participant and a warm OS cache. File creation and SQL
verification are outside that interval. Database and catalog destruction
are outside both clocks. Process RSS is the Darwin high-water mark for
one fresh executable, including its out-of-clock activities. Those
activities differ between the file and codec populations.

Each population has nine serial process pairs with alternating before/after
order. The process median summarizes repeated opens on the same fixture.
The reported medians and paired ratios describe this native host and these
bounded fixtures. The result retains original ordering and decoding
contracts; every byte of the input still goes through snapshot and catalog
validation.

## Reproduction

Build the original revision in a separate native Release tree with exported
compiler commands. Build `decoder-sample.cpp` once with its original codec
object, and once with the replacement codec object compiled from the original
source using an include overlay containing only the candidate
`core/delta_rows.hpp`. The two executable names are `before` and `after`.
The argument manifest records the original absolute paths.
Create a scratch directory with a `fixtures` child directory, then run each
fixture seed once and measure the paired populations.

```sh
for shape in small native keyed; do
    "$WORK/before" seed "$WORK/fixtures/$shape.gsdb" "$shape"
done
python3 run-reopen.py "$WORK"
```
