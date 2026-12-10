# Proposal

## Why

kJSON should outperform YAJL when a caller feeds a document in chunks and consumes SAX events as they become available. The earlier `-G2` prototype led on four of five whole-document workloads on the reference Xeon D-2146NT, but chunked throughput remains unmeasured.

## What Changes

- **Primary success criterion.** On the reference host, the ratio of kJSON to YAJL median throughput must be **strictly greater than 1.0** for every representative standard JSON workload and chunk pattern in the [streaming benchmark matrix](design.md#streaming-benchmark-matrix), in each of two independent runs. Publish every ratio and identify any workload or pattern that misses the target.
- Use the chunked measurements to prioritize grammar dispatch, per-feed overhead, copying of split tokens, and block scanning of quoted strings. Keep a portable C path and measure any architecture-specific acceleration against it.
- Preserve the source and binary interface of `kjson.h`, including the four exported functions, public type layouts, status values, and callback signatures. Keep the existing complete-document call and reset semantics. Offer incremental parsing through a separate, opt-in `kjson_stream.h`. Both entry points preserve callback order, container offsets and raw token bytes. Borrow contiguous spans and retain pending token bytes across independently owned input chunks.
- Make the README's compatibility promises observable. Exercise strict JSON, JSON5 extensions, and existing tolerant inputs. Honor the configured JSON5 mode, nesting depth, and string length, and report parse errors through the error callback. Today the parse loop treats each buffer end as EOF and does not consult the string-length or JSON5 settings.
- Verify event types, byte spans, offsets, diagnostics, and final status against expected results. For representative fixtures, compare whole-document parsing with every possible two-chunk split, including splits inside UTF-8, escapes, comments, and numbers. Cover limits at and just beyond their boundaries, parser reuse after errors, and independent parsers running concurrently.
- Feed both libraries identical bytes at identical boundaries with strict validation and equivalent SAX callbacks. Include all feeds, callbacks, and finalization in the timing. Keep whole-document and parser-reuse measurements as secondary baselines. Record build flags, CPU, code size, and peak parser memory. Label the difference between YAJL's decoded strings and kJSON's raw byte spans.

## Capabilities

### New Capabilities

- `sax-parsing` covers JSON and JSON5 acceptance, SAX event and byte-span semantics, parser configuration, diagnostics, and reset.
- `incremental-parsing` covers chunk submission, end-of-document signaling, input ownership, and event equivalence across chunk boundaries.

### Modified Capabilities

## Impact

Callers using `kjson_parser_create(NULL)`, including the CLI, retain JSON5, a depth limit of 32, and the effective unlimited string length. Zero also disables the string-length limit in an explicit config.

**BREAKING for callers relying on ignored settings.** An explicit positive string limit will reject oversized keys and strings. An explicit config with `allow_json5 = 0` will reject JSON5 extensions. Registered error handlers will also receive diagnostics on failure.

The work affects the Ragel source and generated C parser, the new streaming header, parser tests, the YAJL benchmark, CMake installation, and README usage and results. Verify compatibility by building existing client source and by running a client linked against the baseline shared library with its replacement. The parser requires only the C runtime. YAJL remains an optional benchmark dependency.
