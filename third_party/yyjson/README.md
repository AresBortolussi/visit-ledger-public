Vendored upstream yyjson 0.13.0, MIT license in LICENSE.
Source: https://github.com/ibireme/yyjson/tree/0.13.0/src
Unmodified yyjson.c and yyjson.h. Native JSON parser only, no interpreter.
The wrapper bounds input to 64 MB, parser arena to 128 MB, nesting to 64,
and visits to 1,000,000. No permissive JSON flags. Numeric lexemes are preserved.
