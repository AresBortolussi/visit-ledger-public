# Visit Ledger integration — 2026-10-28

Development version 2.3.0-dev.2. The original progetto_APE repository/history
is preserved and unchanged remotely. Its latest commit exactly matched the
handoff base 5b0901773b46cbad1593c718abc6f8008b0717ec, and git apply --check passed.
Work is on integration/portfolio-engineering-20261028 in a dedicated checkout.

Implemented: libvisitio.a, explicit auto/c/python selection, UTF-8 delimited
aliases/reordering, delimiter detection, localized date/money normalization,
native JSON/JSONL/NDJSON with maintained yyjson 0.13.0 (MIT). Its original license,
version and source hashes are retained. Explicit C never starts Python.
The CLI checks file size before the canonical fast path; explicit C always uses
the native adapter so localized canonical-header values are normalized too.
Auto retains the existing canonical-C/other-Python routing for compatibility.

Verified on macOS arm64: 35 tests including the frozen package without Python in
PATH; ASan/UBSan source tests (34 execute, frozen test skipped); Docker build and
native JSON diagnostics with network disabled. The bundle includes the static
library/header and dependency licenses. Version text now comes from VERSION at
build time, and packaging explicitly checks it. Older local bundles were retained.

Remaining: native XLSX/XLSM/XLS/ODS/XML/YAML adapters and full encoding/Unicode
whitespace parity. Python handles those formats in auto/python mode; explicit C
fails rather than substituting another backend. Do not tag native parity complete.
No hardware/scientific affiliation is implied: the informal APE origin does not
mean Ares was a member of the APE INFN group or scientific project.
