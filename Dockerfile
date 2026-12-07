FROM python:3.12-slim-bookworm AS build
RUN apt-get update && apt-get install -y --no-install-recommends build-essential && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY requirements-import.txt ./
RUN python -m venv /opt/ape-python && /opt/ape-python/bin/pip install --no-cache-dir --require-hashes -r requirements-import.txt
COPY Makefile VERSION ./
COPY src ./src
COPY third_party ./third_party
RUN make

FROM python:3.12-slim-bookworm
COPY --from=build /opt/ape-python /opt/ape-python
COPY --from=build /src/build/ape /opt/ape/ape
COPY tools/import_data.py /opt/ape/import_data.py
COPY packaging/import-container.sh /opt/ape/import-container.sh
RUN chmod 755 /opt/ape/import-container.sh
ENV APE_IMPORTER=/opt/ape/import-container.sh HOME=/tmp TMPDIR=/tmp
WORKDIR /data
USER 65532:65532
ENTRYPOINT ["/opt/ape/ape"]
