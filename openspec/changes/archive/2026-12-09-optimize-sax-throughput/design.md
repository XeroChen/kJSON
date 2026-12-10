# SAX parser design

## Context

`src/kjson.rl` owns the grammar and generates `src/kjson.c`. Today `kjson_parse` treats the end of its buffer as EOF, keeps token starts as input pointers, and computes offsets relative to that buffer. The parser checks depth. The string limit, syntax-mode switch and error callback exist in the public header but need behavior behind them. The earlier `-G2` prototype measured permissive, whole-document parsing. The first fully validating incremental implementation will establish the streaming baseline. [Proposal](proposal.md)

## Goals / Non-Goals

Use one lexical and structural parser for the complete-document API, incremental input and every scanner backend. Preserve the API and ABI of `include/kjson.h` at `582763a`. This covers its four exports, C linkage, opaque handle, struct layouts, callback signatures and existing status enum. New parser state fits inside the opaque handle. Keep whole-document callbacks synchronous and preserve their raw spans. YAJL belongs to the benchmark build. [SAX contract](specs/sax-parsing/spec.md) · [Incremental contract](specs/incremental-parsing/spec.md)

## Decisions

### 1. Simplify dispatch before optimizing individual tokens

Give `/` at an array element boundary to the comment or syntax-error rule. Once a value is expected, dispatch on its opening byte. The earlier change reduced the generated DFA from 727 states to 103 before adding validation. Generate and compare `-T1` and `-G2` from identical grammar revisions. Use `-G2` as the performance candidate and retain the compact table build for footprint measurements. Keep source changes in `.rl` and regenerate the distributed C.

Choose the syntax mode from the parser configuration. Strict mode validates number syntax, exact literals, string escapes, UTF-8 and structural separators. Validate number spelling directly on the bytes, which also supports values outside machine integer or floating-point range. JSON5 adds comments, identifier keys, quoted line continuations, its whitespace and number syntax. Its tolerant bare-value path preserves existing inputs such as `Inf`. Keep Unicode identifier classification portable with read-only character tables. A single permissive delimiter scan cannot distinguish a valid strict number from `01`.

### 2. Scan ordinary string bytes in blocks

Share one bounded scanner between quoted keys and values. It receives the active quote and the remaining span. Its portable C path skips runs of ordinary ASCII and returns at the first quote, backslash, control byte, high-bit byte, or span end. Use the scalar grammar at that position to handle escapes, UTF-8, and mode-specific syntax. Resume block scanning once the special sequence is complete. Compare a simple byte loop with a word-at-a-time implementation using bounded loads and a scalar tail. Limit the span at the remaining raw-byte budget so a length error identifies the first excess payload byte, while permitting the closing quote exactly at the limit.

Measure short keys, long values, sparse escapes and dense escapes separately before choosing the crossover length. An optional SIMD scanner can implement the same interface on x86 or ARM if it improves on portable C on that target. Select it once per parser from compiled and available CPU capabilities. Keep validation and event emission shared. An independent SIMD grammar would duplicate escape and limit handling.

### 3. Give EOF an explicit API operation

Install `kjson_stream.h` alongside `kjson.h`. The new header includes the original header, uses C linkage for C++ consumers, and declares three additional library symbols: `kjson_begin(parser, handlers, user_data)`, `kjson_feed(parser, data, length)`, and `kjson_finish(parser)`. Each returns an `int` carrying an existing `kjson_status_t` value for a parse result or the streaming-only constant described below. Begin snapshots the handler table and borrows the context through finish, failure or reset.

Keep `kjson_parse` as the complete-document entry point. Both interfaces call the same consumer with an explicit final-input flag. The one-shot call supplies its buffer as final, which lets a root number ending at EOF borrow the original bytes.

| Parser state | Operation | Result |
| --- | --- | --- |
| Ready after create or reset | Begin or one-shot parse | Start a document at offset zero |
| Active | Feed | Consume available bytes, deliver determined events, retain partial state |
| Active | Finish | Deliver any pending valid scalar, check root completion, return success or the first error |
| Finished | Finish | Return `KJSON_OK` again |
| Failed | Feed or finish | Return the first document error |
| Any live state | Reset | Discard document state and handler binding, preserve configuration |

Define `KJSON_STREAM_INVALID_STATE = -1` in `kjson_stream.h` for an operation outside its lifecycle, such as feed before begin or after success. Existing parse status values are nonnegative. Keep the current document state on such API misuse. Only document failures trigger `on_error`. Declare independent parsers safe for concurrent use, with state and callback bindings private to each parser.

### 4. Borrow complete spans and retain unfinished tokens

Track absolute bytes consumed plus local indexes into the current feed. Keep lexical continuation state for escapes, UTF-8, literals, numbers, identifiers and comments. On a non-final boundary, discard processed input and copy only the pending raw payload needed for a subscribed key or value callback. A complete number whose delimiter arrives in the next feed needs this treatment too. Append fragments to parser-owned scratch with amortized growth and emit a single contiguous span. When the callback is absent, maintain validation state and byte counts alone. Document offsets advance by consumed input bytes regardless of the backing buffer.

