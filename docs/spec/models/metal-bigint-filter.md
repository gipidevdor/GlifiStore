# Experimental Metal BIGINT filter

- Status: implemented for the opt-in native experiment with bounded Apple M4 equivalence checks
- Requirements: GFS-MACOS-KERNELS-001, GFS-PLATFORM-001, GFS-OPT-001, GFS-CPP-POLICY-001
- Authorities: [platform boundary](platform-boundary.md), [ADR 0029](../../adr/0029-apple-only-product.md)

The kernel counts as a native experiment for a possible column scan. Its input
is an already packed sequence of signed 64-bit values, a signed comparison
threshold and optionally one validity byte per row. It produces one selection
byte per row. No output is installed in a database, and the experimental build
target is separate from normal SQL execution and persistence. The engine's
current tagged `Value` columns would require explicit packing or a typed
representation before an end-to-end SQL comparison is meaningful.

Use `M=(Q,D,Σ,→,Q0,Inv,Out)` from the
[operational model](../operational-model-v1.md). `Q0={scalar,opening}` and
`Q={scalar,opening,ready,staged,submitted,completed,destroyed}`. `D` contains the
owner's optional native context, its capacity, the current borrowed spans and
the command's state. `Modes={scalar,metal}` records the path used per call.
`Σ` contains construction, opening, filtering, native preparation and command
outcomes, movement and destruction. An initially scalar owner has no resources.
Opening takes a capacity from 1 through 100,000 rows. A ready owner has exactly
one command queue, pipeline and three reusable shared buffers per context.
`Out` contains the startup owner or checked startup error, and the completed
mask and backend used or checked argument error for a batch.

| Transition | Guard, action and outcome |
| --- | --- |
| opening → ready | Check capacity, acquire the default Metal device with unified memory on macOS 11 or later, compile the built-in Metal Shading Language 2.3 shader, create its compute pipeline and queue, and prepare bounded staging buffers. Transfer the owner to the caller only after complete preparation. |
| opening → destroyed | Reject invalid capacity, unsupported device, failed pipeline setup or unavailable resources with a checked error. Release resources already acquired. Failure to allocate the C++ owner returns `limit` with optional diagnostic text. The caller can use a scalar owner. |
| scalar / ready → same | An invalid batch exceeds the global row bound or has an input/output extent mismatch. Return a checked argument error before writing the selection. |
| scalar / ready → same | An empty batch, scalar mode or a batch larger than the owner's GPU capacity uses the scalar reference for the whole batch. Report scalar; a capacity miss leaves the GPU reusable. |
| ready → staged → submitted | Otherwise copy the immutable input into private shared buffers and encode one bounded command on the owner's queue. Commit once. GPU threads with indices outside the logical batch do not access it. |
| submitted → completed → ready | Wait for command completion, confirm successful status and copy exactly the logical output span to the caller. Report Metal. |
| staged / submitted → scalar | If command or encoder creation fails, or completion returns an error, release the native context after it is idle and evaluate the entire batch with the scalar reference. Report scalar. No partial GPU output reaches the caller and this owner makes no further GPU attempts. |
| scalar / ready → scalar / ready | Move the entire context to the destination owner while idle. The source becomes scalar. Move assignment also releases any idle context it replaces. |
| scalar / ready → destroyed | Release owned resources while idle. |

For every admitted row `i`, the logical result is `1` precisely when
`(validity.empty() || validity[i] != 0) && values[i] > threshold`. It is `0`
otherwise. There is no signed arithmetic or floating-point conversion. All
output bytes have their original row positions. Buffer offsets are zero, and
the rounded threadgroup span is guarded inside the shader. Native staging is at
most 1,000,000 requested buffer bytes per owner, plus driver objects and command
resources. No borrowed input or output pointer is passed to the GPU. Shared
buffers contain copies of input and GPU-private output until a successful wait.
The host uses C++23 and confines the typed Objective-C++/ARC bridge and Metal
shading language to the optional macOS platform target.

Callers keep spans live for the duration of the synchronous call, disjoint
the output from all inputs and serialize calls, moves and destruction on an
owner. Multiple owners have independent buffers. The host does not consume the
output until successful GPU completion, or after a full scalar evaluation. Each
batch attempts at most one native submission. Progress depends on return from
the Metal wait and the driver. There is no timing guarantee, cancellation or
asynchronous request lifetime.

Refinement obligations include exact masks around `INT64_MIN`, `INT64_MAX` and
the strict threshold, all-valid and per-row validity cases, empty inputs,
threadgroup tails, repeated invocations, checked extents and whole-batch scalar
fallback. A native equivalence test must require an actual GPU path on a suitable
device. Cold preparation and warm end-to-end dispatch costs are separate. Warm
measurement includes host/native copies, submission and synchronous completion.
Default SQL dispatch requires an engine-shaped workload including any packing,
comparisons against the best CPU path and retained native evidence.

The [platform adapter](../../../src/platform/metal_bigint_filter.mm) and
[native test](../../../tests/metal_bigint_filter_tests.cpp) implement and
exercise this contract. The fallback test uses capacity admission. Native driver
failures and cancellation are outside the exercised cases. For the 64-bit
shader buffer representation and command completion boundary, see
[Metal Shading Language §2.8](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf)
and [Metal command buffers](https://developer.apple.com/documentation/metal/mtlcommandbuffer).
