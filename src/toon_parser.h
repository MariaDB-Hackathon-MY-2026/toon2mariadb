#ifndef TOON_PARSER_H
#define TOON_PARSER_H

typedef enum {
    TOON_NULL,
    TOON_BOOL,
    TOON_NUMBER,
    TOON_STRING,
    TOON_OBJECT,
    TOON_ARRAY
} ToonType;

typedef struct ToonValue {
    ToonType type;
    char   *string_val;
    double  number_val;
    int     bool_val;
    char            **keys;
    struct ToonValue **values;
    struct ToonValue **items;
    int count;
} ToonValue;

ToonValue *toon_parse(const char *input);
char      *toon_value_to_json(ToonValue *val);
void       toon_free(ToonValue *val);

#endif
char *toon_encode_json(const char *json_input);
