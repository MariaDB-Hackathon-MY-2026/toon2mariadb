#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ─── Simple JSON parser state ───────────────────────────── */

typedef struct {
    const char *src;
    int         pos;
} JS;

static void js_skip_ws(JS *j) {
    while (j->src[j->pos] && (j->src[j->pos]==' ' || j->src[j->pos]=='\t' ||
           j->src[j->pos]=='\n' || j->src[j->pos]=='\r'))
        j->pos++;
}

static char js_peek(JS *j) { js_skip_ws(j); return j->src[j->pos]; }
static char js_next(JS *j) { js_skip_ws(j); return j->src[j->pos++]; }

/* ─── Append helpers ─────────────────────────────────────── */

typedef struct {
    char  *buf;
    size_t len;
    size_t cap;
} Buf;

static void buf_init(Buf *b) {
    b->buf = malloc(256); b->buf[0]='\0'; b->len=0; b->cap=256;
}

static void buf_append(Buf *b, const char *s) {
    size_t add = strlen(s);
    if (b->len + add + 1 > b->cap) {
        b->cap = (b->cap + add + 1) * 2;
        b->buf = realloc(b->buf, b->cap);
    }
    memcpy(b->buf + b->len, s, add);
    b->len += add;
    b->buf[b->len] = '\0';
}

static void buf_indent(Buf *b, int depth) {
    for (int i = 0; i < depth * 2; i++) buf_append(b, " ");
}

/* ─── Forward declaration ────────────────────────────────── */
static void encode_value(JS *j, Buf *b, int depth);

/* ─── Read a JSON string (returns malloc'd result) ───────── */
static char *read_string(JS *j) {
    js_skip_ws(j);
    if (j->src[j->pos] != '"') return strdup("");
    j->pos++; /* skip opening quote */
    Buf s; buf_init(&s);
    while (j->src[j->pos] && j->src[j->pos] != '"') {
        if (j->src[j->pos] == '\\') {
            j->pos++;
            char c[3] = {0};
            switch (j->src[j->pos]) {
                case '"':  c[0]='"';  break;
                case '\\': c[0]='\\'; break;
                case 'n':  c[0]='\n'; break;
                case 'r':  c[0]='\r'; break;
                case 't':  c[0]='\t'; break;
                default:   c[0]='\\'; c[1]=j->src[j->pos]; break;
            }
            buf_append(&s, c);
        } else {
            char c[2] = {j->src[j->pos], 0};
            buf_append(&s, c);
        }
        j->pos++;
    }
    if (j->src[j->pos] == '"') j->pos++;
    return s.buf;
}

/* ─── Check if a string needs quoting in TOON ───────────── */
/* Must quote if: contains colon, comma, newline, or leading/trailing space */
static int needs_quote(const char *s) {
    if (!s || !*s) return 1;
    if (s[0]==' ' || s[strlen(s)-1]==' ') return 1;
    for (const char *p=s; *p; p++)
        if (*p==':' || *p==',' || *p=='\n' || *p=='\r' || *p=='"') return 1;
    /* Also quote if it looks like a keyword */
    if (strcmp(s,"true")==0 || strcmp(s,"false")==0 || strcmp(s,"null")==0)
        return 0; /* these are fine unquoted */
    return 0;
}

/* ─── Check if array is uniform (all objects with same keys) */
/* Returns field count if uniform, 0 if not */
static int check_uniform(JS *j_orig, char fields[][64], int *nfields) {
    /* We need to scan ahead - work on a copy of position */
    JS j = *j_orig;
    js_skip_ws(&j);
    if (j.src[j.pos] != '[') return 0;
    j.pos++;

    *nfields = 0;
    int first = 1, count = 0;

    while (1) {
        js_skip_ws(&j);
        if (j.src[j.pos] == ']') break;
        if (j.src[j.pos] == ',') { j.pos++; continue; }

        /* Must be an object */
        if (j.src[j.pos] != '{') return 0;
        j.pos++;
        count++;

        int this_fields = 0;
        while (1) {
            js_skip_ws(&j);
            if (j.src[j.pos] == '}') { j.pos++; break; }
            if (j.src[j.pos] == ',') { j.pos++; continue; }
            /* Read key */
            char *k = read_string(&j);
            js_skip_ws(&j);
            if (j.src[j.pos] == ':') j.pos++;
            /* Check field matches */
            if (first) {
                if (*nfields < 32) strncpy(fields[*nfields], k, 63);
                (*nfields)++;
            } else {
                if (this_fields >= *nfields || strcmp(fields[this_fields], k) != 0) {
                    free(k); return 0;
                }
            }
            this_fields++;
            free(k);
            /* Skip value */
            js_skip_ws(&j);
            char c = j.src[j.pos];
            if (c == '"') { free(read_string(&j)); }
            else if (c == '{' || c == '[') {
                /* nested — not uniform-eligible */
                return 0;
            } else {
                while (j.src[j.pos] && j.src[j.pos]!=',' && j.src[j.pos]!='}') j.pos++;
            }
        }
        if (first) first = 0;
        else if (this_fields != *nfields) return 0;
    }
    return count;
}

