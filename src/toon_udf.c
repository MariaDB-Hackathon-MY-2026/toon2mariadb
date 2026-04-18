#include <stdlib.h>
#include <string.h>
#include <mariadb/mysql.h>
#include "toon_parser.h"

/* ─── TOON_TO_JSON(toon_string) ─────────────────────────── */

my_bool toon_to_json_init(UDF_INIT *initid, UDF_ARGS *args, char *message) {
    if (args->arg_count != 1) {
        strcpy(message, "TOON_TO_JSON requires exactly 1 argument");
        return 1;
    }
    args->arg_type[0] = STRING_RESULT;
    initid->max_length = 1048576;
    initid->maybe_null = 1;
    initid->ptr        = NULL;
    return 0;
}

char *toon_to_json(UDF_INIT *initid, UDF_ARGS *args, char *result,
                   unsigned long *length, char *is_null, char *error) {
    if (!args->args[0]) { *is_null = 1; return NULL; }

    ToonValue *parsed = toon_parse(args->args[0]);
    if (!parsed)        { *is_null = 1; return NULL; }

    char *json = toon_value_to_json(parsed);
    toon_free(parsed);

    if (initid->ptr) free(initid->ptr);
    initid->ptr = json;
    *length = strlen(json);
    return json;
}

void toon_to_json_deinit(UDF_INIT *initid) {
    if (initid->ptr) free(initid->ptr);
}

/* ─── TOON_VALIDATE(toon_string) ────────────────────────── */
/* Returns 1 if valid TOON, 0 if not */

my_bool toon_validate_init(UDF_INIT *initid, UDF_ARGS *args, char *message) {
    if (args->arg_count != 1) {
        strcpy(message, "TOON_VALIDATE requires exactly 1 argument");
        return 1;
    }
    args->arg_type[0] = STRING_RESULT;
    initid->maybe_null = 0;
    return 0;
}

long long toon_validate(UDF_INIT *initid, UDF_ARGS *args, char *is_null,
                        char *error) {
    if (!args->args[0]) return 0;
    ToonValue *parsed = toon_parse(args->args[0]);
    if (!parsed) return 0;
    toon_free(parsed);
    return 1;
}

void toon_validate_deinit(UDF_INIT *initid) {}


/* ─── JSON_TO_TOON(json_string) ─────────────────────────── */

extern char *toon_encode_json(const char *json_input);

my_bool json_to_toon_init(UDF_INIT *initid, UDF_ARGS *args, char *message) {
    if (args->arg_count != 1) {
        strcpy(message, "JSON_TO_TOON requires exactly 1 argument");
        return 1;
    }
    args->arg_type[0] = STRING_RESULT;
    initid->max_length = 1048576;
    initid->maybe_null = 1;
    initid->ptr        = NULL;
    return 0;
}

char *json_to_toon(UDF_INIT *initid, UDF_ARGS *args, char *result,
                   unsigned long *length, char *is_null, char *error) {
    if (!args->args[0]) { *is_null = 1; return NULL; }
    char *toon = toon_encode_json(args->args[0]);
    if (!toon)          { *is_null = 1; return NULL; }
    if (initid->ptr) free(initid->ptr);
    initid->ptr = toon;
    *length = strlen(toon);
    return toon;
}

void json_to_toon_deinit(UDF_INIT *initid) {
    if (initid->ptr) free(initid->ptr);
}
