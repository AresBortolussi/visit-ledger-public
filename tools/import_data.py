#!/usr/bin/env python3
"""Data adapters only. All analytics and dataset operations belong to the C engine."""
import argparse
import codecs
import csv
import datetime as dt
from decimal import Decimal, InvalidOperation
import io
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

FIELDS = ('restaurant', 'date', 'time', 'name', 'cost', 'vote')
FORMATS = ('auto', 'csv', 'tsv', 'txt', 'json', 'jsonl', 'xlsx', 'xlsm', 'xls', 'ods', 'xml', 'yaml', 'yml')
ALIASES = {alias: field for field, aliases in {
    'restaurant': ('restaurant', 'location', 'locale', 'ristorante', 'venue'),
    'date': ('date', 'data', 'giorno', 'data_visita'),
    'time': ('time', 'ora', 'orario'),
    'name': ('name', 'nome', 'cliente', 'persona', 'nominativo'),
    'cost': ('cost', 'price', 'prezzo', 'costo', 'importo', 'spesa'),
    'vote': ('vote', 'voto', 'rating', 'valutazione', 'punteggio'),
}.items() for alias in aliases}
MAX_BYTES = 64_000_000
MAX_RECORDS = 1_000_000


def unique_object(items):
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f'duplicate JSON key: {key}')
        result[key] = value
    return result


def zip_limit(path):
    with zipfile.ZipFile(path) as archive:
        if sum(item.file_size for item in archive.infolist()) > 128_000_000:
            raise ValueError('expanded workbook exceeds 128 MB')


def decoded(path):
    raw = path.read_bytes()
    if raw.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)):
        return raw.decode('utf-16')
    try:
        return raw.decode('utf-8-sig')
    except UnicodeDecodeError:
        print('APE import: input decoded as Windows-1252', file=sys.stderr)
        return raw.decode('cp1252')


def infer(path):
    extension = path.suffix.lower().lstrip('.')
    if extension == 'ndjson':
        return 'jsonl'
    if extension in FORMATS and extension != 'auto':
        return extension
    with path.open('rb') as stream:
        prefix = stream.read(1024)
    if prefix.startswith(b'\xd0\xcf\x11\xe0'):
        return 'xls'
    if prefix.startswith(b'PK'):
        zip_limit(path)
        with zipfile.ZipFile(path) as archive:
            if 'xl/workbook.xml' in archive.namelist():
                return 'xlsx'
            if 'content.xml' in archive.namelist():
                return 'ods'
        raise ValueError('ZIP is not a supported workbook')
    text = decoded(path).lstrip()
    if text.startswith(('[', '{')):
        return 'json'
    if text.startswith('<'):
        return 'xml'
    return 'txt'


def objects(data):
    if isinstance(data, dict):
        candidates = [key for key in ('visits', 'records', 'data') if key in data]
        if len(candidates) != 1:
            raise ValueError('JSON/YAML object must contain exactly one visits/records/data array')
        data = data[candidates[0]]
    if not isinstance(data, list):
        raise ValueError('expected an array of visit objects')
    return data


def table(data):
    iterator = iter(data)
    for header in iterator:
        if header and any(value is not None and str(value).strip() for value in header):
            break
    else:
        raise ValueError('missing table header')
    header = [str(value or '').strip() for value in header]
    while header and not header[-1]:
        header.pop()
    if not header or len(header) != len(set(header)):
        raise ValueError('empty or duplicate table headers')
    # Validate even a workbook containing only a header.
    map_columns(dict.fromkeys(header))
    for record, values in enumerate(iterator, 2):
        if not values or all(value is None or str(value).strip() == '' for value in values):
            continue
        if any(value is not None and str(value).strip() for value in values[len(header):]):
            raise ValueError(f'row {record}: values beyond the header width')
        yield dict(zip(header, list(values[:len(header)]) + [None] * max(0, len(header)-len(values))))