Set the effective string limit to zero for `kjson_parser_create(NULL)`, retaining its current unlimited behavior and the default depth of 32. Copy an explicitly supplied config as given. A zero string limit disables this check, and positive limits count raw payload bytes for quoted strings and all keys. Reset retains that choice for either entry point. `max_depth = 0` retains its separate scalar-only meaning. Check depth before container entry and check length as bytes arrive. Handle allocation and size arithmetic failures before advancing a pointer or issuing a token callback. Return `KJSON_ERROR_MEMORY` for allocation failure. On document failure, store status and absolute offset, invoke a registered `on_error` once with a human-readable reason and byte position, and preserve already delivered events. Format diagnostics on the error path. Reset releases spill storage and clears lengths, offsets, lexical state, and the recorded error.

## Verification and performance measurements

### Streaming benchmark matrix

The primary measure is end-to-end SAX throughput as input arrives over multiple feeds. Use the existing five standard JSON fixtures and the following chunk schedules on the reference Xeon D-2146NT. The small record gets a shorter fixed schedule so it exercises multiple feeds. For the arrays, the 64-byte schedule repeatedly splits 512-byte values, while the larger schedules expose the cost of scanning longer contiguous spans.

| Workload | Fixed chunk lengths | Variable chunk lengths |
| --- | --- | --- |
| 54-byte record | 16 B | Repeat 7, 31, 5, 113, 509, 4093 B |
| Mixed records, numbers, plain strings, escaped strings (one result each) | 64 B, 1 KiB, 16 KiB | Same repeating sequence |

Restart each schedule at the beginning of each document and shorten the last chunk to the remaining input. Precompute chunk boundaries outside the timed region. Keep one parser per document across all feeds. Time creation and setup, every feed and its SAX callbacks, explicit finalization, and destruction. Use `kjson_begin`, `kjson_feed`, and `kjson_finish` for kJSON, and repeated `yajl_parse` calls followed by `yajl_complete_parse` for YAJL. Select strict JSON in kJSON and keep YAJL's validation enabled. Feed identical byte ranges to both and count the same boundary, key and value events, using YAJL's raw-number callback. Check counts and successful completion. Before timing, verify on a multi-chunk array that each parser delivers completed elements while subsequent chunks are still pending.

For each workload and schedule, warm both parsers and alternate their order over eight measured rounds of at least 8 MiB per parser. Divide kJSON's median MiB/s by YAJL's median MiB/s for that pair. Repeat the complete benchmark in a fresh process on the same pinned CPU with the same inputs and build settings. **Streaming outperformance requires an unrounded ratio greater than 1.0 for every pair in both runs.** Publish both libraries' medians and both runs' ratios for every pair, and identify any shortfall. Label the escaped-string case because YAJL decodes escapes and kJSON delivers raw bytes.

### Correctness and supporting measurements

- Build and run a one-shot client against the baseline shared library at `582763a`. Run that binary against the candidate library without recompiling or relinking and verify which library was loaded. Also rebuild the same source against the candidate installation and run it. Check exports, public type sizes, alignments, field offsets and enum values against the baseline on the same ABI. Exercise callbacks, reset, and a default string longer than 1024 bytes. Compile a separate client using the installed streaming header.
- Run the existing suites plus strict JSON, JSON5 and tolerant fixtures with expected event sequences, raw bytes, lengths, container offsets, status, and diagnostic location. Include duplicate keys, empty spans, multi-byte identifiers, malformed and incomplete input, exact depth and string limits, and reset following each type of failure. Exercise the CLI through stdin and file input.
- For representative valid and invalid fixtures, run every two-chunk split and a one-byte-at-a-time feed. Overwrite or release the previous buffer after each feed. Compare the trace with both the expected fixture and the one-shot result. Verify input-pointer identity inside callbacks for borrowed spans. Cover unaligned input, lengths around scanner block boundaries, and multiple parser instances. Run the same fixtures on portable and accelerated builds.
- Keep the existing whole-document workload results and kJSON reset/reuse timings as separate diagnostic baselines. Compare the fully validating incremental parser across grammar backends and scanner builds on the same streaming matrix. Use short-feed results to investigate per-feed overhead, and vary string length and escape density independently to distinguish scanning cost from the cost of retaining split tokens.
- Record CPU, compiler, flags, library versions, code and read-only data sizes, and peak parser-owned memory including stack and scratch, with allocation instrumentation outside timed runs.

## Risks / Trade-offs

- **Compatibility when settings take effect.** A caller-supplied config with `allow_json5 = 0` selects strict JSON, including a zero-initialized config. Enforcing an explicitly positive string-length limit can reject documents accepted by earlier builds. Document both settings and exercise defaults separately. The CLI and other null-config callers retain unlimited string length and the default tolerant mode.
- **Memory for a split scalar.** A caller requesting a single contiguous raw span for a long number can require scratch proportional to that token. Measure that case separately from strings covered by the byte limit. Incremental consumption of comments and whitespace needs only lexical state.
- **Speed and code footprint vary by CPU.** Direct dispatch can increase instruction size. Wide scans can add overhead to short strings. Keep the portable implementation available, record results per target, and select accelerated paths using measured crossovers.

## Migration plan

Land the observable-behavior fixtures and introduce the shared final-input consumer and additive incremental symbols. Run the streaming matrix with the validating scalar parser before tuning, then compare grammar, backend and scanner changes against that baseline and YAJL. Preserve a scalar scanner and a table-generated build so either performance optimization can be reverted while retaining the new parsing contracts. Update the public API documentation and publish the per-workload, per-schedule results with the implementation.
