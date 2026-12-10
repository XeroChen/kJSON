# sax-parsing Specification

## Purpose

Let C callers consume JSON and JSON5 as ordered events while retaining the original spelling of keys and scalars. The syntax contracts are [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259) and [JSON5 1.0](https://spec.json5.org/).

## Requirements

### Requirement: Existing client source and binary compatibility

The library SHALL preserve the `kjson.h` API and ABI, including all four function signatures and exports, the opaque parser handle, public struct sizes, alignments and field offsets, callback types, and the existing status enum. Including `kjson.h` alone SHALL suffice to create, parse, reset, and destroy a parser for whole documents.

#### Scenario: An existing client uses the replacement library

- **WHEN** client source using only the baseline API is built with the updated installation
- **THEN** the source compiles as written and its existing calls link and deliver the expected events
- **WHEN** a client already compiled and linked against the baseline shared library loads the replacement on the same platform and ABI
- **THEN** the same binary creates a parser, receives callbacks via its original handler table, resets it, parses a second document and destroys it successfully

### Requirement: Configured input language

The parser SHALL accept exactly one UTF-8 document per parse, subject to configured limits. With `allow_json5 = 0` it SHALL enforce the JSON grammar. With `allow_json5` enabled it SHALL accept JSON5 and preserve existing tolerant bare-scalar handling. Creating a parser with a null config SHALL enable JSON5, set maximum depth to 32, and apply no string-length limit.

#### Scenario: Strict grammar applies to the entire document

- **WHEN** a strict parser receives `[-1.20e+3,true,false,null,"\u03bb"]`
- **THEN** it returns `KJSON_OK` and emits five scalar values
- **WHEN** it separately receives `[01]`, `[true,]`, `/*c*/0`, `"\q"`, a quoted string containing malformed UTF-8, or `{} []`
- **THEN** each parse returns `KJSON_ERROR_INVALID_JSON`

#### Scenario: JSON5 features and tolerant spellings survive optimization

- **WHEN** a default parser receives `{π:'x',seq:[0xFF,.5,+Infinity,NaN,Inf,/*end*/],}` followed by `//done` and EOF
- **THEN** it succeeds and emits the two keys and all six scalar values in their original spelling, excluding the quotes around `x`
- **WHEN** it receives `[/*empty*/]`
- **THEN** it emits just the two array boundaries and succeeds

### Requirement: Ordered SAX events

The parser SHALL deliver each registered key, scalar and container event once in source order, including duplicate object members. Container offsets SHALL identify the opening or closing delimiter in bytes from the start of the document, starting at zero. Validation and status SHALL be independent of which callbacks are registered.

#### Scenario: Event sequence and offsets

- **WHEN** all callbacks are registered for `{"k":[1,1]}`
- **THEN** the events are object start at 0, key `k`, array start at 5, value `1`, value `1`, array end at 9, and object end at 10

#### Scenario: Caller subscribes only to keys

- **WHEN** only the key handler is registered for `{"k":1,"k":2}`
- **THEN** the handler receives `k` twice and parsing succeeds
- **WHEN** a strict parser receives `[1,]` with a null handler table
- **THEN** it returns `KJSON_ERROR_INVALID_JSON`

### Requirement: Raw callback spans

The parser SHALL pass a pointer and byte length for each key or scalar. Quoted spans exclude the surrounding quotes and retain every source byte inside them, including escape spellings. Other spans retain the entire token. For a complete-document call, nonempty spans SHALL point into the caller's input. Input is read-only and callbacks can consume spans synchronously without a terminating NUL.

#### Scenario: Source spelling and zero-copy delivery

- **WHEN** `kjson_parse` receives `{"\u0061":["\n",-0.50e+2,""]}` in a length-delimited buffer
- **THEN** the key points to the six bytes `\u0061`, the first value points to the two bytes `\n`, the second points to the eight bytes `-0.50e+2`, and the last has length zero

### Requirement: Nesting depth limit

The parser SHALL allow up to `max_depth` simultaneously open objects and arrays. Opening another container SHALL return `KJSON_ERROR_MAX_DEPTH_EXCEEDED` before its start callback. A top-level scalar has depth zero.

#### Scenario: Mixed nesting at the boundary

- **WHEN** the limit is 1
- **THEN** `[0]` succeeds and `[{}]` fails at byte 1 after only the array-start event
- **WHEN** the limit is 0
- **THEN** the scalar `0` succeeds and `[]` fails at byte 0

### Requirement: String length limit

Only an explicitly supplied positive `max_string_length` SHALL bound the raw byte length of each quoted string and each object key, including unquoted JSON5 keys. Zero SHALL disable this limit. The first excess byte SHALL cause `KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED` before delivery of the offending token. Numeric, boolean and null values are outside this limit.

#### Scenario: Default and explicit limits on the same document

- **WHEN** a default parser receives an object with a 1025-byte ASCII key and a 1025-byte ASCII string value
- **THEN** it delivers both spans and returns `KJSON_OK`, including after reset
- **WHEN** the same document is parsed with maximum depth 32 and an explicit string limit of zero
- **THEN** it also succeeds
- **WHEN** only the configured string limit changes to 1024
- **THEN** the first excess key byte causes `KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED` before the key callback

#### Scenario: Raw bytes determine the boundary

- **WHEN** a parser with a limit of 2 receives `{"ab":"\n"}` or `{ab:'é'}` in JSON5 mode
- **THEN** both documents succeed because each key and string value occupies two payload bytes
- **WHEN** it separately receives `{abc:1}` or `"\u0041"`
- **THEN** it returns the string-length error at byte 3 in each document
- **WHEN** the configured limit is zero
- **THEN** both documents succeed in JSON5 mode

### Requirement: Terminal diagnostics

On a syntax, depth or string-length failure, the parser SHALL return the corresponding status and invoke the registered error callback once with a reason and an absolute byte offset. The offset SHALL identify the byte that establishes the error, or the input length when finalization discovers missing input. Earlier events remain delivered and the parser SHALL stop delivering data events on failure.

#### Scenario: An incomplete object at EOF

- **WHEN** the document ends after the five bytes `{"a":`
- **THEN** the parser returns `KJSON_ERROR_INVALID_JSON`, reports the missing value at byte 5, and emits neither a value nor an object-end event

### Requirement: Reset and independent instances

Reset SHALL prepare a parser for a fresh document at offset zero with its original configuration after success or failure. Independent parser instances SHALL be usable concurrently with their own callback contexts.

#### Scenario: Reuse after an error while another parser is active

- **WHEN** a strict parser is reset after a syntax error and parses `[]` while another instance parses `{k:1}` in JSON5 mode
- **THEN** each succeeds, each context receives only its own events, and both opening offsets are zero
