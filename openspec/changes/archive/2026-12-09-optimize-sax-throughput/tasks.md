# SAX streaming implementation tasks

## 1. Establish compatibility fixtures

- [x] 1.1 Build a shared library and one-shot C client at baseline `582763a`. Exercise all four API functions, callbacks with caller-owned context, container offsets, raw token spans and reset. Save the executable and its expected trace for the replacement-library test.
- [x] 1.2 Add a build-and-run check for the README callback example using only the installed `kjson.h`. Verify that it prints `1` and `true` on separate lines. Record the baseline public symbols, enum values, type sizes, alignments and field offsets for ABI comparison on the same target.
- [x] 1.3 Add one-shot regression fixtures for 1025-byte keys and quoted values with a null config and with an explicit zero string limit. Verify success before and after reset, and retain the existing depth-limit and tolerant-input tests.

## 2. Implement the shared validating parser

- [x] 2.1 Distinguish non-final input from EOF internally and retain the final-buffer path for `kjson_parse`. Verify raw pointer identity for contiguous keys and values, including a root number ending at EOF, plus existing event order and CLI results.
- [x] 2.2 Honor strict JSON selection and implement the JSON5 and tolerant cases in the [SAX spec](specs/sax-parsing/spec.md). Check accepted and rejected inputs against conformance fixtures in each mode. Verify raw spelling for valid escapes, Unicode keys, numbers and existing tolerant literals.
- [x] 2.3 Enforce explicitly positive raw-byte string limits and nesting depth at the first excess byte. Verify exact-limit success, limit-specific errors and one diagnostic with the expected offset, including EOF. Document null-config defaults, explicit zero and positive string limits, and strict mode selection.

## 3. Expose and verify opt-in streaming

- [x] 3.1 Install `kjson_stream.h` with begin, feed, finish and the streaming-only lifecycle result. Implement the [document lifecycle](specs/incremental-parsing/spec.md) and compile separate C and C++ clients against the installed headers. Verify empty feeds, repeated finish, misuse, failure and reset.
- [x] 3.2 Carry lexical state and absolute offsets across feeds. Borrow complete spans and retain pending bytes required by registered callbacks. Overwrite each prior input buffer and check the expected trace at every two-chunk split and with one-byte feeds, including a number whose delimiter arrives in the next buffer.
- [x] 3.3 Exercise split UTF-8, escapes, comments, keys and limits, reset after a partial token, and concurrent independent parsers. Compare each run with the expected events and one-shot result. Add and run a streaming usage example showing buffer ownership and finalization.
- [x] 3.4 Check the candidate exports and public type layouts against the baseline. Run the original linked executable with the candidate shared library, verify which library loaded, and compare its trace. Also rebuild the original source against the candidate install and run it.

## 4. Measure the streaming baseline

- [x] 4.1 Extend the optional YAJL benchmark to drive both streaming APIs in strict mode over the same precomputed chunks. Time fresh parser setup, every feed, equivalent SAX callbacks, finalization and destruction. Verify final status and event counts for both libraries, and observe completed elements before the last feed in a multi-chunk array.
- [x] 4.2 Implement the 18 pairs in the [streaming benchmark matrix](design.md#streaming-benchmark-matrix). Verify both short-record schedules and all four array schedules, including the repeating variable lengths and truncated final chunk. Document how to run the matrix and reproduce each row.
- [x] 4.3 Record a validating scalar baseline on the reference Xeon D-2146NT. Warm both libraries and alternate their order over eight measured rounds of at least 8 MiB per library per pair. Report median MiB/s and kJSON/YAJL ratios for each pair. Label whole-document and reset/reuse measurements separately.

## 5. Optimize against measured streaming costs

- [x] 5.1 Resolve the array-comment ambiguity and regenerate C from Ragel. Check comments around empty arrays and trailing commas. Compare `-T1` and `-G2` with the same grammar and record per-pair throughput and binary footprint.
- [x] 5.2 Measure feed overhead and copies of split tokens on the short and variable chunk schedules. Optimize the dominant cost, rerun ownership and event-trace tests, and record the before/after ratios. Measure peak parser memory outside the timed runs as document size grows with depth and token size held fixed.
- [x] 5.3 Compare bounded portable string scanning with the scalar loop across string lengths and escape densities. Verify unaligned inputs, chunk tails, both quote styles and exact string limits. Evaluate architecture-specific acceleration where measurements justify it, and record behavior, footprint and throughput on each target evaluated.

## 6. Verify the release candidate

- [x] 6.1 Run the full parser and compatibility suites with the selected backend and portable fallback. Check library-only runtime dependencies, installed headers, stdin and file CLI paths, and record the platforms and compilers exercised.
- [x] 6.2 Run the full chunked matrix twice in separate processes pinned to the same reference CPU with identical builds and inputs. Publish both libraries' medians and each unrounded ratio with CPU, compiler, flags, versions and chunk schedules. Document YAJL's decoded escape representation and kJSON's raw spans. Claim streaming outperformance only when **all 18 ratios exceed 1.0 in each run**. For any miss, report the pair and measured gap and use it to guide the next optimization.
