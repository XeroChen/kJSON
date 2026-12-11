# JSONTestSuite fixtures

The 318 files in `test_parsing/` and 22 in `test_transform/` are copied byte-for-byte from Nicolas Seriot’s JSONTestSuite at commit `1ef36fa01286573e846ac449e8683f8833c5b26a`. Git treats the JSON files as binary to preserve encodings and line endings across platforms. [Upstream revision](https://github.com/nst/JSONTestSuite/tree/1ef36fa01286573e846ac449e8683f8833c5b26a) · [MIT license](LICENSE)

CTest runs each fixture in a separate process with a five-second timeout. In strict mode the 95 `y_` fixtures must succeed and the 188 `n_` fixtures must be rejected. The 35 `i_` fixtures allow either outcome. The default JSON5 mode must also accept the `y_` fixtures and may accept syntax extensions.

Each fixture runs through the one-shot API and through streaming with single-byte and variable-size chunks. The test compares the status and a digest of the ordered callbacks, including raw token bytes, container offsets and diagnostics. The transformation fixtures use these consistency checks and allow either parse outcome.
