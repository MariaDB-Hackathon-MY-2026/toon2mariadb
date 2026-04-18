# TOON MariaDB Plugin

A MariaDB UDF plugin that adds native support for the TOON (Terse Object Notation) format.

## Functions

- `TOON_TO_JSON(toon_string)` — Converts TOON format to JSON
- `JSON_TO_TOON(json_string)` — Converts JSON to TOON format  
- `TOON_VALIDATE(toon_string)` — Returns 1 if valid TOON, 0 otherwise

## Build

```bash
gcc -shared -fPIC -o toon_plugin.so src/toon_udf.c src/toon_parser.c src/json_encoder.c -I/usr/include/mariadb -lm
sudo cp toon_plugin.so /usr/lib/mysql/plugin/
```

## Install

```sql
CREATE FUNCTION toon_to_json  RETURNS STRING  SONAME 'toon_plugin.so';
CREATE FUNCTION json_to_toon  RETURNS STRING  SONAME 'toon_plugin.so';
CREATE FUNCTION toon_validate RETURNS INTEGER SONAME 'toon_plugin.so';
```