/* ─── Encode a JSON value as TOON ───────────────────────── */
static void encode_value(JS *j, Buf *b, int depth) {
    char ch = js_peek(j);

    /* String */
    if (ch == '"') {
        char *s = read_string(j);
        if (needs_quote(s)) {
            buf_append(b, "\"");
            buf_append(b, s);
            buf_append(b, "\"");
        } else {
            buf_append(b, s);
        }
        free(s);
        return;
    }

    /* Object */
    if (ch == '{') {
        j->pos++;
        int first = 1;
        while (1) {
            js_skip_ws(j);
            if (j->src[j->pos] == '}') { j->pos++; break; }
            if (j->src[j->pos] == ',') { j->pos++; continue; }
            if (!first) buf_append(b, "\n");
            char *key = read_string(j);
            js_skip_ws(j);
            if (j->src[j->pos] == ':') j->pos++;
            js_skip_ws(j);
            char next = js_peek(j);
            if (next == '{') {
                /* nested object: key:\n  fields */
                buf_indent(b, depth);
                buf_append(b, key); buf_append(b, ":\n");
                encode_value(j, b, depth + 1);
            } else if (next == '[') {
                /* array - check if tabular */
                char fields[32][64]; int nfields = 0;
                int rows = check_uniform(j, fields, &nfields);
                if (rows > 0 && nfields > 0) {
                    /* Tabular format */
                    char header[512];
                    snprintf(header, sizeof(header), "%s[%d,]{", key, rows);
                    buf_indent(b, depth);
                    buf_append(b, header);
                    for (int f = 0; f < nfields; f++) {
                        if (f > 0) buf_append(b, ",");
                        buf_append(b, fields[f]);
                    }
                    buf_append(b, "}:\n");
                    /* Now actually consume and emit rows */
                    j->pos++; /* skip [ */
                    while (1) {
                        js_skip_ws(j);
                        if (j->src[j->pos] == ']') { j->pos++; break; }
                        if (j->src[j->pos] == ',') { j->pos++; continue; }
                        j->pos++; /* skip { */
                        buf_indent(b, depth + 1);
                        int ff = 0;
                        while (1) {
                            js_skip_ws(j);
                            if (j->src[j->pos] == '}') { j->pos++; break; }
                            if (j->src[j->pos] == ',') { j->pos++; continue; }
                            free(read_string(j)); /* skip key */
                            js_skip_ws(j);
                            if (j->src[j->pos] == ':') j->pos++;
                            if (ff > 0) buf_append(b, ",");
                            encode_value(j, b, depth + 1);
                            ff++;
                        }
                        buf_append(b, "\n");
                    }
                } else {
                    /* Non-uniform: list format */
                    buf_indent(b, depth);
                    buf_append(b, key); buf_append(b, ":\n");
                    j->pos++; /* skip [ */
                    while (1) {
                        js_skip_ws(j);
                        if (j->src[j->pos] == ']') { j->pos++; break; }
                        if (j->src[j->pos] == ',') { j->pos++; continue; }
                        buf_indent(b, depth + 1);
                        buf_append(b, "- ");
                        encode_value(j, b, depth + 1);
                        buf_append(b, "\n");
                    }
                }
            } else {
                /* primitive value: key: value */
                buf_indent(b, depth);
                buf_append(b, key); buf_append(b, ": ");
                encode_value(j, b, depth);
            }
            free(key);
            first = 0;
        }
        return;
    }

    /* Array at root level */
    if (ch == '[') {
        j->pos++;
        while (1) {
            js_skip_ws(j);
            if (j->src[j->pos] == ']') { j->pos++; break; }
            if (j->src[j->pos] == ',') { j->pos++; continue; }
            buf_indent(b, depth);
            buf_append(b, "- ");
            encode_value(j, b, depth);
            buf_append(b, "\n");
        }
        return;
    }

    /* null, true, false, number — copy as-is */
    char token[64]; int ti = 0;
    while (j->src[j->pos] && ti < 63 &&
           j->src[j->pos] != ',' && j->src[j->pos] != '}' &&
           j->src[j->pos] != ']' && j->src[j->pos] != '\n') {
        token[ti++] = j->src[j->pos++];
    }
    token[ti] = '\0';
    /* trim trailing space */
    while (ti > 0 && token[ti-1] == ' ') token[--ti] = '\0';
    buf_append(b, token);
}

/* ─── Public entry point ─────────────────────────────────── */

char *toon_encode_json(const char *json_input) {
    if (!json_input) return NULL;
    JS j; j.src = json_input; j.pos = 0;
    Buf b; buf_init(&b);
    encode_value(&j, &b, 0);
    /* ensure trailing newline */
    if (b.len > 0 && b.buf[b.len-1] != '\n') buf_append(&b, "\n");
    return b.buf;
}
