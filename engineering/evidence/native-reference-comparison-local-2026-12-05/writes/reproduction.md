# Prepared insert, single-row changes and warm reopening

Build the four probes with a native Release build that includes the stock
comparison and exports its compiler commands. Use the same development
library as the stock comparison. The adapter joins the stock compile
options and the selected libraries with each probe source. Its build-argv
JSON files record the full invocations.

Use a new reproduction directory holding this campaign's keyed DELETE
source, runner and source checksum list. Set PROJECT to the repository
containing the published campaign revision, BUILD to the measured Release
build, SCRATCH to an existing empty directory on the test volume, and
OUTPUT to a new output directory. Recover the unchanged historical probe
sources and verify checksums before compiling.

~~~sh
historical=beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4
prior=engineering/evidence/native-reference-complete-local-2026-12-01
previous=engineering/evidence/native-reference-comparison-local-2026-12-02
git -C "$PROJECT" show "$historical:$prior/build-adapter.py" > build-adapter.py
for file in prepared-insert.cpp summarize-insert.py; do
    git -C "$PROJECT" show "$historical:$prior/prepared/$file" > "$file"
done
for file in extended.cpp variable-width.cpp; do
    git -C "$PROJECT" show "$historical:$previous/extended/$file" > "$file"
done
shasum -c SOURCE_SHA256SUMS
for probe in prepared-insert variable-width extended keyed-delete; do
    python3 build-adapter.py "$BUILD" "$probe.cpp" "$probe"
done
python3 run-writes.py "$SCRATCH" "$OUTPUT" \
    --configure-revision "$CONFIGURE_REVISION" --reference-version "$REFERENCE_VERSION"
~~~

The measured source archive has an independently recorded source identity.
The Release configuration records `unknown` when the archive lacks Git
metadata. The runner checks that recorded field without treating it as a
source revision. Select the corresponding binary identity from the
campaign manifest when reproducing the measurement.

The prepared INSERT probe and its checker are unchanged from the
2026-12-01 native comparison, and the TEXT update and batch-of-eight
probes match the 2026-12-02 sources. The keyed DELETE uses the stock
integer primary key table and seed values. It deletes key 1, checks the
affected count, and verifies all surviving keys and values in order before
close and after reopen. Fixture construction, result verification and
cleanup are outside the mutation timing.

The first write phase includes transaction begin and statement execution.
The reference COMMIT and TRUNCATE checkpoint are reported as separate
intervals. The combined interval adds the two measured phases, excluding
the check of the WAL extent between them. The GlifiStore commit already
includes WAL retirement. The file runner checks the reference synchronous
settings, WAL presence after the reference commit and empty final WAL.
The batch-of-eight file probe additionally records warm open plus the first
point query and checks their exact result. The memory cohort has no reopen
phase.

The prepared INSERT runner retains all six execution orderings twice at
each size. Each remaining cohort alternates engine order across nine
pairs. The raw per-process records retain native timing output, measured
phases, settings and the command. Peak RSS includes the process's fixture
setup, execution and verification. It observes the whole process under this
fixture. The reference verification streams returned rows, while GlifiStore
returns its owning query result. File sizes describe the recorded boundary.

The accepted benchmark results and their checksums remain available in the
[immutable writes archive](https://github.com/gipidevdor/GlifiStore/tree/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/writes).
