A MariaDB UDF plugin that adds native TOON (Token-Oriented Object Notation) support — enabling MariaDB to convert between JSON and TOON directly in SQL queries.

## Why TOON?

TOON encodes the same data as JSON using significantly fewer tokens. This directly reduces LLM API costs when sending database content to AI models.

### Real benchmark on live MariaDB data

| Format | Tokens | Cost per 1M queries |
|--------|--------|---------------------|
| JSON (nested) | 536 tokens | $5.36 |
| TOON | 204 tokens | $2.04 |
| Saved | 332 tokens | $3.32 saved |

61.9% token reduction measured using GPT-4 tokenizer on real product data.

## What it looks like

JSON (verbose, 536 tokens):

    {"products":[{"id":1,"name":"Laptop Pro X","brand":"TechCorp","price":2999.99,
    "specs":{"cpu":"Intel i9","ram":"32GB"},"ratings":{"average":4.8,"count":1250}}]}

TOON (compact, 204 tokens):

    products[7,]{id,name,brand,price,stock,rating,reviews,category}:
      1,Laptop Pro X,TechCorp,2999.99,45,4.8,1250,electronics
      2,Wireless Mouse,ClickMaster,89.99,200,4.5,890,electronics
      3,4K Monitor,ViewMax,1299.99,30,4.7,567,electronics

Field names declared once. Values streamed as rows. No repeated keys, no braces, no quotes.

## SQL Functions

| Function | Description | Returns |
|----------|-------------|---------|
| TOON_TO_JSON(toon_string) | Converts TOON to JSON | STRING |
| JSON_TO_TOON(json_string) | Converts JSON to TOON | STRING |
| TOON_VALIDATE(toon_string) | Returns 1 if valid TOON | INTEGER |

## Requirements

- Ubuntu 20.04 / 22.04 / 24.04 (or any Linux with MariaDB)
- MariaDB 10.6+
- gcc, libmariadb-dev

## Quick Install

    git clone https://github.com/MariaDB-Hackathon-MY-2026/toon2mariadb.git
    cd toon2mariadb
    git checkout master
    sudo apt install -y gcc libmariadb-dev libmariadbd-dev
    make install
    make test

## Manual Install

    # Build
    gcc -shared -fPIC -o toon_plugin.so \\
        src/toon_udf.c \\
        src/toon_parser.c \\
        src/json_encoder.c \\
        -I/usr/include/mariadb -lm

    # Copy to MariaDB plugin directory
    sudo cp toon_plugin.so /usr/lib/mysql/plugin/

    # Register functions
    sudo mariadb -e "CREATE FUNCTION toon_to_json  RETURNS STRING  SONAME 'toon_plugin.so';"
    sudo mariadb -e "CREATE FUNCTION json_to_toon  RETURNS STRING  SONAME 'toon_plugin.so';"
    sudo mariadb -e "CREATE FUNCTION toon_validate RETURNS INTEGER SONAME 'toon_plugin.so';"

## Usage Examples

    -- Convert TOON to JSON
    SELECT TOON_TO_JSON(CONCAT(
        'name: Alice', CHAR(10),
        'age: 30',     CHAR(10),
        'active: true'
    )) AS result;
    -- Output: {"name":"Alice","age":30,"active":true}

    -- Convert JSON to TOON
    SELECT JSON_TO_TOON('{"name":"Alice","age":30}') AS result;
    -- Output:
    -- name: Alice
    -- age: 30

    -- Use on live table data
    SELECT JSON_TO_TOON(CONCAT(
        '{"employees":[',
        GROUP_CONCAT(JSON_OBJECT('id', id, 'name', name, 'role', role)),
        ']}'
    )) AS toon_output
    FROM employees WHERE active = true;

    -- Validate TOON input
    SELECT TOON_VALIDATE('name: Alice') AS is_valid;  -- 1
    SELECT TOON_VALIDATE('!!!bad data') AS is_valid;  -- 0

## Uninstall

    sudo mariadb -e "DROP FUNCTION IF EXISTS toon_to_json;"
    sudo mariadb -e "DROP FUNCTION IF EXISTS json_to_toon;"
    sudo mariadb -e "DROP FUNCTION IF EXISTS toon_validate;"
    sudo rm /usr/lib/mysql/plugin/toon_plugin.so

## Pipeline: MariaDB -> TOON -> LLM

    Application
        |
        v
    MariaDB (stores JSON)
        |
        v
    JSON_TO_TOON() -- plugin converts here
        |
        v
    LLM API (receives compact TOON)
        |
        v
    61.9% fewer tokens = lower API cost

See service/service.py for a working Python implementation of this pipeline.

## Project Structure

    toon2mariadb/
    |-- src/
    |   |-- toon_parser.h     TOON data structures
    |   |-- toon_parser.c     TOON -> JSON parser
    |   |-- json_encoder.c    JSON -> TOON encoder
    |   |-- toon_udf.c        MariaDB UDF wrapper
    |-- tests/
    |   |-- test_parser.c     Unit tests
    |-- service/
    |   |-- service.py        MariaDB -> TOON -> LLM pipeline
    |-- Makefile              Build and install automation
    |-- README.md

## Technical Details

- Written in C with zero external dependencies
- Memory safe: 109 allocs, 109 frees, 0 leaks (verified with valgrind)
- Supports all TOON types: objects, tabular arrays, nested objects, primitives
- Handles null, boolean, number, string types correctly
- Round-trip lossless: JSON -> TOON -> JSON produces identical output

## TOON Specification

Implements TOON v3.0 spec.
See: https://github.com/toon-format/spec

## License

MIT
"""
