# kJSON

## Why kJSON: A Technical Challenge of Robust JSON+JSON5 SAX-Style Parsing
This is a difficult requirement to fulfill perfectly. There are very few direct equivalents to yajl (a low-level C, event-driven/SAX-style parser) that also support the full JSON5 specification.

Here is why this combination is rare, followed by the best available open-source options.

The Technical Challenge
The reason you don't find many streaming JSON5 parsers is that JSON5 features make streaming extremely difficult compared to strict JSON.

Strict JSON (like yajl): It is very easy to parse byte-by-byte using a simple state machine. When you see a `{`, you enter "object state." When you see a `"`, you enter "string state."

JSON5: Features like multi-line comments `/* ... */` and trailing commas throw a wrench into streaming.

If your input stream chunk ends right in the middle of a comment marker (e.g., the chunk ends with `/`), the parser cannot know if it's a division symbol or the start of a comment until it gets the next chunk.

Handling unquoted keys requires significantly more lookahead buffering than strict JSON strings.

Because of this complexity, most JSON5 parsers choose to load the entire document into memory (DOM style) before parsing.

## Overview

kJSON is a lightweight JSON (JavaScript Object Notation) **READ-ONLY** SAX-style parser written in C leveraging [**Ragel**](https://www.colm.net/open-source/ragel/). It is compatible with JSON and JSON5. It is designed for robust, fast and easy parsing of the JSON data stream in WAF like IDS/IPS devices.

## Features

- **Compatibility**: Fully compatible with JSON and JSON5 standards.
- **Lightweight**: Minimal memory footprint, making it suitable for resource-constrained environments.
- **Fast Parsing**: Optimized for speed, allowing quick parsing of large JSON data streams.
- **Easy Integration**: Simple API for easy integration into existing projects.
- **Streaming Support**: Capable of parsing JSON data streams, with SAX-like event-driven parsing.
- **Error Handling**: Provides detailed error messages for easier debugging.
- **Extensibility**: Designed to be easily extendable for custom data types and structures.
- **Cross-Platform**: Works across various platforms and environments.
- **String Only Mode**: Parse all elements(key, value, list) as string values.
- **No External Dependencies**: Does not rely on external libraries, ensuring ease of deployment.
- **Thread-Safe**: Safe for use in multi-threaded applications.
- **Zero-Copy Parsing**: Minimizes data copying for improved performance.
- **Configurable Limits**: Allows setting limits on nesting depth and string length to prevent resource exhaustion.
- **Tolerant**: Handles minor syntax errors gracefully, allowing for more robust parsing in real-world scenarios.

## CLI Tool

kJSON includes a command-line tool `kjson` for parsing JSON from standard input or files.

```bash
# Parse from stdin
echo '{"key": "value"}' | kjson

# Parse from file
kjson data.json
```

## Core API

The core API of kJSON provides functions for parsing JSON data streams and handling parsing events. The main components include:

- **Parser Initialization**: Functions to create and configure a parser instance.

```C
#include "kjson.h"
kjson_parser_t* kjson_parser_create(kjson_config_t* config);

```

- **Event Handlers**: Callback functions for handling parsing events such as the start and end of objects and arrays, key-value pairs, and errors.

```C
typedef struct {
    void (*on_object_start)(size_t offset, void* user_data);
    void (*on_object_end)(size_t offset, void* user_data);
    void (*on_array_start)(size_t offset, void* user_data);
    void (*on_array_end)(size_t offset, void* user_data);
    void (*on_key)(const char* key, size_t key_length, void* user_data);
    void (*on_value)(const char* value, size_t value_length, void* user_data);
    void (*on_error)(const char* error_message, size_t error_length, void* user_data);
} kjson_event_handlers_t;
```

Pass a caller-owned handler table and context to `kjson_parse`. This example prints each scalar on its own line using the byte length supplied to the callback.

```C
#include <stdio.h>
#include "kjson.h"

static void print_value(const char *value, size_t length, void *user_data) {
    FILE *out = user_data;
    fwrite(value, 1, length, out);
    fputc('\n', out);
}

int main(void) {
    const char input[] = "{\"items\":[1,true]}";
    kjson_event_handlers_t handlers = { .on_value = print_value };
    kjson_parser_t *parser = kjson_parser_create(NULL);
    if (!parser) return 1;

    kjson_status_t status = kjson_parse(parser, input, sizeof(input) - 1,
                                       &handlers, stdout);
    kjson_parser_destroy(parser);
    return status == KJSON_OK ? 0 : 1;
}
```

- **Parsing Function**: A function to feed JSON data into the parser and trigger the parsing
process.

```C
kjson_status_t kjson_parse(kjson_parser_t* parser, const char* data, size_t length, kjson_event_handlers_t* handlers, void* user_data);
```

- **Parser Destruction**: Functions to clean up and free parser resources.

```C
void kjson_parser_destroy(kjson_parser_t* parser);
```

### Parser configuration

Passing `NULL` to `kjson_parser_create` enables JSON5 and the existing tolerant bare scalars, with a depth limit of 32 and unlimited string length. In an explicit `kjson_config_t`, `allow_json5 = 0` selects strict JSON. A positive `max_string_length` limits raw payload bytes in quoted strings and object keys, including escape spellings. Zero disables the string limit. A depth limit of zero permits a top-level scalar. Reset preserves the configuration. A registered error callback receives the reason and zero-based byte offset on parse failure.

### Incremental input

Include `kjson_stream.h` to use the same parser and callbacks with separately owned chunks. Begin once per document, feed each chunk, and finish at EOF. Each buffer can be reused when feed returns. Consume token spans inside the callback or copy them there. Reset before beginning the next document.

```C
#include <stdio.h>
#include "kjson_stream.h"

static void print_stream_value(const char *bytes, size_t n, void *ctx) {
    FILE *out = ctx;
    fwrite(bytes, 1, n, out);
    fputc('\n', out);
}

int main(void) {
    char buf[4096];
    kjson_event_handlers_t handlers = { .on_value = print_stream_value };
    kjson_parser_t *parser = kjson_parser_create(NULL);
    if (!parser) return 1;
    int status = kjson_begin(parser, &handlers, stdout);
    size_t n;
    while (status == KJSON_OK && (n = fread(buf, 1, sizeof(buf), stdin)) > 0)
        status = kjson_feed(parser, buf, n);
    if (status == KJSON_OK) status = kjson_finish(parser);
    kjson_parser_destroy(parser);
    return ferror(stdin) || status != KJSON_OK;
}
```

## kJSON vs yajl

On an Intel Xeon D-2146NT, kJSON beat YAJL 2.1.0 on all 18 chunked SAX cases in both independent runs. Each cell shows **run 1 / run 2**. Throughput is the median in MiB/s over eight rounds on the same pinned CPU. Speedup is kJSON throughput divided by YAJL throughput.

| Workload | Chunk size | kJSON (MiB/s) | YAJL (MiB/s) | Speedup |
| --- | --- | ---: | ---: | ---: |
| 54-byte record | 16 B | 126.6 / 125.2 | 84.1 / 86.1 | 1.51× / 1.45× |
| 54-byte record | Variable | 125.8 / 123.8 | 76.4 / 85.2 | 1.65× / 1.45× |
| Mixed records | 64 B | 169.2 / 170.2 | 132.8 / 138.0 | 1.27× / 1.23× |
| Mixed records | 1 KiB | 194.4 / 195.7 | 149.3 / 155.1 | 1.30× / 1.26× |
| Mixed records | 16 KiB | 194.4 / 196.1 | 146.1 / 154.1 | 1.33× / 1.27× |
| Mixed records | Variable | 193.8 / 194.9 | 147.9 / 152.3 | 1.31× / 1.28× |
| Numbers | 64 B | 207.2 / 206.0 | 163.6 / 166.1 | 1.27× / 1.24× |
| Numbers | 1 KiB | 238.7 / 236.4 | 188.1 / 190.9 | 1.27× / 1.24× |
| Numbers | 16 KiB | 244.1 / 237.5 | 191.3 / 192.6 | 1.28× / 1.23× |
| Numbers | Variable | 240.6 / 235.9 | 190.4 / 188.5 | 1.26× / 1.25× |
| 512-byte plain strings | 64 B | 1,583.3 / 1,572.5 | 318.6 / 317.6 | 4.97× / 4.95× |
| 512-byte plain strings | 1 KiB | 4,013.1 / 4,227.8 | 1,299.4 / 1,327.4 | 3.09× / 3.19× |
| 512-byte plain strings | 16 KiB | 6,462.6 / 6,070.5 | 1,826.3 / 1,700.8 | 3.54× / 3.57× |
| 512-byte plain strings | Variable | 4,934.6 / 4,842.2 | 1,300.4 / 1,297.1 | 3.79× / 3.73× |
| Escaped strings | 64 B | 249.2 / 247.9 | 155.8 / 155.1 | 1.60× / 1.60× |
| Escaped strings | 1 KiB | 296.7 / 302.6 | 191.6 / 195.0 | 1.55× / 1.55× |
| Escaped strings | 16 KiB | 304.6 / 305.0 | 199.2 / 195.0 | 1.53× / 1.56× |
| Escaped strings | Variable | 304.8 / 302.7 | 197.8 / 196.4 | 1.54× / 1.54× |

Variable chunks repeat 7, 31, 5, 113, 509 and 4093 bytes. Both parsers validate strict JSON. On the escaped-string workload, YAJL decodes escapes and kJSON delivers their raw source spelling. [Full-precision results and methodology](bench/results/README.md)

### Running the benchmark

On a POSIX system, install the normal build dependencies and the YAJL 2 development package (e.g. `libyajl-dev` on Ubuntu). The following commands build kJSON in Release mode as a shared library and link the benchmark to the installed YAJL library.

```bash
cmake -S . -B build_bench -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DENABLE_BENCHMARKS=ON
cmake --build build_bench --target kjson_bench_yajl
./build_bench/bin/kjson_bench_yajl
```

By default the benchmark feeds identical in-memory chunks to both strict JSON parsers. It verifies that completed values arrive before EOF, then times fresh parser setup, every feed and callback, finalization and destruction. After warm-up it alternates parser order over eight rounds of at least 8 MiB per library. CSV rows report the workload, chunk schedule, bytes per document, feed count, documents per round, each median in MiB/s, and the ratio of medians.

The 54-byte record uses 16-byte chunks and the variable schedule. Each of the four arrays uses 64-byte, 1 KiB, 16 KiB and variable chunks. Schedules restart for each document and the last chunk ends at EOF. Supply a workload and optional schedule to select rows. Use `whole` for the separate fresh-parser, complete-document measurement.

```bash
./build_bench/bin/kjson_bench_yajl numbers variable
./build_bench/bin/kjson_bench_yajl plain-strings 16384
./build_bench/bin/kjson_bench_yajl all whole
```

Callbacks count container boundaries, keys and scalar values. Counts and completion status are checked for every workload. YAJL receives numbers through its text callback. Parser reset/reuse timings are a separate diagnostic.

### Historical whole-document results

The following measurements are for kJSON `582763a` (Ragel `-T1`, GCC 15.2, `-O3`) and Ubuntu's YAJL 2.1.0-5.1 shared library, pinned to one logical CPU on an Intel Xeon D-2146NT. The arrays are approximately 256 KiB each.

| Workload | kJSON (MiB/s) | YAJL (MiB/s) |
| --- | ---: | ---: |
| One 54-byte record | 75.7 | 104.6 |
| Array of mixed records | 81.2 | 158.0 |
| Array of integers, decimals and exponents | 66.0 | 191.0 |
| Array of 512-byte unescaped strings | 102.2 | 1793.6 |
| Array of short strings with escapes | 93.7 | 202.8 |

## Running the tests

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The default suite includes 340 vendored JSONTestSuite fixtures. To run just those cases, add `-L JSONTestSuite` to the CTest command. [Fixture source and expectations](test/data/JSONTestSuite/README.md)

## Fuzz Testing

kJSON supports fuzz testing with AFL++.

1.  **Build with AFL++**:
    ```bash
    mkdir build_fuzz && cd build_fuzz
    CC=afl-cc cmake -DENABLE_FUZZING=ON ..
    make
    ```

2.  **Run Fuzzer**:
    You can run the fuzzer directly using the CMake target:
    ```bash
    make fuzz
    ```
    
    Or manually:
    ```bash
    afl-fuzz -i ../test/corpus -o fuzz_out -- ./kjson_fuzz
    ```

## Build Dependencies

- **Ragel** (for state machine generation)
- **Standard C Library**
- **CMake** (for build configuration)
- **cmocka** (Unit Testing Framework)
- **gcov/lcov** (for code coverage analysis)
- **AFL++** (for fuzz testing)
- **Valgrind** (for memory leak detection) 

## Documentation

- [Context and Instructions](doc/GEMINI.md)
- [Development Plan](doc/DEVELOPMENT_PLAN.md)

