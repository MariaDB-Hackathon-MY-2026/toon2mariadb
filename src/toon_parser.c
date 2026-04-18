#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "toon_parser.h"

static ToonValue *new_value(ToonType type) {
    ToonValue *v = calloc(1, sizeof(ToonValue));
    if (v) v->type = type;
    return v;
}

void toon_free(ToonValue *v) {
    if (!v) return;
    int i;
    if (v->string_val) free(v->string_val);
    if (v->keys) {
        for (i = 0; i < v->count; i++) free(v->keys[i]);
        free(v->keys);
    }
    if (v->values) {
        for (i = 0; i < v->count; i++) toon_free(v->values[i]);
        free(v->values);
    }
    if (v->items) {
        for (i = 0; i < v->count; i++) toon_free(v->items[i]);
        free(v->items);
    }
    free(v);
}

static void trim_right(char *s) {
    int len = strlen(s);
    while (len > 0 && (s[len-1]=='\r' || s[len-1]=='\n' ||
                       s[len-1]==' '  || s[len-1]=='\t'))
        s[--len] = '\0';
}

static int indent_of(const char *line) {
    int n = 0;
    while (line[n] == ' ') n++;
    return n;
}

static ToonValue *infer_token(const char *token) {
    if (strcmp(token, "true") == 0) {
        ToonValue *v = new_value(TOON_BOOL); v->bool_val = 1; return v;
    }
    if (strcmp(token, "false") == 0) {
        ToonValue *v = new_value(TOON_BOOL); v->bool_val = 0; return v;
    }
    if (strcmp(token, "null") == 0) return new_value(TOON_NULL);
    char *end;
    double d = strtod(token, &end);
    if (end != token && *end == '\0') {
        ToonValue *v = new_value(TOON_NUMBER); v->number_val = d; return v;
    }
    ToonValue *v = new_value(TOON_STRING);
    v->string_val = strdup(token);
    return v;
}

static void append(char **out, size_t *len, size_t *cap, const char *s) {
    size_t add = strlen(s);
    if (*len + add + 1 > *cap) {
        *cap = (*cap + add + 1) * 2;
        *out = realloc(*out, *cap);
    }
    memcpy(*out + *len, s, add);
    *len += add;
    (*out)[*len] = '\0';
}

char *toon_value_to_json(ToonValue *v) {
    if (!v) return strdup("null");
    char  *out = malloc(256);
    size_t len = 0, cap = 256;
    out[0] = '\0';
    char buf[64];
    int i;
    switch (v->type) {
        case TOON_NULL:
            append(&out, &len, &cap, "null"); break;
        case TOON_BOOL:
            append(&out, &len, &cap, v->bool_val ? "true" : "false"); break;
        case TOON_NUMBER:
            if (v->number_val == (long long)v->number_val)
                snprintf(buf, sizeof(buf), "%lld", (long long)v->number_val);
            else
                snprintf(buf, sizeof(buf), "%g", v->number_val);
            append(&out, &len, &cap, buf); break;
        case TOON_STRING:
            append(&out, &len, &cap, "\"");
            for (const char *p = v->string_val; *p; p++) {
                if      (*p == '"')  append(&out, &len, &cap, "\\\"");
                else if (*p == '\\') append(&out, &len, &cap, "\\\\");
                else if (*p == '\n') append(&out, &len, &cap, "\\n");
                else if (*p == '\r') append(&out, &len, &cap, "\\r");
                else if (*p == '\t') append(&out, &len, &cap, "\\t");
                else { char c[2] = {*p, 0}; append(&out, &len, &cap, c); }
            }
            append(&out, &len, &cap, "\""); break;
        case TOON_OBJECT:
            append(&out, &len, &cap, "{");
            for (i = 0; i < v->count; i++) {
                if (i > 0) append(&out, &len, &cap, ",");
                append(&out, &len, &cap, "\"");
                append(&out, &len, &cap, v->keys[i]);
                append(&out, &len, &cap, "\":");
                char *child = toon_value_to_json(v->values[i]);
                append(&out, &len, &cap, child);
                free(child);
            }
            append(&out, &len, &cap, "}"); break;
        case TOON_ARRAY:
            append(&out, &len, &cap, "[");
            for (i = 0; i < v->count; i++) {
                if (i > 0) append(&out, &len, &cap, ",");
                char *child = toon_value_to_json(v->items[i]);
                append(&out, &len, &cap, child);
                free(child);
            }
            append(&out, &len, &cap, "]"); break;
    }
    return out;
}

static ToonValue *parse_lines(char **lines, int total, int *idx, int depth);

