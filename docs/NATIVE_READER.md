# Native input library — development increment

`make` builds `build/libvisitio.a` and the CLI linked against it. The public header
is `src/visitio.h`. Streams are caller-owned; the library writes normalized CSV.
The analytics engine still performs domain/UTF-8 validation before any report.
When embedding, validate the generated data with the Dataset API before use.

```
build/ape stats --input /absolute/visits.tsv --reader c
scripts/ape.sh stats --input /absolute/visits.xlsx --reader python
```

`--reader c` supports six-column UTF-8 CSV (comma), TSV (tab) and TXT (comma),
including BOM, quoted fields, escaped quotes and CRLF, reordered headers and
the same ASCII header aliases as Python. Values must already use canonical ISO
dates, HH:MM times and decimal-dot amounts. Other delimiters are available via
the library parameter but not yet autodetected by the CLI.

`--reader python` explicitly uses the existing importer, including for canonical
CSV. `auto` preserves existing behavior: canonical CSV in C, other inputs in
Python. Explicit C never silently invokes Python or another interpreter.

This increment does **not** claim native C parity for JSON, Excel, ODS, XML or YAML,
legacy encodings, localized dates or money. Those adapters remain to implement
with maintained, licensed parsing dependencies and shared equivalence tests.
Do not publish this increment as a completed replacement for the Python importer.

Link an embedding program with `build/libvisitio.a -lm`. Native input is limited
to 64 MB by the CLI, one million records and the existing bounded field sizes.

## macOS verified extension (development)

Explicit C now supports JSON arrays, a single-key visits/records/data envelope,
JSONL/NDJSON and localized dates/money for UTF-8 records. yyjson 0.13.0 (MIT)
is vendored unmodified, with its license and hashes under third_party/yyjson.
Booleans, embedded NUL, unknown/duplicate aliases and malformed JSON fail.
Input is limited to 64 MB, parsing arena to 128 MB, nesting to 64 and records to
one million. JSON envelopes containing metadata are rejected explicitly rather
than silently discarding fields. No interpreter is started by these adapters.

Date normalization accepts ISO and day-first separators. Decimal lexemes retain
precision: comma decimals, validated thousands groups and EUR/€ amounts are
normalized before the C engine validates the domain. C remains narrower than
Python for legacy encodings and Unicode whitespace; unsupported inputs fail.

JSON/JSONL C/Python equivalence, no-interpreter operation and malformed inputs
are tested. The complete frozen macOS arm64 bundle is also tested with Python
absent from PATH. Excel/ODS/XML/YAML still use the explicit Python adapter and
are not yet supported in explicit C mode. Native format parity remains a release
gate; this development branch must not be tagged as its completed replacement.
