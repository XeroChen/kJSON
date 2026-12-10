# incremental-parsing Specification

## Purpose

Allow callers to release each input buffer as soon as it has been processed while receiving the same SAX events and diagnostics as for a complete document.

## Requirements

### Requirement: Opt-in streaming header

The library SHALL expose streaming declarations through a separately installed `kjson_stream.h` that includes `kjson.h` and reuses its parser, configuration, callbacks and parse status values. A streaming-specific lifecycle error SHALL be defined only in the opt-in header. The one-shot header SHALL remain independently usable.

#### Scenario: Existing and streaming callers use the same library

- **WHEN** a streaming client includes only `kjson_stream.h`, creates a default parser, and feeds a quoted 1025-byte ASCII value in separate chunks
- **THEN** it can finish successfully and its value callback receives all 1025 bytes
- **WHEN** a one-shot client includes only `kjson.h` and passes the same document to `kjson_parse`
- **THEN** it receives the same value and success status using its existing API

### Requirement: Explicit end of input

The incremental API SHALL let a caller begin one document, feed zero or more byte ranges, and explicitly finish it. A successful feed SHALL return `KJSON_OK` for a valid prefix, including a partial token, and deliver events whose boundaries have been established. Finish SHALL validate exactly one complete document, including any trailing input.

#### Scenario: A chunk boundary falls inside a number

- **WHEN** the caller feeds `12`, then `3`, as a strict document
- **THEN** both feeds succeed and the value is still pending
- **WHEN** the caller finishes
- **THEN** it receives one value with bytes `123` and finish succeeds

#### Scenario: Empty input and trailing data

- **WHEN** the caller feeds an empty range, including a null pointer with length zero, to an active parser
- **THEN** the feed succeeds without advancing the offset or emitting an event
- **WHEN** the caller finishes a document consisting only of empty feeds
- **THEN** finish returns `KJSON_ERROR_INVALID_JSON` with an EOF diagnostic at byte 0
- **WHEN** the caller instead feeds `[]` and then ` {}` to a fresh strict parser
- **THEN** the second feed detects the second root at byte 3

### Requirement: Equivalent results across chunk boundaries

For a given byte sequence, configuration and handler set, incremental parsing SHALL yield the same ordered events, raw bytes, lengths, absolute container offsets, first error reason and offset, and final status as complete-document parsing. This SHALL hold for independent buffers, empty feeds and one-byte feeds.

#### Scenario: Every split of valid input

- **WHEN** `{clé:'é\x21',a:[-2.5e+4,/*c*/],}` is parsed as JSON5 at every possible two-chunk split and again one byte at a time
- **THEN** every trace matches the complete-document trace, including the raw key `clé`, the raw value `é\x21`, and the offsets of both closing delimiters

#### Scenario: Every split of invalid input

- **WHEN** strict `{"x":[0,]}` is split before, at or after the trailing comma, or at any other byte boundary
- **THEN** each run delivers the same prefix of events, returns `KJSON_ERROR_INVALID_JSON`, and reports the unexpected `]` at byte 8 exactly once
- **WHEN** a JSON5 input ends inside a block comment or a quoted string
- **THEN** each valid prefix feed succeeds and finish reports unexpected EOF at the total byte length

### Requirement: Input ownership and callback lifetime

Each feed SHALL borrow its input only for the duration of the call. A nonempty token whose bytes and terminating boundary are recognized within one feed SHALL be delivered as a read-only slice of that buffer. A token pending across calls SHALL be delivered as one contiguous span valid throughout its callback. The caller owns any copy it needs after the callback.

#### Scenario: Reusing a network read buffer

- **WHEN** the caller feeds `["ab`, overwrites the same buffer with `cd","ef"]`, and feeds those new bytes
- **THEN** the value callbacks receive `abcd` and `ef` once each, and the `ef` pointer addresses those two bytes in the second feed

#### Scenario: Only the delimiter arrives in the next feed

- **WHEN** the caller feeds `[42`, releases the buffer, then feeds `]`
- **THEN** the value callback receives `42` before the array-end callback at byte 3

### Requirement: Limits apply throughout a document

The parser SHALL enforce the SAX depth and raw string-length limits cumulatively as bytes arrive. A feed that establishes a violation SHALL return the specific limit status immediately, including when a token's closing delimiter has yet to arrive. The diagnostic SHALL use the document-relative offset.

#### Scenario: A split key exceeds its limit

- **WHEN** the string limit is 2 and the caller feeds `{"ab` followed by `c`
- **THEN** the second feed reports `KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED` at byte 4 before a key event

### Requirement: Document lifecycle and recovery

Begin SHALL bind the callback set and context for the document. Finish after successful completion SHALL be idempotent. After a document failure, feed and finish SHALL return the original error until reset without repeating callbacks. Reset SHALL allow the caller to abandon any active document and begin again with new handlers, the same configuration, and byte offset zero.

#### Scenario: Repeat finish and start another document

- **WHEN** the caller finishes `[]` twice
- **THEN** both calls succeed and the array events occur only once
- **WHEN** the caller resets an unfinished document and begins a new document with another context
- **THEN** the old context receives no synthetic closing events and the new context receives the new document's events starting at offset zero

#### Scenario: Finish after a feed failure

- **WHEN** a strict feed detects a trailing comma in `[1,]` and the caller then feeds more bytes and calls finish
- **THEN** both subsequent calls return the original syntax error and the error callback has run exactly once