def rows(path, kind):
    if kind in ('xlsx', 'xlsm'):
        import openpyxl
        zip_limit(path)
        book = openpyxl.load_workbook(path, read_only=True, data_only=False, keep_links=False)
        try:
            sheet = next((s for s in book.worksheets if s.sheet_state == 'visible'), None)
            if sheet is None:
                raise ValueError('no visible worksheet')
            print(f'APE import: worksheet {sheet.title}', file=sys.stderr)
            def values():
                for cells in sheet.iter_rows():
                    if any(c.data_type == 'f' for c in cells):
                        raise ValueError('formula cells are not accepted; export literal values')
                    yield [c.value for c in cells]
            yield from table(values())
        finally:
            book.close()
    elif kind == 'xls':
        import xlrd
        book = xlrd.open_workbook(path, on_demand=True)
        try:
            sheet = book.sheet_by_index(0)
            def values():
                for index in range(sheet.nrows):
                    row = []
                    for cell in sheet.row(index):
                        value = cell.value
                        if cell.ctype == xlrd.XL_CELL_DATE:
                            value = xlrd.xldate_as_datetime(value, book.datemode)
                            if value.date() == dt.date(1899, 12, 31):
                                value = value.time()
                        elif cell.ctype == xlrd.XL_CELL_ERROR:
                            raise ValueError('XLS error cell')
                        row.append(value)
                    yield row
            yield from table(values())
        finally:
            book.release_resources()
    elif kind == 'ods':
        from odf.opendocument import load
        from odf.table import Table, TableRow, TableCell
        from odf import teletype
        zip_limit(path)
        document = load(str(path))
        sheets = document.spreadsheet.getElementsByType(Table)
        if not sheets:
            raise ValueError('missing ODS sheet')
        def values():
            count = 0
            for row in sheets[0].getElementsByType(TableRow):
                repeat = int(row.getAttribute('numberrowsrepeated') or 1)
                cells = []
                for cell in row.getElementsByType(TableCell):
                    if cell.getAttribute('formula'):
                        raise ValueError('ODS formulas are not accepted')
                    width = int(cell.getAttribute('numbercolumnsrepeated') or 1)
                    if width < 1 or width > 1024:
                        raise ValueError('ODS repeated column limit exceeded')
                    value = cell.getAttribute('datevalue') or cell.getAttribute('value') or teletype.extractText(cell)
                    cells.extend([value] * width)
                if not any(str(v).strip() for v in cells):
                    continue
                if repeat < 1 or repeat > MAX_RECORDS or count + repeat > MAX_RECORDS + 1:
                    raise ValueError('ODS repeated row limit exceeded')
                count += repeat
                for _ in range(repeat):
                    yield cells
        yield from table(values())
    elif kind in ('csv', 'tsv', 'txt'):
        text = decoded(path)
        if kind == 'tsv':
            dialect = csv.excel_tab
        else:
            try:
                dialect = csv.Sniffer().sniff(text[:65536], delimiters=',;\t|')
            except csv.Error:
                dialect = csv.excel
        yield from table(csv.reader(io.StringIO(text, newline=''), dialect=dialect, skipinitialspace=True, strict=True))
    elif kind == 'jsonl':
        for index, line in enumerate(decoded(path).splitlines(), 1):
            if line.strip():
                try:
                    yield json.loads(line, parse_float=Decimal, object_pairs_hook=unique_object)
                except ValueError as exc:
                    raise ValueError(f'JSONL line {index}: {exc}') from exc
    elif kind == 'json':
        yield from objects(json.loads(decoded(path), parse_float=Decimal, object_pairs_hook=unique_object))
    elif kind in ('yaml', 'yml'):
        import yaml
        text = decoded(path)
        aliases = sum(isinstance(event, yaml.events.AliasEvent) for event in yaml.parse(text))
        if aliases:
            raise ValueError('YAML aliases are not accepted')
        yield from objects(yaml.safe_load(text))
    elif kind == 'xml':
        text = decoded(path)
        if '<!DOCTYPE' in text.upper() or '<!ENTITY' in text.upper():
            raise ValueError('XML DTD/entities are not accepted')
        root = ET.fromstring(text)
        for element in root:
            if list(element) and element.attrib:
                raise ValueError('XML record cannot mix attributes and child fields')
            if not list(element):
                yield dict(element.attrib)
            else:
                fields = [(child.tag, child.text or '') for child in element]
                yield unique_object(fields)
    else:
        raise ValueError('unsupported format')


def map_columns(row):
    if not isinstance(row, dict):
        raise ValueError('row must be an object')
    mapped = {}
    for key, value in row.items():
        name = ALIASES.get(str(key).strip().casefold())
        if not name:
            raise ValueError(f'unknown column: {key!r}; expected restaurant,date,time,name,cost,vote or their documented aliases')
        if name in mapped:
            raise ValueError(f'ambiguous columns for {name}')
        mapped[name] = value
    if set(mapped) != set(FIELDS):
        raise ValueError('missing columns: ' + ', '.join(sorted(set(FIELDS)-set(mapped))))
    return mapped