static ToonValue *parse_value_token(const char *token) {
    if (token[0] == '"') {
        size_t len = strlen(token);
        char *s = strndup(token + 1, len >= 2 ? len - 2 : 0);
        ToonValue *v = new_value(TOON_STRING);
        v->string_val = s;
        return v;
    }
    return infer_token(token);
}

static void object_add(ToonValue *obj, const char *key, ToonValue *val) {
    obj->keys   = realloc(obj->keys,   (obj->count+1) * sizeof(char *));
    obj->values = realloc(obj->values, (obj->count+1) * sizeof(ToonValue *));
    obj->keys[obj->count]   = strdup(key);
    obj->values[obj->count] = val;
    obj->count++;
}

static void array_add(ToonValue *arr, ToonValue *item) {
    arr->items = realloc(arr->items, (arr->count+1) * sizeof(ToonValue *));
    arr->items[arr->count++] = item;
}

static int parse_tabular_header(const char *line,
                                char fields[][64], int *nfields, int *nrows) {
    const char *lb = strchr(line, '['); if (!lb) return 0;
    const char *rb = strchr(lb,   ']'); if (!rb) return 0;
    const char *lc = strchr(rb,   '{'); if (!lc) return 0;
    const char *rc = strchr(lc,   '}'); if (!rc) return 0;
    char num[16] = {0}; int ni = 0;
    for (const char *p = lb+1; p < rb && ni < 15; p++) {
        if (isdigit(*p)) num[ni++] = *p; else break;
    }
    *nrows = atoi(num);
    *nfields = 0;
    const char *p = lc + 1;
    while (p < rc && *nfields < 32) {
        int fi = 0;
        while (p < rc && *p != ',' && *p != '}')
            if (fi < 63) fields[*nfields][fi++] = *p++;
            else p++;
        fields[(*nfields)++][fi] = '\0';
        if (*p == ',') p++;
    }
    return 1;
}

static ToonValue *parse_lines(char **lines, int total, int *idx, int depth) {
    ToonValue *obj = new_value(TOON_OBJECT);
    while (*idx < total) {
        char *line = lines[*idx];
        if (line[0] == '\0') { (*idx)++; continue; }
        int ind = indent_of(line);
        if (ind < depth) break;
        if (ind > depth) { (*idx)++; continue; }
        char *content = line + depth;
        char *colon = strchr(content, ':');
        if (!colon) { (*idx)++; continue; }
        char key[256] = {0};
        int klen = colon - content;
        int bk = 0;
        while (bk < klen && content[bk] != '[') bk++;
        strncpy(key, content, bk < klen ? bk : klen);
        trim_right(key);
        const char *val_str = colon + 1;
        while (*val_str == ' ') val_str++;
        char val_buf[1024];
        strncpy(val_buf, val_str, sizeof(val_buf)-1);
        val_buf[sizeof(val_buf)-1] = '\0';
        trim_right(val_buf);
        (*idx)++;
        char fields[32][64]; int nfields = 0, nrows = 0;
        if (strchr(content,'[') && strchr(content,'{') &&
            parse_tabular_header(content, fields, &nfields, &nrows)) {
            ToonValue *arr = new_value(TOON_ARRAY);
            for (int r = 0; r < nrows && *idx < total; r++) {
                char *row = lines[*idx]; trim_right(row); (*idx)++;
                ToonValue *item = new_value(TOON_OBJECT);
                char row_copy[1024];
                strncpy(row_copy, row + depth + 2, sizeof(row_copy)-1);
                char *tok = strtok(row_copy, ",");
                for (int f = 0; f < nfields && tok; f++) {
                    while (*tok == ' ') tok++;
                    object_add(item, fields[f], parse_value_token(tok));
                    tok = strtok(NULL, ",");
                }
                array_add(arr, item);
            }
            object_add(obj, key, arr); continue;
        }
        if (val_buf[0] == '\0') {
            ToonValue *child = parse_lines(lines, total, idx, depth+2);
            object_add(obj, key, child); continue;
        }
        object_add(obj, key, parse_value_token(val_buf));
    }
    return obj;
}

ToonValue *toon_parse(const char *input) {
    if (!input) return NULL;
    char *copy = strdup(input);
    int cap = 64, count = 0;
    char **lines = malloc(cap * sizeof(char *));
    lines[count++] = copy;
    for (char *p = copy; *p; p++) {
        if (*p == '\n') {
            *p = '\0';
            if (count >= cap) { cap *= 2; lines = realloc(lines, cap * sizeof(char *)); }
            lines[count++] = p + 1;
        }
    }
    for (int i = 0; i < count; i++) trim_right(lines[i]);
    int idx = 0;
    ToonValue *result = parse_lines(lines, count, &idx, 0);
    free(lines); free(copy);
    return result;
}