def decimal_value(value, key):
    if isinstance(value, bool):
        raise ValueError(f'{key}: boolean is not a number')
    text = str(value).strip()
    if key == 'cost':
        text = re.sub(r'^(?:EUR\s*|€\s*)|(?:\s*EUR|\s*€)$', '', text, flags=re.I).strip()
    if len(text) > 128:
        raise ValueError(f'{key}: numeric value too long')
    if ',' in text and '.' in text:
        if text.rfind(',') > text.rfind('.'):
            if not re.fullmatch(r'\d{1,3}(?:\.\d{3})+,\d{1,2}', text):
                raise ValueError(f'{key}: invalid thousands separators')
            text = text.replace('.', '').replace(',', '.')
        else:
            if not re.fullmatch(r'\d{1,3}(?:,\d{3})+\.\d{1,2}', text):
                raise ValueError(f'{key}: invalid thousands separators')
            text = text.replace(',', '')
    else:
        text = text.replace(',', '.')
    try:
        number = Decimal(text)
    except InvalidOperation as exc:
        raise ValueError(f'{key}: invalid decimal') from exc
    maximum = Decimal('10000000') if key == 'cost' else Decimal(5)
    if not number.is_finite() or not 0 <= number <= maximum:
        raise ValueError(f'{key}: expected a finite value between 0 and {maximum}')
    if key == 'vote' and number.as_tuple().exponent < -12:
        raise ValueError('vote: at most 12 decimal places')
    if key == 'cost' and number != number.quantize(Decimal('.01')):
        raise ValueError('cost: more than two decimal places')
    return format(number, '.2f' if key == 'cost' else 'f')


def normalize(row):
    mapped = map_columns(row)
    result = {}
    for key in ('restaurant', 'name'):
        value = mapped[key]
        if not isinstance(value, str):
            raise ValueError(f'{key}: text required')
        value = value.strip()
        if not value or len(value.encode()) > 512 or any(ord(c) < 32 or ord(c) == 127 for c in value):
            raise ValueError(f'{key}: requires 1–512 printable UTF-8 bytes')
        result[key] = value
    date = mapped['date']
    if isinstance(date, dt.datetime):
        date = date.date()
    if not isinstance(date, dt.date):
        for pattern in ('%Y-%m-%d', '%d-%m-%Y', '%d/%m/%Y', '%Y-%m-%dT%H:%M:%S'):
            try:
                date = dt.datetime.strptime(str(date).strip(), pattern).date()
                break
            except ValueError:
                continue
        else:
            raise ValueError('invalid date; use YYYY-MM-DD or DD-MM-YYYY')
    if date.year < 1900:
        raise ValueError('date year must be >= 1900')
    result['date'] = date.isoformat()
    time = mapped['time']
    if isinstance(time, (dt.datetime, dt.time)):
        result['time'] = time.strftime('%H:%M')
    else:
        result['time'] = dt.datetime.strptime(str(time).strip(), '%H:%M').strftime('%H:%M')
    for key in ('cost', 'vote'):
        result[key] = decimal_value(mapped[key], key)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path, nargs='?')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--format', choices=FORMATS, default='auto')
    parser.add_argument('--replace', action='store_true')
    parser.add_argument('--formats', action='store_true')
    args = parser.parse_args()
    if args.formats:
        print(' '.join(FORMATS)); return 0
    if not args.input or not args.output:
        parser.error('input and --output are required')
    if args.input.resolve() == args.output.resolve():
        parser.error('input and output must differ')
    if args.output.exists() and not args.replace:
        parser.error('output exists; use --replace')
    temporary = None
    try:
        if args.input.stat().st_size > MAX_BYTES:
            raise ValueError('input exceeds 64 MB')
        kind = infer(args.input) if args.format == 'auto' else args.format
        with tempfile.NamedTemporaryFile(mode='w', newline='', encoding='utf-8', dir=args.output.parent, prefix='.ape-', delete=False) as stream:
            temporary = Path(stream.name)
            writer = csv.DictWriter(stream, fieldnames=FIELDS)
            writer.writeheader()
            count = 0
            for count, row in enumerate(rows(args.input, kind), 1):
                if count > MAX_RECORDS:
                    raise ValueError('maximum 1000000 visits')
                try:
                    writer.writerow(normalize(row))
                except (ValueError, OverflowError, InvalidOperation) as exc:
                    raise ValueError(f'record {count}: {exc}') from exc
            stream.flush(); os.fsync(stream.fileno())
        if args.replace:
            os.replace(temporary, args.output)
        else:
            os.link(temporary, args.output)
            temporary.unlink()
        temporary = None
        print(f'APE import: {kind}, {count} visits → canonical CSV', file=sys.stderr)
    except (ValueError, OSError, csv.Error, StopIteration, InvalidOperation, ImportError, ET.ParseError, zipfile.BadZipFile) as exc:
        print(f'APE import: {exc}', file=sys.stderr)
        return 2
    except Exception as exc:
        print(f'APE import: {type(exc).__name__}: {exc}', file=sys.stderr)
        return 2
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return 0

if __name__ == '__main__':
    sys.exit(main())
